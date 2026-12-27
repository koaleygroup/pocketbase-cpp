#pragma once

#include <functional>
#include <memory>
#include <string>

namespace pocketbase {

struct SseMessage {
    std::string id;
    std::string event = "message";
    std::string data;
};

class SseTransport {
public:
    virtual ~SseTransport() = default;

    virtual void start(const std::string& url,
                       std::function<void(const SseMessage&)> on_message,
                       std::function<void(const std::string& error)> on_error) = 0;
    virtual void stop() = 0;
};

class HttplibSseTransport : public SseTransport {
public:
    HttplibSseTransport();
    ~HttplibSseTransport() override;

    void start(const std::string& url,
               std::function<void(const SseMessage&)> on_message,
               std::function<void(const std::string& error)> on_error) override;
    void stop() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

std::shared_ptr<SseTransport> default_sse_transport();

}  // namespace pocketbase
