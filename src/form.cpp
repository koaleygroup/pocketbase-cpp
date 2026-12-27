#include <pocketbase/form.hpp>

#include <cctype>
#include <filesystem>
#include <sstream>

namespace pocketbase {
namespace {

bool is_reserved_option_key(std::string_view key) {
    static constexpr std::string_view reserved[] = {
        "method", "headers", "body", "query", "params", "files",
        "requestKey", "$cancelKey", "$autoCancel",
    };
    for (auto item : reserved) {
        if (item == key) {
            return true;
        }
    }
    return false;
}

std::string filename_from_path(const std::string& path) {
    return std::filesystem::path(path).filename().string();
}

void append_file(PreparedBody& prepared, const std::string& field, const json& value) {
    FileAttachment file;
    file.field = field;
    if (value.is_string()) {
        file.path = value.get<std::string>();
        file.filename = filename_from_path(file.path);
    } else if (value.is_object()) {
        file.path = value.value("path", std::string{});
        file.filename = value.value("filename", filename_from_path(file.path));
        file.content_type = value.value("contentType", value.value("content_type", std::string{}));
        file.content = value.value("content", std::string{});
        if (file.filename.empty() && !file.path.empty()) {
            file.filename = filename_from_path(file.path);
        }
        if (file.filename.empty()) {
            file.filename = "file";
        }
    } else {
        return;
    }
    prepared.files.push_back(std::move(file));
    prepared.multipart = true;
}

void collect_files_from_body(PreparedBody& prepared, const json& body) {
    if (!body.is_object()) {
        return;
    }
    for (auto it = body.begin(); it != body.end(); ++it) {
        const auto& value = it.value();
        if (value.is_object() && (value.contains("path") || value.contains("content") || value.value("__file", false))) {
            append_file(prepared, it.key(), value);
        } else if (value.is_array()) {
            bool all_files = !value.empty();
            for (const auto& item : value) {
                if (!(item.is_string() || (item.is_object() && (item.contains("path") || item.contains("content"))))) {
                    all_files = false;
                    break;
                }
            }
            // Only treat arrays as files when explicitly provided via files{} to avoid
            // converting JSON array fields. Body-file arrays are handled if marked.
            (void)all_files;
        }
    }
}

std::string field_to_string(const json& value) {
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_null()) {
        return "";
    }
    if (value.is_boolean() || value.is_number()) {
        return value.dump();
    }
    return value.dump();
}

}  // namespace

std::string encode_uri_component(std::string_view value) {
    std::ostringstream out;
    out << std::hex << std::uppercase;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out << static_cast<char>(c);
        } else {
            out << '%';
            if (c < 16) {
                out << '0';
            }
            out << static_cast<int>(c);
        }
    }
    return out.str();
}

std::string serialize_query_params(const json& params) {
    if (!params.is_object() || params.empty()) {
        return {};
    }

    std::ostringstream out;
    bool first = true;
    auto append = [&](const std::string& key, const std::string& value) {
        if (!first) {
            out << '&';
        }
        first = false;
        out << encode_uri_component(key) << '=' << encode_uri_component(value);
    };

    for (auto it = params.begin(); it != params.end(); ++it) {
        const auto& value = it.value();
        if (value.is_null()) {
            continue;
        }
        if (value.is_array()) {
            for (const auto& item : value) {
                if (item.is_null()) {
                    continue;
                }
                append(it.key(), item.is_string() ? item.get<std::string>() : item.dump());
            }
            continue;
        }
        if (value.is_object()) {
            append(it.key(), value.dump());
            continue;
        }
        append(it.key(), value.is_string() ? value.get<std::string>() : value.dump());
    }
    return out.str();
}

json normalize_send_options(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    if (!options.contains("method")) {
        options["method"] = "GET";
    }
    if (!options.contains("query") || !options["query"].is_object()) {
        options["query"] = json::object();
    }
    if (options.contains("params") && options["params"].is_object()) {
        for (auto it = options["params"].begin(); it != options["params"].end(); ++it) {
            if (!options["query"].contains(it.key())) {
                options["query"][it.key()] = it.value();
            }
        }
    }

    json leftover = json::object();
    for (auto it = options.begin(); it != options.end(); ++it) {
        if (!is_reserved_option_key(it.key())) {
            leftover[it.key()] = it.value();
        }
    }
    for (auto it = leftover.begin(); it != leftover.end(); ++it) {
        if (!options["query"].contains(it.key())) {
            options["query"][it.key()] = it.value();
        }
        options.erase(it.key());
    }
    return options;
}

PreparedBody prepare_body(const json& body, const json& files) {
    PreparedBody prepared;
    json body_fields = body.is_object() ? body : json::object();

    if (files.is_object()) {
        for (auto it = files.begin(); it != files.end(); ++it) {
            if (it.value().is_array()) {
                for (const auto& item : it.value()) {
                    append_file(prepared, it.key(), item);
                }
            } else if (!it.value().is_null()) {
                append_file(prepared, it.key(), it.value());
            }
            body_fields.erase(it.key());
        }
    }

    collect_files_from_body(prepared, body_fields);
    if (!prepared.multipart && body_fields.contains("@jsonPayload")) {
        prepared.multipart = true;
    }
    if (prepared.multipart) {
        for (auto it = body_fields.begin(); it != body_fields.end(); ++it) {
            const auto& value = it.value();
            if (value.is_object() && (value.contains("path") || value.contains("content") || value.value("__file", false))) {
                continue;
            }
            if (value.is_null()) {
                continue;
            }
            prepared.fields.emplace_back(it.key(), field_to_string(value));
        }
        return prepared;
    }

    if (!body.is_null()) {
        prepared.json_body = body.dump();
    }
    return prepared;
}

}  // namespace pocketbase
