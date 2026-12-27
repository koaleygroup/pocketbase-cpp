#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

class FileService {
public:
    explicit FileService(Client& client);

    std::string get_url(const json& record,
                        const std::string& filename,
                        json query_params = json::object()) const;
    std::string getURL(const json& record,
                       const std::string& filename,
                       json queryParams = json::object()) const {
        return get_url(record, filename, std::move(queryParams));
    }

    std::string get_token(json options = json::object());
    std::string getToken(json options = json::object()) { return get_token(std::move(options)); }

private:
    Client* client_;
};

}  // namespace pocketbase
