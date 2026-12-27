#include <pocketbase/services/sql_service.hpp>

#include <pocketbase/client.hpp>

namespace pocketbase {

SQLService::SQLService(Client& client) : client_(&client) {}

json SQLService::run(const std::string& query, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["query"] = query;
    options["body"] = body;
    return client_->send("/api/sql", std::move(options));
}

}  // namespace pocketbase
