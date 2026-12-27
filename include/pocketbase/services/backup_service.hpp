#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

struct BackupFileInfo {
    std::string key;
    std::int64_t size = 0;
    std::string modified;
};

class BackupService {
public:
    explicit BackupService(Client& client);

    std::vector<BackupFileInfo> get_full_list(json options = json::object());
    std::vector<BackupFileInfo> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    bool create(const std::string& basename, json options = json::object());
    bool upload(json body, json options = json::object());
    bool delete_one(const std::string& key, json options = json::object());
    bool remove(const std::string& key, json options = json::object()) {
        return delete_one(key, std::move(options));
    }
    bool restore(const std::string& key, json options = json::object());

    std::string get_download_url(const std::string& token, const std::string& key) const;
    std::string getDownloadURL(const std::string& token, const std::string& key) const {
        return get_download_url(token, key);
    }

private:
    Client* client_;
};

}  // namespace pocketbase
