#include <pocketbase/services/backup_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {

BackupService::BackupService(Client& client) : client_(&client) {}

std::vector<BackupFileInfo> BackupService::get_full_list(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    const auto data = client_->send("/api/backups", std::move(options));
    std::vector<BackupFileInfo> out;
    if (!data.is_array()) {
        return out;
    }
    for (const auto& item : data) {
        BackupFileInfo info;
        info.key = item.value("key", std::string{});
        info.size = item.value("size", static_cast<std::int64_t>(0));
        info.modified = item.value("modified", std::string{});
        out.push_back(std::move(info));
    }
    return out;
}

bool BackupService::create(const std::string& basename, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["name"] = basename;
    options["body"] = body;
    client_->send("/api/backups", std::move(options));
    return true;
}

bool BackupService::upload(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    options["body"] = std::move(body);
    client_->send("/api/backups/upload", std::move(options));
    return true;
}

bool BackupService::delete_one(const std::string& key, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client_->send("/api/backups/" + encode_uri_component(key), std::move(options));
    return true;
}

bool BackupService::restore(const std::string& key, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    client_->send("/api/backups/" + encode_uri_component(key) + "/restore", std::move(options));
    return true;
}

std::string BackupService::get_download_url(const std::string& token, const std::string& key) const {
    return client_->build_url("/api/backups/" + encode_uri_component(key) +
                              "?token=" + encode_uri_component(token));
}

}  // namespace pocketbase
