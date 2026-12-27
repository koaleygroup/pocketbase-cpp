#pragma once

#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

struct CronJob {
    std::string id;
    std::string expression;
};

class CronService {
public:
    explicit CronService(Client& client);

    std::vector<CronJob> get_full_list(json options = json::object());
    std::vector<CronJob> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    bool run(const std::string& job_id, json options = json::object());

private:
    Client* client_;
};

}  // namespace pocketbase
