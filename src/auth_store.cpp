#include <pocketbase/auth_store.hpp>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#include <pocketbase/cookie.hpp>
#include <pocketbase/jwt.hpp>

namespace pocketbase {

const std::string& BaseAuthStore::token() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return token_;
}

const AuthRecord& BaseAuthStore::record() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return record_;
}

bool BaseAuthStore::is_valid() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return is_token_valid(token_);
}

bool BaseAuthStore::is_superuser() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (token_.empty()) {
        return false;
    }
    const auto payload = get_token_payload(token_);
    if (payload.value("collectionId", std::string{}) == "pbc_3142635823" ||
        payload.value("type", std::string{}) == "admin") {
        return true;
    }
    if (record_.is_object()) {
        const auto name = record_.value("collectionName", std::string{});
        if (name == "_superusers" || name == "_admins") {
            return true;
        }
    }
    return payload.value("collectionName", std::string{}) == "_superusers";
}

void BaseAuthStore::save(const std::string& token, const AuthRecord& record) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        token_ = token;
        record_ = record.is_null() ? json(nullptr) : record;
    }
    trigger_change();
}

void BaseAuthStore::clear() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        token_.clear();
        record_ = nullptr;
    }
    trigger_change();
}

UnsubscribeFunc BaseAuthStore::on_change(OnStoreChangeFunc callback, bool fire_immediately) {
    std::size_t id = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = next_listener_id_++;
        listeners_.emplace_back(id, callback);
    }
    if (fire_immediately) {
        callback(token(), record());
    }
    return [this, id]() {
        std::lock_guard<std::mutex> lock(mutex_);
        listeners_.erase(std::remove_if(listeners_.begin(), listeners_.end(),
                                        [id](const auto& item) { return item.first == id; }),
                         listeners_.end());
    };
}

void BaseAuthStore::load_from_cookie(const std::string& cookie, const std::string& key) {
    const auto parsed = cookie_parse(cookie);
    json data = json::object();
    auto it = parsed.find(key);
    if (it != parsed.end() && !it->second.empty()) {
        try {
            data = json::parse(it->second);
            if (!data.is_object()) {
                data = json::object();
            }
        } catch (...) {
            data = json::object();
        }
    }
    const auto token = data.value("token", std::string{});
    AuthRecord record = nullptr;
    if (data.contains("record") && !data["record"].is_null()) {
        record = data["record"];
    } else if (data.contains("model") && !data["model"].is_null()) {
        record = data["model"];
    }
    save(token, record);
}

std::string BaseAuthStore::export_to_cookie(const CookieSerializeOptions& options,
                                            const std::string& key) const {
    CookieSerializeOptions merged;
    merged.secure = true;
    merged.http_only = true;
    merged.same_site = "Strict";
    merged.path = "/";
    merged = options;
    if (merged.path.empty()) {
        merged.path = "/";
    }

    const auto payload = get_token_payload(token());
    if (payload.contains("exp") && payload["exp"].is_number()) {
        const auto exp = payload["exp"].get<std::time_t>();
        std::tm tm{};
#ifdef _WIN32
        gmtime_s(&tm, &exp);
#else
        gmtime_r(&exp, &tm);
#endif
        std::ostringstream expires;
        expires << std::put_time(&tm, "%a, %d %b %Y %H:%M:%S GMT");
        merged.expires = expires.str();
    }

    json raw = {
        {"token", token()},
        {"record", record().is_null() ? json(nullptr) : record()},
    };
    auto result = cookie_serialize(key, raw.dump(), merged);
    if (raw["record"].is_object() && result.size() > 4096) {
        json slim = {
            {"id", raw["record"].value("id", json(nullptr))},
            {"email", raw["record"].value("email", json(nullptr))},
        };
        for (const auto* prop : {"collectionId", "collectionName", "verified"}) {
            if (raw["record"].contains(prop)) {
                slim[prop] = raw["record"][prop];
            }
        }
        raw["record"] = slim;
        result = cookie_serialize(key, raw.dump(), merged);
    }
    return result;
}

FileAuthStore::FileAuthStore(std::string path) : path_(std::move(path)) {
    load();
}

void FileAuthStore::save(const std::string& token, const AuthRecord& record) {
    BaseAuthStore::save(token, record);
    persist_locked();
}

void FileAuthStore::clear() {
    BaseAuthStore::clear();
    persist_locked();
}

void FileAuthStore::persist_locked() const {
    json data = {
        {"token", token()},
        {"record", record().is_null() ? json(nullptr) : record()},
    };
    std::ofstream out(path_, std::ios::trunc);
    if (out) {
        out << data.dump();
    }
}

void FileAuthStore::load() {
    std::ifstream in(path_);
    if (!in) {
        return;
    }
    try {
        json data;
        in >> data;
        if (!data.is_object()) {
            return;
        }
        BaseAuthStore::save(data.value("token", std::string{}),
                            data.contains("record") ? data["record"] : json(nullptr));
    } catch (...) {
    }
}

void BaseAuthStore::trigger_change() {
    std::vector<OnStoreChangeFunc> callbacks;
    std::string token;
    AuthRecord record;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        token = token_;
        record = record_;
        callbacks.reserve(listeners_.size());
        for (const auto& listener : listeners_) {
            callbacks.push_back(listener.second);
        }
    }
    for (auto& callback : callbacks) {
        if (callback) {
            callback(token, record);
        }
    }
}

}  // namespace pocketbase
