#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <pocketbase/http.hpp>

namespace pocketbase::test {

struct MockReply {
    std::string method;
    std::string url_contains;
    int status = 200;
    std::string body = "{}";
    std::function<bool(const HttpRequest&)> matcher;
};

class MockHttpTransport : public HttpTransport {
public:
    std::vector<HttpRequest> requests;

    void on(MockReply reply) { replies_.push_back(std::move(reply)); }

    void on(std::string method, std::string url_contains, int status, std::string body) {
        on(MockReply{std::move(method), std::move(url_contains), status, std::move(body), {}});
    }

    HttpResponse send(const HttpRequest& request) override {
        requests.push_back(request);
        for (auto it = replies_.begin(); it != replies_.end(); ++it) {
            if (!it->method.empty() && it->method != request.method) {
                continue;
            }
            if (!it->url_contains.empty() && request.url.find(it->url_contains) == std::string::npos) {
                continue;
            }
            if (it->matcher && !it->matcher(request)) {
                continue;
            }
            HttpResponse response;
            response.status = it->status;
            response.url = request.url;
            response.body = it->body;
            replies_.erase(it);
            return response;
        }

        HttpResponse missing;
        missing.status = 599;
        missing.url = request.url;
        missing.body = R"({"message":"unmocked request"})";
        missing.error = "unmocked request: " + request.method + " " + request.url;
        return missing;
    }

    const HttpRequest& last() const { return requests.back(); }

private:
    std::vector<MockReply> replies_;
};

inline std::shared_ptr<MockHttpTransport> make_mock() {
    return std::make_shared<MockHttpTransport>();
}

}  // namespace pocketbase::test
