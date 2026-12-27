#pragma once

#include <optional>
#include <string>
#include <vector>

#include <pocketbase/json.hpp>

namespace pb {

class BaseModel {
public:
    BaseModel() = default;
    explicit BaseModel(json data);

    const json& data() const { return data_; }
    json& data() { return data_; }
    json toJson() const { return data_; }

    std::string id() const;
    std::string created() const;
    std::string updated() const;
    bool isNew() const { return id().empty(); }

    template <typename T>
    T get(const std::string& key, T fallback = T{}) const {
        return getPath<T>(key, std::move(fallback));
    }

    template <typename T>
    T getPath(const std::string& path, T fallback = T{}) const {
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

    std::string collectionId() const;
    std::string collectionName() const;
    json expand() const;
    std::optional<RecordModel> expandedOne(const std::string& rel_field) const;
    std::vector<RecordModel> expandedAll(const std::string& rel_field) const;
};

class CollectionModel : public BaseModel {
public:
    CollectionModel() = default;
    explicit CollectionModel(json data);

    std::string name() const;
    std::string type() const;
    bool system() const;
    json fields() const;
    bool isBase() const { return type() == "base"; }
    bool isAuth() const { return type() == "auth"; }
    bool isView() const { return type() == "view"; }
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

    static ListResult fromJson(const json& data) {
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

}  // namespace pb
