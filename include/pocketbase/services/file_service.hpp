#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

class FileService {
public:
    explicit FileService(PocketBase& client);

    std::string getURL(const json& record,
                       const std::string& filename,
                       json query_params = json::object()) const;

    std::string getToken(json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
