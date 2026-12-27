#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

class SettingsService {
public:
    explicit SettingsService(PocketBase& client);

    json getAll(json options = json::object());

    json update(json body = json::object(), json options = json::object());

    bool testS3(const std::string& filesystem = "storage", json options = json::object());

    bool testEmail(const std::string& collection_id_or_name,
                   const std::string& to_email,
                   const std::string& email_template,
                   json options = json::object());

    json generateAppleClientSecret(const std::string& client_id,
                                   const std::string& team_id,
                                   const std::string& key_id,
                                   const std::string& private_key,
                                   int duration,
                                   json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
