#include <pocketbase/services/crud_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>

namespace pb {

CrudService::CrudService(PocketBase& client) : client_(&client) {}

json CrudService::mergeListOptions(json options, int page, int per_page) const {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    if (!options.contains("query") || !options["query"].is_object()) {
        options["query"] = json::object();
    }
    options["query"]["page"] = page;
    options["query"]["perPage"] = per_page;
    return options;
}

ListResult<json> CrudService::getList(int page, int per_page, json options) {
    const auto data = client_->send(baseCrudPath(), mergeListOptions(std::move(options), page, per_page));
    return ListResult<json>::fromJson(data);
}

std::vector<json> CrudService::getFullList(json options) {
    int batch = 1000;
    if (options.is_object() && options.contains("batch") && options["batch"].is_number_integer()) {
        batch = options["batch"].get<int>();
        options.erase("batch");
    }
    return getFullList(batch, std::move(options));
}

std::vector<json> CrudService::getFullList(int batch, json options) {
    if (batch <= 0) {
        batch = 1000;
    }
    if (!options.is_object()) {
        options = json::object();
    }
    if (!options.contains("skipTotal") && !(options.contains("query") && options["query"].contains("skipTotal"))) {
        options["skipTotal"] = true;
    }

    std::vector<json> result;
    int page = 1;
    while (true) {
        auto list = getList(page, batch, options);
        result.insert(result.end(), list.items.begin(), list.items.end());
        if (static_cast<int>(list.items.size()) < batch) {
            break;
        }
        ++page;
    }
    return result;
}

json CrudService::getFirstListItem(const std::string& filter, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["filter"] = filter;
    options["skipTotal"] = true;
    auto list = getList(1, 1, std::move(options));
    if (list.items.empty()) {
        throw ClientResponseError(client_->buildURL(baseCrudPath()), 404,
                                  json{{"message", "The requested resource wasn't found."}});
    }
    return list.items.front();
}

json CrudService::getOne(const std::string& id, json options) {
    if (id.empty()) {
        throw ClientResponseError(client_->buildURL(baseCrudPath() + "/"), 404,
                                  json{{"code", 404},
                                       {"message", "Missing required record id."},
                                       {"data", json::object()}});
    }
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client_->send(baseCrudPath() + "/" + encodeURIComponent(id), std::move(options));
}

json CrudService::create(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    options["body"] = std::move(body);
    return client_->send(baseCrudPath(), std::move(options));
}

json CrudService::update(const std::string& id, json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "PATCH";
    options["body"] = std::move(body);
    return client_->send(baseCrudPath() + "/" + encodeURIComponent(id), std::move(options));
}

bool CrudService::deleteOne(const std::string& id, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client_->send(baseCrudPath() + "/" + encodeURIComponent(id), std::move(options));
    return true;
}

}  // namespace pb
