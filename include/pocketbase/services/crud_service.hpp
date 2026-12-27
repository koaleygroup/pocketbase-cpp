#pragma once

#include <string>
#include <vector>

#include <pocketbase/json.hpp>
#include <pocketbase/models.hpp>

namespace pb {

class PocketBase;

class CrudService {
public:
    explicit CrudService(PocketBase& client);
    virtual ~CrudService() = default;

    virtual std::string baseCrudPath() const = 0;

    ListResult<json> getList(int page = 1, int per_page = 30, json options = json::object());

    std::vector<json> getFullList(json options = json::object());
    std::vector<json> getFullList(int batch, json options = json::object());

    json getFirstListItem(const std::string& filter, json options = json::object());

    json getOne(const std::string& id, json options = json::object());

    json create(json body = json::object(), json options = json::object());
    json update(const std::string& id, json body = json::object(), json options = json::object());
    bool deleteOne(const std::string& id, json options = json::object());

protected:
    PocketBase& client() { return *client_; }
    const PocketBase& client() const { return *client_; }

private:
    json mergeListOptions(json options, int page, int per_page) const;

    PocketBase* client_;
};

}  // namespace pb
