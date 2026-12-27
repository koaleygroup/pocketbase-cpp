#pragma once

#include <string>

#include <pocketbase/models.hpp>

namespace pb {

class PocketBase;

class LogService {
public:
    explicit LogService(PocketBase& client);

    ListResult<LogModel> getList(int page = 1, int per_page = 30, json options = json::object());

    LogModel getOne(const std::string& id, json options = json::object());

    json getStats(json options = json::object());

    bool truncate(json options = json::object());

private:
    PocketBase* client_;
};

}  // namespace pb
