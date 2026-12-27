#pragma once

#include <functional>
#include <string>

#include <pocketbase/sse.hpp>

namespace pocketbase::test {

class FakeSseTransport : public SseTransport {
public:
    std::string last_url;
    bool started = false;
    bool stopped = false;

    void start(const std::string& url,
               std::function<void(const SseMessage&)> on_message,
               std::function<void(const std::string& error)> on_error) override {
        last_url = url;
        started = true;
        stopped = false;
        on_message_ = std::move(on_message);
        on_error_ = std::move(on_error);
        if (auto_connect) {
            emit(SseMessage{"client123", "PB_CONNECT", R"({"clientId":"client123"})"});
        }
    }

    void stop() override {
        stopped = true;
        started = false;
    }

    void emit(const SseMessage& message) {
        if (on_message_) {
            on_message_(message);
        }
    }

    void fail(const std::string& error) {
        if (on_error_) {
            on_error_(error);
        }
    }

    bool auto_connect = true;

private:
    std::function<void(const SseMessage&)> on_message_;
    std::function<void(const std::string& error)> on_error_;
};

}  // namespace pocketbase::test
