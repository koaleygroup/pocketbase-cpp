#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

struct BackupFileInfo {
    std::string key;
    std::int64_t size = 0;
    std::string modified;
};

class BackupService {
public:
    explicit BackupService(PocketBase& client);

    std::vector<BackupFileInfo> getFullList(json options = json::object());

    bool create(const std::string& basename, json options = json::object());
    bool upload(json body, json options = json::object());
    bool deleteOne(const std::string& key, json options = json::object());
    bool restore(const std::string& key, json options = json::object());

    std::string getDownloadURL(const std::string& token, const std::string& key) const;

private:
    PocketBase* client_;
};

}  // namespace pb
