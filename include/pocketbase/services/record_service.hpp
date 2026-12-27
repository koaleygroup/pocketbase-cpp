#pragma once

#include <string>

#include <pocketbase/json.hpp>

namespace pocketbase {

class Client;

class RecordService {
public:
    RecordService(Client& client, std::string collection_id_or_name);

    const std::string& collection_id_or_name() const { return collection_id_or_name_; }
    std::string base_collection_path() const;
    std::string base_crud_path() const;

private:
    Client* client_;
    std::string collection_id_or_name_;
};

}  // namespace pocketbase
