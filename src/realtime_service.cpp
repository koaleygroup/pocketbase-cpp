#include <pocketbase/services/realtime_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>

#include <algorithm>
#include <chrono>

namespace pb {
namespace {

constexpr int kMaxConnectTimeoutMs = 15000;
const int kReconnectIntervals[] = {200, 300, 500, 1000, 1200, 1500, 2000};

}  // namespace

RealtimeService::RealtimeService(PocketBase& client) : client_(&client) {}

RealtimeService::~RealtimeService() {
    disconnect();
    if (reconnect_thread_.joinable()) {
        reconnect_thread_.join();
    }
}

bool RealtimeService::isConnected() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !client_id_.empty() && !pending_connect_;
}

std::string RealtimeService::subscriptionKey(const std::string& topic, json options) const {
    if (!options.is_object() || options.empty()) {
        return topic;
    }
    options = normalizeSendOptions(std::move(options));
    json serialized = {
        {"query", options.value("query", json::object())},
        {"headers", options.contains("headers") ? options["headers"] : json::object()},
    };
    return topic + (topic.find('?') == std::string::npos ? "?" : "&") + "options=" +
           encodeURIComponent(serialized.dump());
}

json RealtimeService::parseData(const std::string& payload) const {
    if (payload.empty()) {
        return json::object();
    }
    try {
        return json::parse(payload);
    } catch (...) {
        return json::object();
    }
}

std::vector<std::string> RealtimeService::subscriptionKeys() const {
    std::vector<std::string> keys;
    for (const auto& [key, listeners] : subscriptions_) {
        if (!listeners.empty()) {
            keys.push_back(key);
        }
    }
    return keys;
}

bool RealtimeService::hasListeners() const {
    for (const auto& [_, listeners] : subscriptions_) {
        if (!listeners.empty()) {
            return true;
        }
    }
    return false;
}

bool RealtimeService::hasUnsentSubscriptions() const {
    const auto latest = subscriptionKeys();
    if (latest.size() != last_sent_subscriptions_.size()) {
        return true;
    }
    for (const auto& key : latest) {
        if (std::find(last_sent_subscriptions_.begin(), last_sent_subscriptions_.end(), key) ==
            last_sent_subscriptions_.end()) {
            return true;
        }
    }
    return false;
}

UnsubscribeFunc RealtimeService::subscribe(const std::string& topic,
                                           RealtimeCallback callback,
                                           json options) {
    if (topic.empty()) {
        throw ClientResponseError(std::string("topic must be set."));
    }
    if (!callback) {
        throw ClientResponseError(std::string("Missing subscription callback."));
    }

    const auto key = subscriptionKey(topic, std::move(options));
    std::size_t listener_id = 0;
    bool first_for_key = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        listener_id = next_listener_id_++;
        auto& listeners = subscriptions_[key];
        first_for_key = listeners.empty();
        listeners.push_back(Listener{listener_id, std::move(callback)});
    }

    if (!isConnected()) {
        connect();
    } else if (first_for_key) {
        submitSubscriptions();
    }

    return [this, topic, listener_id]() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (auto it = subscriptions_.begin(); it != subscriptions_.end();) {
            const auto topic_prefix = topic.find('?') == std::string::npos ? topic + "?" : topic;
            if ((it->first + "?").rfind(topic_prefix, 0) != 0 && it->first != topic) {
                ++it;
                continue;
            }
            auto& listeners = it->second;
            listeners.erase(std::remove_if(listeners.begin(), listeners.end(),
                                           [&](const Listener& listener) { return listener.id == listener_id; }),
                            listeners.end());
            if (listeners.empty()) {
                it = subscriptions_.erase(it);
            } else {
                ++it;
            }
        }
        lock.unlock();
        submitSubscriptions();
    };
}

void RealtimeService::unsubscribe(const std::string& topic) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (topic.empty()) {
            subscriptions_.clear();
        } else {
            const auto prefix = topic.find('?') == std::string::npos ? topic + "?" : topic;
            for (auto it = subscriptions_.begin(); it != subscriptions_.end();) {
                if ((it->first + "?").rfind(prefix, 0) == 0 || it->first == topic) {
                    it = subscriptions_.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }
    submitSubscriptions();
}

void RealtimeService::unsubscribeByPrefix(const std::string& key_prefix) {
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = subscriptions_.begin(); it != subscriptions_.end();) {
            if ((it->first + "?").rfind(key_prefix, 0) == 0) {
                found = true;
                it = subscriptions_.erase(it);
            } else {
                ++it;
            }
        }
    }
    if (found) {
        submitSubscriptions();
    }
}

