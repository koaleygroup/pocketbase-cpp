#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

class SQLService {
public:
    explicit SQLService(Client& client);

    json run(const std::string& query, json options = json::object());

private:
    Client* client_;
};

}  // namespace pocketbase
