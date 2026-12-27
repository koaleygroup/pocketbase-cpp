#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <pocketbase/auth_store.hpp>
#include <pocketbase/json.hpp>
#include <pocketbase/sse.hpp>

namespace pb {

class PocketBase;

using RealtimeCallback = std::function<void(const json& data)>;

class RealtimeService {
public:
    explicit RealtimeService(PocketBase& client);
    ~RealtimeService();

    RealtimeService(const RealtimeService&) = delete;
    RealtimeService& operator=(const RealtimeService&) = delete;

    const std::string& clientId() const { return client_id_; }
    bool isConnected() const;

    std::function<void(const std::vector<std::string>& active_subscriptions)> onDisconnect;

    UnsubscribeFunc subscribe(const std::string& topic,
                              RealtimeCallback callback,
                              json options = json::object());
    void unsubscribe(const std::string& topic = "");
    void unsubscribeByPrefix(const std::string& key_prefix);

private:
    struct Listener {
        std::size_t id = 0;
        RealtimeCallback callback;
    };

    void connect();
    void disconnect(bool from_reconnect = false);
    void initConnect();
    void connectError(const std::string& message);
    void submitSubscriptions();
    void sendSubscriptions();
    void handleMessage(const SseMessage& message);
    json parseData(const std::string& payload) const;
    std::string subscriptionKey(const std::string& topic, json options) const;
    std::vector<std::string> subscriptionKeys() const;
    bool hasListeners() const;
    bool hasUnsentSubscriptions() const;

    PocketBase* client_;
    std::string client_id_;
    std::unordered_map<std::string, std::vector<Listener>> subscriptions_;
    std::vector<std::string> last_sent_subscriptions_;
    std::size_t next_listener_id_ = 1;
    int reconnect_attempts_ = 0;
    bool pending_connect_ = false;
    bool connect_failed_ = false;
    std::string connect_error_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::thread reconnect_thread_;
};

}  // namespace pb