void RealtimeService::connect() {
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (reconnect_attempts_ > 0) {
            return;
        }
        if (pending_connect_) {
            cv_.wait(lock, [&] { return !pending_connect_; });
            if (connect_failed_) {
                throw ClientResponseError(connect_error_.empty() ? std::string("Failed to establish realtime connection.")
                                                                 : connect_error_);
            }
            return;
        }
        pending_connect_ = true;
        connect_failed_ = false;
        connect_error_.clear();
    }

    initConnect();

    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait_for(lock, std::chrono::milliseconds(kMaxConnectTimeoutMs),
                 [&] { return !pending_connect_; });
    if (pending_connect_) {
        lock.unlock();
        connectError("EventSource connect took too long.");
        lock.lock();
    }
    if (connect_failed_ || client_id_.empty()) {
        throw ClientResponseError(connect_error_.empty() ? std::string("Failed to establish realtime connection.")
                                                         : connect_error_);
    }
}

void RealtimeService::initConnect() {
    disconnect(true);

    client_->sseTransport().start(
        client_->buildURL("/api/realtime"),
        [this](const SseMessage& message) { handleMessage(message); },
        [this](const std::string& error) { connectError(error); });
}

void RealtimeService::handleMessage(const SseMessage& message) {
    if (message.event == "PB_CONNECT") {
        const auto data = parseData(message.data);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            client_id_ = !message.id.empty() ? message.id : data.value("clientId", std::string{});
            last_sent_subscriptions_.clear();
        }
        try {
            submitSubscriptions();
            for (int retries = 3; retries > 0; --retries) {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (!hasUnsentSubscriptions()) {
                        break;
                    }
                }
                submitSubscriptions();
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                pending_connect_ = false;
                reconnect_attempts_ = 0;
                connect_failed_ = false;
            }
            cv_.notify_all();

            std::vector<Listener> connect_listeners;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = subscriptions_.find("PB_CONNECT");
                if (it != subscriptions_.end()) {
                    connect_listeners = it->second;
                }
            }
            for (const auto& listener : connect_listeners) {
                if (listener.callback) {
                    listener.callback(data);
                }
            }
        } catch (const std::exception& ex) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                client_id_.clear();
                last_sent_subscriptions_.clear();
            }
            connectError(ex.what());
        }
        return;
    }

    std::vector<Listener> listeners;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = subscriptions_.find(message.event);
        if (it != subscriptions_.end()) {
            listeners = it->second;
        }
    }
    const auto data = parseData(message.data);
    for (const auto& listener : listeners) {
        if (listener.callback) {
            listener.callback(data);
        }
    }
}

void RealtimeService::connectError(const std::string& message) {
    bool should_reconnect = false;
    int delay_ms = 200;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if ((!client_id_.empty() || reconnect_attempts_ > 0) && hasListeners()) {
            should_reconnect = true;
            const int index = std::min(reconnect_attempts_, 6);
            delay_ms = kReconnectIntervals[index];
            ++reconnect_attempts_;
        } else {
            connect_failed_ = true;
            connect_error_ = message.empty() ? "Failed to establish realtime connection." : message;
            pending_connect_ = false;
        }
    }

    if (!should_reconnect) {
        disconnect();
        cv_.notify_all();
        return;
    }

    disconnect(true);
    if (reconnect_thread_.joinable()) {
        reconnect_thread_.join();
    }
    reconnect_thread_ = std::thread([this, delay_ms]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        initConnect();
    });
}

void RealtimeService::submitSubscriptions() { sendSubscriptions(); }

void RealtimeService::sendSubscriptions() {
    std::string client_id;
    std::vector<std::string> keys;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (client_id_.empty()) {
            return;
        }
        if (!hasListeners()) {
            // disconnect outside lock
        } else if (!hasUnsentSubscriptions()) {
            return;
        } else {
            last_sent_subscriptions_ = subscriptionKeys();
            keys = last_sent_subscriptions_;
            client_id = client_id_;
        }
        if (!hasListeners()) {
            client_id.clear();
        }
    }

    if (keys.empty()) {
        bool empty = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            empty = !hasListeners();
        }
        if (empty) {
            disconnect();
        }
        return;
    }

    json options = {
        {"method", "POST"},
        {"body", {{"clientId", client_id}, {"subscriptions", keys}}},
        {"requestKey", "realtime_" + client_id},
    };
    try {
        client_->send("/api/realtime", std::move(options));
    } catch (const ClientResponseError& err) {
        if (err.isAbort()) {
            return;
        }
        throw;
    }
}

void RealtimeService::disconnect(bool from_reconnect) {
    std::vector<std::string> active;
    std::function<void(const std::vector<std::string>&)> hook;
    bool had_client = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        had_client = !client_id_.empty();
        active = subscriptionKeys();
        if (!client_id_.empty()) {
            client_->cancelRequest("realtime_" + client_id_);
        }
        client_id_.clear();
        last_sent_subscriptions_.clear();
        if (!from_reconnect) {
            reconnect_attempts_ = 0;
            pending_connect_ = false;
        }
        hook = onDisconnect;
    }

    client_->sseTransport().stop();

    if (had_client && hook) {
        hook(active);
    }
    cv_.notify_all();
}

}  // namespace pb
