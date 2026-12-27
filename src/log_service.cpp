#include <pocketbase/services/log_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>

namespace pb {

LogService::LogService(PocketBase& client) : client_(&client) {}

ListResult<LogModel> LogService::getList(int page, int per_page, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    if (!options.contains("query") || !options["query"].is_object()) {
        options["query"] = json::object();
    }
    options["query"]["page"] = page;
    options["query"]["perPage"] = per_page;
    return ListResult<LogModel>::fromJson(client_->send("/api/logs", std::move(options)));
}

LogModel LogService::getOne(const std::string& id, json options) {
    if (id.empty()) {
        throw ClientResponseError(client_->buildURL("/api/logs/"), 404,
                                  json{{"code", 404},
                                       {"message", "Missing required log id."},
                                       {"data", json::object()}});
    }
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return LogModel(client_->send("/api/logs/" + encodeURIComponent(id), std::move(options)));
}

json LogService::getStats(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client_->send("/api/logs/stats", std::move(options));
}

bool LogService::truncate(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client_->send("/api/logs", std::move(options));
    return true;
}

}  // namespace pb
