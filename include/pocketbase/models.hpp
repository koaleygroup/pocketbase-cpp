#pragma once

#include <optional>
#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pocketbase {

class BaseModel {
public:
    BaseModel() = default;
    explicit BaseModel(json data);

    const json& data() const { return data_; }
    json& data() { return data_; }
    json to_json() const { return data_; }

    std::string id() const;
    std::string created() const;
    std::string updated() const;
    bool is_new() const { return id().empty(); }

    template <typename T>
    T get(const std::string& key, T fallback = T{}) const {
        return get_path<T>(key, std::move(fallback));
    }

    template <typename T>
    T get_path(const std::string& path, T fallback = T{}) const {
        const json* current = &data_;
        std::string part;
        for (std::size_t i = 0; i <= path.size(); ++i) {
            if (i == path.size() || path[i] == '.') {
                if (!current->is_object() || !current->contains(part)) {
                    return fallback;
                }
                current = &(*current)[part];
                part.clear();
            } else {
                part.push_back(path[i]);
            }
        }
        try {
            return current->get<T>();
        } catch (...) {
            return fallback;
        }
    }

    void load(json data);

protected:
    json data_ = json::object();
};

class RecordModel : public BaseModel {
public:
    RecordModel() = default;
    explicit RecordModel(json data);

    std::string collection_id() const;
    std::string collection_name() const;
    json expand() const;
    std::optional<RecordModel> expanded_one(const std::string& rel_field) const;
    std::vector<RecordModel> expanded_all(const std::string& rel_field) const;
};

class CollectionModel : public BaseModel {
public:
    CollectionModel() = default;
    explicit CollectionModel(json data);

    std::string name() const;
    std::string type() const;
    bool system() const;
    json fields() const;
    bool is_base() const { return type() == "base"; }
    bool is_auth() const { return type() == "auth"; }
    bool is_view() const { return type() == "view"; }
};

class LogModel : public BaseModel {
public:
    LogModel() = default;
    explicit LogModel(json data);

    int level() const;
    std::string message() const;
};

template <typename T>
class ListResult {
public:
    int page = 1;
    int per_page = 0;
    int total_items = 0;
    int total_pages = 0;
    std::vector<T> items;

    static ListResult from_json(const json& data) {
        ListResult result;
        result.page = data.value("page", 1);
        result.per_page = data.value("perPage", 0);
        result.total_items = data.value("totalItems", 0);
        result.total_pages = data.value("totalPages", 0);
        if (data.contains("items") && data["items"].is_array()) {
            for (const auto& item : data["items"]) {
                result.items.emplace_back(item);
            }
        }
        return result;
    }
};

struct RecordAuthResponse {
    std::string token;
    RecordModel record;
    json meta = json::object();
};

struct AuthMethodsList {
    json raw = json::object();
};

struct OTPResponse {
    std::string otp_id;
};

struct RecordSubscription {
    std::string action;
    RecordModel record;
};

}  // namespace pocketbase
