#include <pocketbase/services/file_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pb {

FileService::FileService(PocketBase& client) : client_(&client) {}

std::string FileService::getURL(const json& record,
                                const std::string& filename,
                                json query_params) const {
    const auto collection = record.value("collectionId", record.value("collectionName", std::string{}));
    const auto id = record.value("id", std::string{});
    if (filename.empty() || id.empty() || collection.empty()) {
        return {};
    }

    std::string result = client_->buildURL("/api/files/" + encodeURIComponent(collection) + "/" +
                                           encodeURIComponent(id) + "/" + encodeURIComponent(filename));

    if (!query_params.is_object()) {
        query_params = json::object();
    }
    if (query_params.contains("download") && query_params["download"].is_boolean() &&
        !query_params["download"].get<bool>()) {
        query_params.erase("download");
    }

    const auto params = serializeQueryParams(query_params);
    if (!params.empty()) {
        result += (result.find('?') == std::string::npos ? "?" : "&") + params;
    }
    return result;
}

std::string FileService::getToken(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    const auto data = client_->send("/api/files/token", std::move(options));
    return data.value("token", std::string{});
}

}  // namespace pb
