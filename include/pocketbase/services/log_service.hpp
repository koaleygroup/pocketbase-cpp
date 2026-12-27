#pragma once

#include <string>

#include <pocketbase/models.hpp>

namespace pocketbase {

class Client;

class LogService {
public:
    explicit LogService(Client& client);

    ListResult<LogModel> get_list(int page = 1, int per_page = 30, json options = json::object());
    ListResult<LogModel> getList(int page = 1, int perPage = 30, json options = json::object()) {
        return get_list(page, perPage, std::move(options));
    }

    LogModel get_one(const std::string& id, json options = json::object());
    LogModel getOne(const std::string& id, json options = json::object()) {
        return get_one(id, std::move(options));
    }

    json get_stats(json options = json::object());
    json getStats(json options = json::object()) { return get_stats(std::move(options)); }

    bool truncate(json options = json::object());

private:
    Client* client_;
};

}  // namespace pocketbase
