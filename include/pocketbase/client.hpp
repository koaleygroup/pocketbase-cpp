#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <unordered_map>

#include <pocketbase/auth_store.hpp>
#include <pocketbase/filter.hpp>
#include <pocketbase/http.hpp>
#include <pocketbase/json.hpp>

namespace pocketbase {

class RecordService;

class Client {
public:
    explicit Client(std::string base_url = "/",
                    std::shared_ptr<BaseAuthStore> auth_store = nullptr,
                    std::string lang = "en-US",
                    std::shared_ptr<HttpTransport> transport = nullptr);

    const std::string& base_url() const { return base_url_; }
    const std::string& baseURL() const { return base_url_; }
    void set_base_url(std::string url) { base_url_ = std::move(url); }

    const std::string& lang() const { return lang_; }
    void set_lang(std::string lang) { lang_ = std::move(lang); }

    BaseAuthStore& auth_store() { return *auth_store_; }
    const BaseAuthStore& auth_store() const { return *auth_store_; }
    BaseAuthStore& authStore() { return auth_store(); }

    HttpTransport& transport() { return *transport_; }

    std::string build_url(const std::string& path) const;
    std::string buildURL(const std::string& path) const { return build_url(path); }

    json send(const std::string& path, json options = json::object());

    std::string filter(std::string_view expr, const json& params = json::object()) const {
        return pocketbase::filter(expr, params);
    }

    RecordService& collection(const std::string& id_or_name);

    std::chrono::milliseconds timeout{120000};

private:
    std::string base_url_;
    std::string lang_;
    std::shared_ptr<BaseAuthStore> auth_store_;
    std::shared_ptr<HttpTransport> transport_;
    std::unordered_map<std::string, std::unique_ptr<RecordService>> record_services_;
};

using PocketBase = Client;

}  // namespace pocketbase
