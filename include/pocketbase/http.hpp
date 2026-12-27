#pragma once

#include <chrono>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <pocketbase/form.hpp>

namespace pocketbase {

struct HttpRequest {
    std::string method = "GET";
    std::string url;
    std::map<std::string, std::string> headers;
    std::string body;
    bool multipart = false;
    std::vector<std::pair<std::string, std::string>> fields;
    std::vector<FileAttachment> files;
    std::chrono::milliseconds timeout{120000};
    std::string request_key;
};

struct HttpResponse {
    int status = 0;
    std::string url;
    std::string body;
    std::map<std::string, std::string> headers;
    bool aborted = false;
    std::string error;
};

class HttpTransport {
public:
    virtual ~HttpTransport() = default;
    virtual HttpResponse send(const HttpRequest& request) = 0;
    virtual void cancel(const std::string& request_key) { (void)request_key; }
    virtual void cancel_all() {}
};

class HttplibTransport : public HttpTransport {
public:
    HttplibTransport();
    ~HttplibTransport() override;

    HttpResponse send(const HttpRequest& request) override;
    void cancel(const std::string& request_key) override;
    void cancel_all() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

std::shared_ptr<HttpTransport> default_http_transport();

}  // namespace pocketbase
