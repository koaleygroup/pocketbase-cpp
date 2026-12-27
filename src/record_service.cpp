#include <pocketbase/services/record_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {
namespace {

ListResult<RecordModel> to_record_list(const ListResult<json>& list) {
    ListResult<RecordModel> out;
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

}  // namespace

RecordService::RecordService(Client& client, std::string collection_id_or_name)
    : CrudService(client), collection_id_or_name_(std::move(collection_id_or_name)) {}

std::string RecordService::base_collection_path() const {
    return "/api/collections/" + encode_uri_component(collection_id_or_name_);
}

std::string RecordService::base_crud_path() const {
    return base_collection_path() + "/records";
}

bool RecordService::is_superusers() const {
    return collection_id_or_name_ == "_superusers" || collection_id_or_name_ == "_admins";
}

ListResult<RecordModel> RecordService::get_list(int page, int per_page, json options) {
    return to_record_list(CrudService::get_list(page, per_page, std::move(options)));
}

std::vector<RecordModel> RecordService::get_full_list(json options) {
    std::vector<RecordModel> out;
    for (const auto& item : CrudService::get_full_list(std::move(options))) {
        out.emplace_back(item);
    }
    return out;
}

RecordModel RecordService::get_first_list_item(const std::string& filter, json options) {
    return RecordModel(CrudService::get_first_list_item(filter, std::move(options)));
}

RecordModel RecordService::get_one(const std::string& id, json options) {
    return RecordModel(CrudService::get_one(id, std::move(options)));
}

RecordModel RecordService::create(json body, json options) {
    return RecordModel(CrudService::create(std::move(body), std::move(options)));
}

RecordModel RecordService::update(const std::string& id, json body, json options) {
    RecordModel record(CrudService::update(id, std::move(body), std::move(options)));
    sync_auth_record_after_update(record);
    return record;
}

bool RecordService::delete_one(const std::string& id, json options) {
    const bool ok = CrudService::delete_one(id, std::move(options));
    if (ok) {
        sync_auth_record_after_delete(id);
    }
    return ok;
}

void RecordService::sync_auth_record_after_update(const RecordModel& record) {
    auto& store = client().auth_store();
    const auto current = store.record();
    if (!current.is_object()) {
        return;
    }
    if (current.value("id", std::string{}) != record.id()) {
        return;
    }
    const auto current_collection_id = current.value("collectionId", std::string{});
    const auto current_collection_name = current.value("collectionName", std::string{});
    if ((!current_collection_id.empty() && current_collection_id != record.collection_id()) ||
        (current_collection_id.empty() && !current_collection_name.empty() &&
         current_collection_name != record.collection_name() &&
         current_collection_name != collection_id_or_name_)) {
        return;
    }

    json merged = current;
    for (auto it = record.data().begin(); it != record.data().end(); ++it) {
        merged[it.key()] = it.value();
    }
    if (record.data().contains("expand") && current.contains("expand") && current["expand"].is_object()) {
        merged["expand"] = current["expand"];
        if (record.data()["expand"].is_object()) {
            for (auto it = record.data()["expand"].begin(); it != record.data()["expand"].end(); ++it) {
                merged["expand"][it.key()] = it.value();
            }
        }
    }
    store.save(store.token(), merged);
}

void RecordService::sync_auth_record_after_delete(const std::string& id) {
    auto& store = client().auth_store();
    const auto current = store.record();
    if (!current.is_object() || current.value("id", std::string{}) != id) {
        return;
    }
    const auto current_collection_id = current.value("collectionId", std::string{});
    const auto current_collection_name = current.value("collectionName", std::string{});
    if (!current_collection_id.empty() || !current_collection_name.empty()) {
        if (current_collection_name != collection_id_or_name_ &&
            current_collection_id != collection_id_or_name_ &&
            current_collection_name != "_superusers") {
            if (current_collection_name != collection_id_or_name_) {
                return;
            }
        }
    }
    if (current_collection_name == collection_id_or_name_ ||
        current_collection_id == collection_id_or_name_ ||
        (current_collection_name.empty() && current_collection_id.empty())) {
        store.clear();
    }
}

}  // namespace pocketbase
