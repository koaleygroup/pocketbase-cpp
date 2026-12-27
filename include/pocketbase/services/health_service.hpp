#pragma once

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

class HealthService {
public:
    explicit HealthService(Client& client);

    json check(json options = json::object());

private:
    Client* client_;
};

}  // namespace pocketbase
