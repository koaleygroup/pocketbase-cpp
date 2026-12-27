#include <pocketbase/services/crud_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {

CrudService::CrudService(Client& client) : client_(&client) {}

json CrudService::merge_list_options(json options, int page, int per_page) const {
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

ListResult<json> CrudService::get_list(int page, int per_page, json options) {
    const auto data = client_->send(base_crud_path(), merge_list_options(std::move(options), page, per_page));
    return ListResult<json>::from_json(data);
}

std::vector<json> CrudService::get_full_list(json options) {
    int batch = 1000;
    if (options.is_object() && options.contains("batch") && options["batch"].is_number_integer()) {
        batch = options["batch"].get<int>();
        options.erase("batch");
    }
    return get_full_list(batch, std::move(options));
}

std::vector<json> CrudService::get_full_list(int batch, json options) {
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
        auto list = get_list(page, batch, options);
        result.insert(result.end(), list.items.begin(), list.items.end());
        if (static_cast<int>(list.items.size()) < batch) {
            break;
        }
        ++page;
    }
    return result;
}

json CrudService::get_first_list_item(const std::string& filter, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["filter"] = filter;
    options["skipTotal"] = true;
    auto list = get_list(1, 1, std::move(options));
    if (list.items.empty()) {
        throw ClientResponseError(client_->build_url(base_crud_path()), 404,
                                  json{{"message", "The requested resource wasn't found."}});
    }
    return list.items.front();
}

json CrudService::get_one(const std::string& id, json options) {
    if (id.empty()) {
        throw ClientResponseError(client_->build_url(base_crud_path() + "/"), 404,
                                  json{{"code", 404},
                                       {"message", "Missing required record id."},
                                       {"data", json::object()}});
    }
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client_->send(base_crud_path() + "/" + encode_uri_component(id), std::move(options));
}

json CrudService::create(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    options["body"] = std::move(body);
    return client_->send(base_crud_path(), std::move(options));
}

json CrudService::update(const std::string& id, json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "PATCH";
    options["body"] = std::move(body);
    return client_->send(base_crud_path() + "/" + encode_uri_component(id), std::move(options));
}

bool CrudService::delete_one(const std::string& id, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client_->send(base_crud_path() + "/" + encode_uri_component(id), std::move(options));
    return true;
}

}  // namespace pocketbase
