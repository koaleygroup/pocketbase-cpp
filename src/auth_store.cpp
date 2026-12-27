#include <pocketbase/auth_store.hpp>

#include <algorithm>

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
