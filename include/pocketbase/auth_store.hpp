#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <pocketbase/cookie.hpp>
#include <pocketbase/json.hpp>

namespace pocketbase {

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

    bool is_valid() const;
    bool isValid() const { return is_valid(); }
    bool is_superuser() const;
    bool isSuperuser() const { return is_superuser(); }
    bool is_admin() const { return is_superuser(); }
    bool isAdmin() const { return is_superuser(); }

    virtual void save(const std::string& token, const AuthRecord& record = nullptr);
    virtual void clear();

    void load_from_cookie(const std::string& cookie, const std::string& key = "pb_auth");
    void loadFromCookie(const std::string& cookie, const std::string& key = "pb_auth") {
        load_from_cookie(cookie, key);
    }
    std::string export_to_cookie(const CookieSerializeOptions& options = {},
                                 const std::string& key = "pb_auth") const;
    std::string exportToCookie(const CookieSerializeOptions& options = {},
                               const std::string& key = "pb_auth") const {
        return export_to_cookie(options, key);
    }

    UnsubscribeFunc on_change(OnStoreChangeFunc callback, bool fire_immediately = false);
    UnsubscribeFunc onChange(OnStoreChangeFunc callback, bool fire_immediately = false) {
        return on_change(std::move(callback), fire_immediately);
    }

protected:
    virtual void trigger_change();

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
    void persist_locked() const;
    void load();

    std::string path_;
};

}  // namespace pocketbase
