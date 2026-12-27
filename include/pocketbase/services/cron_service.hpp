#pragma once

#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pb {

class PocketBase;

struct CronJob {
    std::string id;
    std::string expression;
};

class CronService {
public:
    explicit CronService(PocketBase& client);

    std::vector<CronJob> get_full_list(json options = json::object());
    std::vector<CronJob> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    bool run(const std::string& job_id, json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
