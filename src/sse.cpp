#include <pocketbase/sse.hpp>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#include <httplib.h>

#include "query_encoding.hpp"

namespace pb {
namespace {

struct ParsedUrl {
    std::string origin;
    std::string path;
};

ParsedUrl parseURL(const std::string& url) {
    ParsedUrl parsed;
    parsed.origin = url;
    parsed.path = "/";
    const auto scheme_pos = url.find("://");
    if (scheme_pos == std::string::npos) {
        return parsed;
    }
    const auto slash = url.find('/', scheme_pos + 3);
    if (slash != std::string::npos) {
        parsed.origin = url.substr(0, slash);
        parsed.path = url.substr(slash);
    }
    return parsed;
}

std::string trimSseValue(std::string value) {
    if (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
    }
    if (!value.empty() && value.back() == '\r') {
        value.pop_back();
    }
    return value;
}

}  // namespace

struct HttplibSseTransport::Impl {
    std::mutex mutex;
    std::unique_ptr<httplib::Client> client;
    std::thread worker;
    std::atomic<bool> running{false};
};

HttplibSseTransport::HttplibSseTransport() : impl_(std::make_unique<Impl>()) {}

HttplibSseTransport::~HttplibSseTransport() { stop(); }

void HttplibSseTransport::start(const std::string& url,
                                std::function<void(const SseMessage&)> on_message,
                                std::function<void(const std::string& error)> on_error) {
    stop();

    const auto parsed = parseURL(url);
    auto client = std::make_unique<httplib::Client>(parsed.origin);
    detail::configureQueryEncoding(*client, parsed.path);
    client->set_follow_location(true);
    client->set_connection_timeout(std::chrono::seconds(15));
    client->set_read_timeout(std::chrono::hours(24));
    client->set_keep_alive(true);
#ifdef CPPHTTPLIB_OPENSSL_SUPPORT
    client->enable_server_certificate_verification(true);
#endif

    impl_->running = true;
    httplib::Client* raw = client.get();
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->client = std::move(client);
    }

    impl_->worker = std::thread([this, raw, path = parsed.path, on_message = std::move(on_message),
                                 on_error = std::move(on_error)]() {
        std::string buffer;
        SseMessage current;
        std::string last_id;
        auto result = raw->Get(path, [&](const char* data, size_t len) {
            if (!impl_->running.load()) {
                return false;
            }
            buffer.append(data, len);
            std::size_t pos;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                std::string line = buffer.substr(0, pos);
                buffer.erase(0, pos + 1);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.empty()) {
                    if (!current.data.empty() || current.event != "message" || !current.id.empty()) {
                        if (current.id.empty()) {
                            current.id = last_id;
                        } else {
                            last_id = current.id;
                        }
                        if (on_message) {
                            on_message(current);
                        }
                    }
                    current = SseMessage{};
                    continue;
                }
                if (line.rfind("id:", 0) == 0) {
                    current.id = trimSseValue(line.substr(3));
                } else if (line.rfind("event:", 0) == 0) {
                    current.event = trimSseValue(line.substr(6));
                } else if (line.rfind("data:", 0) == 0) {
                    auto value = trimSseValue(line.substr(5));
                    if (!current.data.empty()) {
                        current.data.push_back('\n');
                    }
                    current.data += value;
                }
            }
            return impl_->running.load();
        });

        if (!impl_->running.load()) {
            return;
        }
        if (on_error) {
            on_error(result ? std::string("realtime connection closed")
                            : httplib::to_string(result.error()));
        }
    });
}

void HttplibSseTransport::stop() {
    impl_->running = false;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->client) {
            impl_->client->stop();
        }
    }
    if (impl_->worker.joinable() && impl_->worker.get_id() != std::this_thread::get_id()) {
        impl_->worker.join();
    } else if (impl_->worker.joinable()) {
        impl_->worker.detach();
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->client.reset();
}

std::shared_ptr<SseTransport> defaultSseTransport() {
    return std::make_shared<HttplibSseTransport>();
}

}  // namespace pb
