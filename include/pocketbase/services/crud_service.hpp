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

    virtual std::string base_crud_path() const = 0;

    ListResult<json> get_list(int page = 1, int per_page = 30, json options = json::object());
    ListResult<json> getList(int page = 1, int perPage = 30, json options = json::object()) {
        return get_list(page, perPage, std::move(options));
    }

    std::vector<json> get_full_list(json options = json::object());
    std::vector<json> getFullList(json options = json::object()) { return get_full_list(std::move(options)); }
    std::vector<json> get_full_list(int batch, json options = json::object());
    std::vector<json> getFullList(int batch, json options = json::object()) {
        return get_full_list(batch, std::move(options));
    }

    json get_first_list_item(const std::string& filter, json options = json::object());
    json getFirstListItem(const std::string& filter, json options = json::object()) {
        return get_first_list_item(filter, std::move(options));
    }

    json get_one(const std::string& id, json options = json::object());
    json getOne(const std::string& id, json options = json::object()) {
        return get_one(id, std::move(options));
    }

    json create(json body = json::object(), json options = json::object());
    json update(const std::string& id, json body = json::object(), json options = json::object());
    bool delete_one(const std::string& id, json options = json::object());
    bool deleteOne(const std::string& id, json options = json::object()) {
        return delete_one(id, std::move(options));
    }

protected:
    PocketBase& client() { return *client_; }
    const PocketBase& client() const { return *client_; }

private:
    json merge_list_options(json options, int page, int per_page) const;

    PocketBase* client_;
};

}  // namespace pb
