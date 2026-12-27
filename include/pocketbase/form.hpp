#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pocketbase/json.hpp>

namespace pb {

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

std::string encodeURIComponent(std::string_view value);
std::string serializeQueryParams(const json& params);
json normalizeSendOptions(json options);
PreparedBody prepareBody(const json& body, const json& files = json());

}  // namespace pb
