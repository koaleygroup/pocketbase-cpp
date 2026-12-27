#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

class SQLService {
public:
    explicit SQLService(PocketBase& client);

    json run(const std::string& query, json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
