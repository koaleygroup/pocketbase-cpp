#include <pocketbase/error.hpp>

namespace pocketbase {
namespace {

std::string extract_message(const json& response, const json& data, const std::string& fallback) {
    if (response.is_object() && response.contains("message") && response["message"].is_string()) {
        const auto message = response["message"].get<std::string>();
        if (!message.empty()) {
            return message;
        }
    }
    if (data.is_object() && data.contains("message") && data["message"].is_string()) {
        const auto message = data["message"].get<std::string>();
        if (!message.empty()) {
            return message;
        }
    }
    return fallback;
}

}  // namespace

ClientResponseError::ClientResponseError()
    : ClientResponseError(std::string("Something went wrong.")) {}

ClientResponseError::ClientResponseError(const std::string& message)
    : std::runtime_error(message.empty() ? "Something went wrong." : message) {}

ClientResponseError::ClientResponseError(std::string url,
                                         int status,
                                         json response,
                                         bool is_abort,
                                         std::exception_ptr original_error)
    : std::runtime_error(extract_message(response, json::object(), "Something went wrong.")),
      url_(std::move(url)),
      status_(status),
      response_(response.is_null() ? json::object() : std::move(response)),
      is_abort_(is_abort),
      original_error_(std::move(original_error)) {}

ClientResponseError::ClientResponseError(const json& data, std::exception_ptr original_error)
    : std::runtime_error("Something went wrong."),
      original_error_(std::move(original_error)) {
    if (data.is_object()) {
        url_ = data.value("url", std::string{});
        status_ = data.value("status", 0);
        is_abort_ = data.value("isAbort", false);
        if (data.contains("response")) {
            response_ = data["response"].is_null() ? json::object() : data["response"];
        } else if (data.contains("data")) {
            response_ = data["data"].is_null() ? json::object() : data["data"];
        }
        const auto message = extract_message(response_, data, "Something went wrong.");
        static_cast<std::runtime_error&>(*this) = std::runtime_error(message);
    }
}

json ClientResponseError::to_json() const {
    return json{
        {"url", url_},
        {"status", status_},
        {"response", response_},
        {"isAbort", is_abort_},
        {"message", what()},
    };
}

}  // namespace pocketbase
