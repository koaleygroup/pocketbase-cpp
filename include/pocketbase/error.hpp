#pragma once

#include <exception>
#include <stdexcept>
#include <string>

#include <pocketbase/json.hpp>

namespace pocketbase {

class ClientResponseError : public std::runtime_error {
public:
    ClientResponseError();
    explicit ClientResponseError(const std::string& message);
    ClientResponseError(std::string url,
                        int status,
                        json response = json::object(),
                        bool is_abort = false,
                        std::exception_ptr original_error = nullptr);
    explicit ClientResponseError(const json& data,
                                 std::exception_ptr original_error = nullptr);

    const std::string& url() const noexcept { return url_; }
    int status() const noexcept { return status_; }
    const json& response() const noexcept { return response_; }
    bool is_abort() const noexcept { return is_abort_; }
    std::exception_ptr original_error() const noexcept { return original_error_; }

    json to_json() const;

private:
    std::string url_;
    int status_ = 0;
    json response_ = json::object();
    bool is_abort_ = false;
    std::exception_ptr original_error_;
};

}  // namespace pocketbase
