#pragma once

#include <string>
#include <vector>

#include <pocketbase/models.hpp>
#include <pocketbase/services/crud_service.hpp>

namespace pocketbase {

class Client;

class RecordService : public CrudService {
public:
    RecordService(Client& client, std::string collection_id_or_name);

    const std::string& collection_id_or_name() const { return collection_id_or_name_; }
    std::string base_collection_path() const;
    std::string base_crud_path() const override;
    bool is_superusers() const;

    ListResult<RecordModel> get_list(int page = 1, int per_page = 30, json options = json::object());
    ListResult<RecordModel> getList(int page = 1, int perPage = 30, json options = json::object()) {
        return get_list(page, perPage, std::move(options));
    }

    std::vector<RecordModel> get_full_list(json options = json::object());
    std::vector<RecordModel> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    RecordModel get_first_list_item(const std::string& filter, json options = json::object());
    RecordModel getFirstListItem(const std::string& filter, json options = json::object()) {
        return get_first_list_item(filter, std::move(options));
    }

    RecordModel get_one(const std::string& id, json options = json::object());
    RecordModel getOne(const std::string& id, json options = json::object()) {
        return get_one(id, std::move(options));
    }

    RecordModel create(json body = json::object(), json options = json::object());
    RecordModel update(const std::string& id, json body = json::object(), json options = json::object());
    bool delete_one(const std::string& id, json options = json::object());
    bool remove(const std::string& id, json options = json::object()) {
        return delete_one(id, std::move(options));
    }

private:
    void sync_auth_record_after_update(const RecordModel& record);
    void sync_auth_record_after_delete(const std::string& id);

    std::string collection_id_or_name_;
};

}  // namespace pocketbase
