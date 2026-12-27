#include <pocketbase/services/settings_service.hpp>

#include <pocketbase/client.hpp>

namespace pocketbase {

SettingsService::SettingsService(Client& client) : client_(&client) {}

json SettingsService::get_all(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client_->send("/api/settings", std::move(options));
}

json SettingsService::update(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "PATCH";
    options["body"] = std::move(body);
    return client_->send("/api/settings", std::move(options));
}

bool SettingsService::test_s3(const std::string& filesystem, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["filesystem"] = filesystem;
    options["body"] = body;
    client_->send("/api/settings/test/s3", std::move(options));
    return true;
}

bool SettingsService::test_email(const std::string& collection_id_or_name,
                                 const std::string& to_email,
                                 const std::string& email_template,
                                 json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["email"] = to_email;
    body["template"] = email_template;
    body["collection"] = collection_id_or_name;
    options["body"] = body;
    client_->send("/api/settings/test/email", std::move(options));
    return true;
}

json SettingsService::generate_apple_client_secret(const std::string& client_id,
                                                   const std::string& team_id,
                                                   const std::string& key_id,
                                                   const std::string& private_key,
                                                   int duration,
                                                   json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["clientId"] = client_id;
    body["teamId"] = team_id;
    body["keyId"] = key_id;
    body["privateKey"] = private_key;
    body["duration"] = duration;
    options["body"] = body;
    return client_->send("/api/settings/apple/generate-client-secret", std::move(options));
}

}  // namespace pocketbase
