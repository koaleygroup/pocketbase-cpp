#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pocketbase/json.hpp>

namespace pocketbase {

struct FileAttachment {
    std::string field;
    std::string filename;
    std::string content_type;
    std::string path;
    std::string content;
};

struct PreparedBody {
    bool multipart = false;
    std::string json_body;
    std::vector<std::pair<std::string, std::string>> fields;
    std::vector<FileAttachment> files;
};

std::string encode_uri_component(std::string_view value);
std::string serialize_query_params(const json& params);
json normalize_send_options(json options);
PreparedBody prepare_body(const json& body, const json& files = json());

}  // namespace pocketbase
