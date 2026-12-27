#include <pocketbase/services/batch_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {
namespace {

bool is_file_value(const json& value) {
    if (value.is_object() && (value.contains("path") || value.contains("content") || value.value("__file", false))) {
        return true;
    }
    return false;
}

FileAttachment to_attachment(const std::string& field, const json& value) {
    FileAttachment file;
    file.field = field;
    if (value.is_string()) {
        file.path = value.get<std::string>();
        const auto slash = file.path.find_last_of("/\\");
        file.filename = slash == std::string::npos ? file.path : file.path.substr(slash + 1);
    } else if (value.is_object()) {
        file.path = value.value("path", std::string{});
        file.filename = value.value("filename", std::string{});
        file.content_type = value.value("contentType", value.value("content_type", std::string{}));
        file.content = value.value("content", std::string{});
        if (file.filename.empty() && !file.path.empty()) {
            const auto slash = file.path.find_last_of("/\\");
            file.filename = slash == std::string::npos ? file.path : file.path.substr(slash + 1);
        }
        if (file.filename.empty()) {
            file.filename = "file";
        }
    }
    return file;
}

}  // namespace

SubBatchService::SubBatchService(std::vector<BatchRequest>& requests, std::string collection_id_or_name)
    : requests_(&requests), collection_id_or_name_(std::move(collection_id_or_name)) {}

void SubBatchService::upsert(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["body"] = std::move(body);
    BatchRequest request;
    request.method = "PUT";
    request.url = "/api/collections/" + encode_uri_component(collection_id_or_name_) + "/records";
    prepare_request(request, std::move(options));
    requests_->push_back(std::move(request));
}

void SubBatchService::create(json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["body"] = std::move(body);
    BatchRequest request;
    request.method = "POST";
    request.url = "/api/collections/" + encode_uri_component(collection_id_or_name_) + "/records";
    prepare_request(request, std::move(options));
    requests_->push_back(std::move(request));
}

void SubBatchService::update(const std::string& id, json body, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["body"] = std::move(body);
    BatchRequest request;
    request.method = "PATCH";
    request.url = "/api/collections/" + encode_uri_component(collection_id_or_name_) + "/records/" +
                  encode_uri_component(id);
    prepare_request(request, std::move(options));
    requests_->push_back(std::move(request));
}

void SubBatchService::delete_one(const std::string& id, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    BatchRequest request;
    request.method = "DELETE";
    request.url = "/api/collections/" + encode_uri_component(collection_id_or_name_) + "/records/" +
                  encode_uri_component(id);
    prepare_request(request, std::move(options));
    requests_->push_back(std::move(request));
}

void SubBatchService::prepare_request(BatchRequest& request, json options) {
    options = normalize_send_options(std::move(options));
    request.headers = options.contains("headers") && options["headers"].is_object() ? options["headers"]
                                                                                    : json::object();
    request.json_body = json::object();

    const auto query = serialize_query_params(options.value("query", json::object()));
    if (!query.empty()) {
        request.url += (request.url.find('?') == std::string::npos ? "?" : "&") + query;
    }

    json body = options.contains("body") ? options["body"] : json::object();
    if (options.contains("files") && options["files"].is_object()) {
        if (!body.is_object()) {
            body = json::object();
        }
        for (auto it = options["files"].begin(); it != options["files"].end(); ++it) {
            body[it.key()] = it.value();
        }
    }
    if (!body.is_object()) {
        return;
    }

    for (auto it = body.begin(); it != body.end(); ++it) {
        const auto& value = it.value();
        if (is_file_value(value)) {
            request.files.push_back(to_attachment(it.key(), value));
            continue;
        }
        if (value.is_array()) {
            json found_files = json::array();
            json found_regular = json::array();
            for (const auto& item : value) {
                if (is_file_value(item)) {
                    found_files.push_back(item);
                } else {
                    found_regular.push_back(item);
                }
            }
            if (!found_files.empty() && found_files.size() == value.size()) {
                for (const auto& file : found_files) {
                    request.files.push_back(to_attachment(it.key(), file));
                }
            } else {
                request.json_body[it.key()] = found_regular;
                if (!found_files.empty()) {
                    std::string file_key = it.key();
                    if (file_key.front() != '+' && file_key.back() != '+') {
                        file_key.push_back('+');
                    }
                    for (const auto& file : found_files) {
                        request.files.push_back(to_attachment(file_key, file));
                    }
                }
            }
            continue;
        }
        request.json_body[it.key()] = value;
    }
}

BatchService::BatchService(Client& client) : client_(&client) {}

SubBatchService& BatchService::collection(const std::string& collection_id_or_name) {
    auto it = subs_.find(collection_id_or_name);
    if (it == subs_.end()) {
        it = subs_
                 .emplace(collection_id_or_name,
                          std::make_unique<SubBatchService>(requests_, collection_id_or_name))
                 .first;
    }
    return *it->second;
}

json BatchService::send(json options) {
    json json_data = json::array();
    json files = json::object();

    for (std::size_t i = 0; i < requests_.size(); ++i) {
        const auto& req = requests_[i];
        json_data.push_back({
            {"method", req.method},
            {"url", req.url},
            {"headers", req.headers},
            {"body", req.json_body},
        });
        for (const auto& file : req.files) {
            const auto key = "requests." + std::to_string(i) + "." + file.field;
            json item = {
                {"path", file.path},
                {"filename", file.filename},
                {"contentType", file.content_type},
                {"content", file.content},
                {"__file", true},
            };
            if (!files.contains(key)) {
                files[key] = json::array();
            }
            files[key].push_back(std::move(item));
        }
    }

    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    options["body"] = {{"@jsonPayload", json{{"requests", json_data}}.dump()}};
    options["files"] = files;
    return client_->send("/api/batch", std::move(options));
}

}  // namespace pocketbase
