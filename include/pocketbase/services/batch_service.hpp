#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <pocketbase/form.hpp>
#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

struct BatchRequest {
    std::string method;
    std::string url;
    json json_body = json::object();
    json headers = json::object();
    std::vector<FileAttachment> files;
};

class SubBatchService {
public:
    SubBatchService(std::vector<BatchRequest>& requests, std::string collection_id_or_name);

    void upsert(json body = json::object(), json options = json::object());
    void create(json body = json::object(), json options = json::object());
    void update(const std::string& id, json body = json::object(), json options = json::object());
    void delete_one(const std::string& id, json options = json::object());
    void remove(const std::string& id, json options = json::object()) {
        delete_one(id, std::move(options));
    }

private:
    void prepare_request(BatchRequest& request, json options);

    std::vector<BatchRequest>* requests_;
    std::string collection_id_or_name_;
};

class BatchService {
public:
    explicit BatchService(Client& client);

    SubBatchService& collection(const std::string& collection_id_or_name);
    json send(json options = json::object());

private:
    Client* client_;
    std::vector<BatchRequest> requests_;
    std::unordered_map<std::string, std::unique_ptr<SubBatchService>> subs_;
};

}  // namespace pocketbase
