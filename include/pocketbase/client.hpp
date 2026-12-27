#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include <pocketbase/auth_store.hpp>
#include <pocketbase/filter.hpp>
#include <pocketbase/http.hpp>
#include <pocketbase/json.hpp>
#include <pocketbase/sse.hpp>

namespace pb {

class BackupService;
class BatchService;
class CollectionService;
class CronService;
class FileService;
class HealthService;
class LogService;
class RealtimeService;
class RecordService;
class SettingsService;
class SQLService;

class PocketBase {
public:
    explicit PocketBase(std::string base_url = "/",
                        std::shared_ptr<BaseAuthStore> auth_store = nullptr,
                        std::string lang = "en-US",
                        std::shared_ptr<HttpTransport> transport = nullptr,
                        std::shared_ptr<SseTransport> sse_transport = nullptr);
    ~PocketBase();
    PocketBase(const PocketBase&) = delete;
    PocketBase& operator=(const PocketBase&) = delete;
    PocketBase(PocketBase&&) = delete;
    PocketBase& operator=(PocketBase&&) = delete;

    const std::string& baseURL() const { return base_url_; }
    void setBaseURL(std::string url) { base_url_ = std::move(url); }

    const std::string& lang() const { return lang_; }
    void setLang(std::string lang) { lang_ = std::move(lang); }

    BaseAuthStore& authStore() { return *auth_store_; }
    const BaseAuthStore& authStore() const { return *auth_store_; }

    HttpTransport& transport() { return *transport_; }
    std::shared_ptr<HttpTransport> sharedTransport() const { return transport_; }
    SseTransport& sseTransport() { return *sse_transport_; }
    std::shared_ptr<SseTransport> sharedSseTransport() const { return sse_transport_; }

    std::string buildURL(const std::string& path) const;

    json send(const std::string& path, json options = json::object());

    PocketBase& autoCancellation(bool enable);
    PocketBase& cancelRequest(const std::string& request_key);
    PocketBase& cancelAllRequests();

    PocketBase& autoClearAuthStore(bool enable);

    std::function<json(std::string& url, json& options)> beforeSend;
    std::function<json(const HttpResponse& response, json data, const json& options)> afterSend;

    std::string filter(std::string_view expr, const json& params = json::object()) const {
        return pb::filter(expr, params);
    }

    RecordService& collection(const std::string& id_or_name);
    RecordService& admins() { return collection("_superusers"); }

    FileService& files();
    const FileService& files() const;
    CollectionService& collections();
    const CollectionService& collections() const;
    LogService& logs();
    const LogService& logs() const;
    HealthService& health();
    const HealthService& health() const;
    SettingsService& settings();
    const SettingsService& settings() const;
    BackupService& backups();
    const BackupService& backups() const;
    CronService& crons();
    const CronService& crons() const;
    SQLService& sql();
    const SQLService& sql() const;
    RealtimeService& realtime();
    const RealtimeService& realtime() const;

    std::unique_ptr<BatchService> createBatch();

    std::chrono::milliseconds timeout{120000};

private:
    std::string base_url_;
    std::string lang_;
    std::shared_ptr<BaseAuthStore> auth_store_;
    std::shared_ptr<HttpTransport> transport_;
    std::shared_ptr<SseTransport> sse_transport_;
    std::unordered_map<std::string, std::unique_ptr<RecordService>> record_services_;
    std::unique_ptr<FileService> files_;
    std::unique_ptr<CollectionService> collections_;
    std::unique_ptr<LogService> logs_;
    std::unique_ptr<HealthService> health_;
    std::unique_ptr<SettingsService> settings_;
    std::unique_ptr<BackupService> backups_;
    std::unique_ptr<CronService> crons_;
    std::unique_ptr<SQLService> sql_;
    std::unique_ptr<RealtimeService> realtime_;
    bool enable_auto_cancellation_ = true;
    bool enable_auto_clear_auth_store_ = true;
    std::mutex cancel_mutex_;
    std::unordered_map<std::string, std::string> pending_requests_;
};

}  // namespace pb
