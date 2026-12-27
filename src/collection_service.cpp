#include <pocketbase/services/collection_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {

CollectionService::CollectionService(Client& client) : CrudService(client) {}

std::string CollectionService::base_crud_path() const { return "/api/collections"; }

ListResult<CollectionModel> CollectionService::get_list(int page, int per_page, json options) {
    const auto list = CrudService::get_list(page, per_page, std::move(options));
    ListResult<CollectionModel> out;
    out.page = list.page;
    out.per_page = list.per_page;
    out.total_items = list.total_items;
    out.total_pages = list.total_pages;
    out.items.reserve(list.items.size());
    for (const auto& item : list.items) {
        out.items.emplace_back(item);
    }
    return out;
}

std::vector<CollectionModel> CollectionService::get_full_list(json options) {
    std::vector<CollectionModel> out;
    for (const auto& item : CrudService::get_full_list(std::move(options))) {
        out.emplace_back(item);
    }
    return out;
}

CollectionModel CollectionService::get_one(const std::string& id, json options) {
    return CollectionModel(CrudService::get_one(id, std::move(options)));
}

CollectionModel CollectionService::create(json body, json options) {
    return CollectionModel(CrudService::create(std::move(body), std::move(options)));
}

CollectionModel CollectionService::update(const std::string& id, json body, json options) {
    return CollectionModel(CrudService::update(id, std::move(body), std::move(options)));
}

bool CollectionService::truncate(const std::string& collection_id_or_name, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client().send(base_crud_path() + "/" + encode_uri_component(collection_id_or_name) + "/truncate",
                  std::move(options));
    return true;
}

bool CollectionService::import_collections(const json& collections, bool delete_missing, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "PUT";
    options["body"] = {{"collections", collections}, {"deleteMissing", delete_missing}};
    client().send(base_crud_path() + "/import", std::move(options));
    return true;
}

std::map<std::string, CollectionModel> CollectionService::get_scaffolds(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    const auto data = client().send(base_crud_path() + "/meta/scaffolds", std::move(options));
    std::map<std::string, CollectionModel> out;
    if (data.is_object()) {
        for (auto it = data.begin(); it != data.end(); ++it) {
            out.emplace(it.key(), CollectionModel(it.value()));
        }
    }
    return out;
}

json CollectionService::get_all_oauth2_providers(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client().send(base_crud_path() + "/meta/oauth2-providers", std::move(options));
}

json CollectionService::dry_run_view_query(const std::string& query, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["query"] = query;
    options["body"] = body;
    return client().send(base_crud_path() + "/meta/dry-run-view", std::move(options));
}

}  // namespace pocketbase
