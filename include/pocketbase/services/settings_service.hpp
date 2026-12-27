#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

class SettingsService {
public:
    explicit SettingsService(Client& client);

    json get_all(json options = json::object());
    json getAll(json options = json::object()) { return get_all(std::move(options)); }

    json update(json body = json::object(), json options = json::object());

    bool test_s3(const std::string& filesystem = "storage", json options = json::object());
    bool testS3(const std::string& filesystem = "storage", json options = json::object()) {
        return test_s3(filesystem, std::move(options));
    }

    bool test_email(const std::string& collection_id_or_name,
                    const std::string& to_email,
                    const std::string& email_template,
                    json options = json::object());
    bool testEmail(const std::string& collectionIdOrName,
                   const std::string& toEmail,
                   const std::string& emailTemplate,
                   json options = json::object()) {
        return test_email(collectionIdOrName, toEmail, emailTemplate, std::move(options));
    }

    json generate_apple_client_secret(const std::string& client_id,
                                      const std::string& team_id,
                                      const std::string& key_id,
                                      const std::string& private_key,
                                      int duration,
                                      json options = json::object());
    json generateAppleClientSecret(const std::string& clientId,
                                   const std::string& teamId,
                                   const std::string& keyId,
                                   const std::string& privateKey,
                                   int duration,
                                   json options = json::object()) {
        return generate_apple_client_secret(clientId, teamId, keyId, privateKey, duration, std::move(options));
    }

private:
    Client* client_;
};

}  // namespace pocketbase
