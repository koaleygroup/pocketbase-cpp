#pragma once

#include <map>
#include <string>
#include <vector>

#include <pocketbase/models.hpp>
#include <pocketbase/services/crud_service.hpp>

namespace pocketbase {

class CollectionService : public CrudService {
public:
    explicit CollectionService(Client& client);

    std::string base_crud_path() const override;

    ListResult<CollectionModel> get_list(int page = 1, int per_page = 30, json options = json::object());
    ListResult<CollectionModel> getList(int page = 1, int perPage = 30, json options = json::object()) {
        return get_list(page, perPage, std::move(options));
    }

    std::vector<CollectionModel> get_full_list(json options = json::object());
    std::vector<CollectionModel> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    CollectionModel get_one(const std::string& id, json options = json::object());
    CollectionModel getOne(const std::string& id, json options = json::object()) {
        return get_one(id, std::move(options));
    }

    CollectionModel create(json body = json::object(), json options = json::object());
    CollectionModel update(const std::string& id, json body = json::object(), json options = json::object());

    bool truncate(const std::string& collection_id_or_name, json options = json::object());
    bool import_collections(const json& collections, bool delete_missing = false, json options = json::object());
    bool importCollections(const json& collections, bool deleteMissing = false, json options = json::object()) {
        return import_collections(collections, deleteMissing, std::move(options));
    }

    std::map<std::string, CollectionModel> get_scaffolds(json options = json::object());
    std::map<std::string, CollectionModel> getScaffolds(json options = json::object()) {
        return get_scaffolds(std::move(options));
    }

    json get_all_oauth2_providers(json options = json::object());
    json getAllOAuth2Providers(json options = json::object()) {
        return get_all_oauth2_providers(std::move(options));
    }

    json dry_run_view_query(const std::string& query, json options = json::object());
    json dryRunViewQuery(const std::string& query, json options = json::object()) {
        return dry_run_view_query(query, std::move(options));
    }
};

}  // namespace pocketbase
