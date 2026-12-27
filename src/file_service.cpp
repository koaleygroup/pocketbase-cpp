#include <pocketbase/services/file_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {

FileService::FileService(Client& client) : client_(&client) {}

std::string FileService::get_url(const json& record,
                                 const std::string& filename,
                                 json query_params) const {
    const auto collection = record.value("collectionId", record.value("collectionName", std::string{}));
    const auto id = record.value("id", std::string{});
    if (filename.empty() || id.empty() || collection.empty()) {
        return {};
    }

    std::string result = client_->build_url("/api/files/" + encode_uri_component(collection) + "/" +
                                            encode_uri_component(id) + "/" + encode_uri_component(filename));

    if (!query_params.is_object()) {
        query_params = json::object();
    }
    if (query_params.contains("download") && query_params["download"].is_boolean() &&
        !query_params["download"].get<bool>()) {
        query_params.erase("download");
    }

    const auto params = serialize_query_params(query_params);
    if (!params.empty()) {
        result += (result.find('?') == std::string::npos ? "?" : "&") + params;
    }
    return result;
}

std::string FileService::get_token(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    const auto data = client_->send("/api/files/token", std::move(options));
    return data.value("token", std::string{});
}

}  // namespace pocketbase
