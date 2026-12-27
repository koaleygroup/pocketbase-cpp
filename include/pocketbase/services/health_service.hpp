#pragma once

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

class HealthService {
public:
    explicit HealthService(PocketBase& client);

    json check(json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
