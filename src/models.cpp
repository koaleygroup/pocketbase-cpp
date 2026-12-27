#include <pocketbase/models.hpp>

namespace pocketbase {

BaseModel::BaseModel(json data) { load(std::move(data)); }

void BaseModel::load(json data) {
    data_ = data.is_object() ? std::move(data) : json::object();
}

std::string BaseModel::id() const { return data_.value("id", std::string{}); }
std::string BaseModel::created() const { return data_.value("created", std::string{}); }
std::string BaseModel::updated() const { return data_.value("updated", std::string{}); }

RecordModel::RecordModel(json data) : BaseModel(std::move(data)) {}

std::string RecordModel::collection_id() const {
    return data_.value("collectionId", std::string{});
}

std::string RecordModel::collection_name() const {
    return data_.value("collectionName", std::string{});
}

json RecordModel::expand() const {
    if (data_.contains("expand") && data_["expand"].is_object()) {
        return data_["expand"];
    }
    return json::object();
}

std::optional<RecordModel> RecordModel::expanded_one(const std::string& rel_field) const {
    const auto exp = expand();
    if (!exp.contains(rel_field)) {
        return std::nullopt;
    }
    const auto& value = exp[rel_field];
    if (value.is_object()) {
        return RecordModel(value);
    }
    if (value.is_array() && !value.empty() && value.front().is_object()) {
        return RecordModel(value.front());
    }
    return std::nullopt;
}

std::vector<RecordModel> RecordModel::expanded_all(const std::string& rel_field) const {
    std::vector<RecordModel> out;
    const auto exp = expand();
    if (!exp.contains(rel_field)) {
        return out;
    }
    const auto& value = exp[rel_field];
    if (value.is_array()) {
        for (const auto& item : value) {
            if (item.is_object()) {
                out.emplace_back(item);
            }
        }
    } else if (value.is_object()) {
        out.emplace_back(value);
    }
    return out;
}

CollectionModel::CollectionModel(json data) : BaseModel(std::move(data)) {}

std::string CollectionModel::name() const { return data_.value("name", std::string{}); }
std::string CollectionModel::type() const { return data_.value("type", std::string{"base"}); }
bool CollectionModel::system() const { return data_.value("system", false); }

json CollectionModel::fields() const {
    if (data_.contains("fields") && data_["fields"].is_array()) {
        return data_["fields"];
    }
    return json::array();
}

LogModel::LogModel(json data) : BaseModel(std::move(data)) {}

int LogModel::level() const { return data_.value("level", 0); }
std::string LogModel::message() const { return data_.value("message", std::string{}); }

}  // namespace pocketbase
