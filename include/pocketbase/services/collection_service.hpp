#pragma once

#include <map>
#include <string>
#include <vector>

#include <pocketbase/models.hpp>
#include <pocketbase/services/crud_service.hpp>

namespace pb {

class CollectionService : public CrudService {
public:
    explicit CollectionService(PocketBase& client);

    std::string baseCrudPath() const override;

    ListResult<CollectionModel> getList(int page = 1, int per_page = 30, json options = json::object());

    std::vector<CollectionModel> getFullList(json options = json::object());

    CollectionModel getOne(const std::string& id, json options = json::object());

    CollectionModel create(json body = json::object(), json options = json::object());
    CollectionModel update(const std::string& id, json body = json::object(), json options = json::object());

    bool truncate(const std::string& collection_id_or_name, json options = json::object());
    bool importCollections(const json& collections, bool delete_missing = false, json options = json::object());

    std::map<std::string, CollectionModel> getScaffolds(json options = json::object());

    json getAllOAuth2Providers(json options = json::object());

    json dryRunViewQuery(const std::string& query, json options = json::object());
};

}  // namespace pb
