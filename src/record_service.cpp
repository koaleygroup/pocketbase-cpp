#include <pocketbase/services/record_service.hpp>

#include <pocketbase/form.hpp>

namespace pocketbase {

RecordService::RecordService(Client& client, std::string collection_id_or_name)
    : client_(&client), collection_id_or_name_(std::move(collection_id_or_name)) {}

std::string RecordService::base_collection_path() const {
    return "/api/collections/" + encode_uri_component(collection_id_or_name_);
}

std::string RecordService::base_crud_path() const {
    return base_collection_path() + "/records";
}

}  // namespace pocketbase
