#include <pocketbase/services/collection_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pb {

CollectionService::CollectionService(PocketBase& client) : CrudService(client) {}

std::string CollectionService::baseCrudPath() const { return "/api/collections"; }

ListResult<CollectionModel> CollectionService::getList(int page, int per_page, json options) {
    const auto list = CrudService::getList(page, per_page, std::move(options));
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

std::vector<CollectionModel> CollectionService::getFullList(json options) {
    std::vector<CollectionModel> out;
    for (const auto& item : CrudService::getFullList(std::move(options))) {
        out.emplace_back(item);
    }
    return out;
}

CollectionModel CollectionService::getOne(const std::string& id, json options) {
    return CollectionModel(CrudService::getOne(id, std::move(options)));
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
    client().send(baseCrudPath() + "/" + encodeURIComponent(collection_id_or_name) + "/truncate",
                  std::move(options));
    return true;
}

bool CollectionService::importCollections(const json& collections, bool delete_missing, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "PUT";
    options["body"] = {{"collections", collections}, {"deleteMissing", delete_missing}};
    client().send(baseCrudPath() + "/import", std::move(options));
    return true;
}

std::map<std::string, CollectionModel> CollectionService::getScaffolds(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    const auto data = client().send(baseCrudPath() + "/meta/scaffolds", std::move(options));
    std::map<std::string, CollectionModel> out;
    if (data.is_object()) {
        for (auto it = data.begin(); it != data.end(); ++it) {
            out.emplace(it.key(), CollectionModel(it.value()));
        }
    }
    return out;
}

json CollectionService::getAllOAuth2Providers(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client().send(baseCrudPath() + "/meta/oauth2-providers", std::move(options));
}

json CollectionService::dryRunViewQuery(const std::string& query, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["query"] = query;
    options["body"] = body;
    return client().send(baseCrudPath() + "/meta/dry-run-view", std::move(options));
}

}  // namespace pb
