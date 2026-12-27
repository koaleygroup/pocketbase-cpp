#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <pocketbase/cookie.hpp>
#include <pocketbase/json.hpp>

namespace pb {

using AuthRecord = json;
using OnStoreChangeFunc = std::function<void(const std::string& token, const AuthRecord& record)>;
using UnsubscribeFunc = std::function<void()>;

class BaseAuthStore {
public:
    BaseAuthStore() = default;
    virtual ~BaseAuthStore() = default;

    const std::string& token() const;
    const AuthRecord& record() const;
    const AuthRecord& model() const { return record(); }

    bool isValid() const;
    bool isSuperuser() const;
    bool isAdmin() const { return isSuperuser(); }

    virtual void save(const std::string& token, const AuthRecord& record = nullptr);
    virtual void clear();

    void loadFromCookie(const std::string& cookie, const std::string& key = "pb_auth");
    std::string exportToCookie(const CookieSerializeOptions& options = {},
                               const std::string& key = "pb_auth") const;

    UnsubscribeFunc onChange(OnStoreChangeFunc callback, bool fire_immediately = false);

protected:
    virtual void triggerChange();

    mutable std::mutex mutex_;
    std::string token_;
    AuthRecord record_ = nullptr;

private:
    std::vector<std::pair<std::size_t, OnStoreChangeFunc>> listeners_;
    std::size_t next_listener_id_ = 1;
};

class FileAuthStore : public BaseAuthStore {
public:
    explicit FileAuthStore(std::string path);

    void save(const std::string& token, const AuthRecord& record = nullptr) override;
    void clear() override;

    const std::string& path() const { return path_; }

private:
    void persistLocked() const;
    void load();

    std::string path_;
};

}  // namespace pb
