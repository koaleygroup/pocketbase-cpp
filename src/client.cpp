#include <pocketbase/client.hpp>

#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>
#include <pocketbase/services/backup_service.hpp>
#include <pocketbase/services/batch_service.hpp>
#include <pocketbase/services/collection_service.hpp>
#include <pocketbase/services/cron_service.hpp>
#include <pocketbase/services/file_service.hpp>
#include <pocketbase/services/health_service.hpp>
#include <pocketbase/services/log_service.hpp>
#include <pocketbase/services/realtime_service.hpp>
#include <pocketbase/services/record_service.hpp>
#include <pocketbase/services/settings_service.hpp>
#include <pocketbase/services/sql_service.hpp>

#include <cctype>

namespace pb {
namespace {

std::string headerValue(const json& headers, const std::string& name) {
    if (!headers.is_object()) {
        return {};
    }
    std::string needle = name;
    for (char& c : needle) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        std::string key = it.key();
        for (char& c : key) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (key == needle) {
            return it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
        }
    }
    return {};
}

json parseResponseBody(const std::string& body) {
    if (body.empty()) {
        return json::object();
    }
    try {
        return json::parse(body);
    } catch (...) {
        return json::object();
    }
}

}  // namespace

PocketBase::PocketBase(std::string base_url,
               std::shared_ptr<BaseAuthStore> auth_store,
               std::string lang,
               std::shared_ptr<HttpTransport> transport,
               std::shared_ptr<SseTransport> sse_transport)
    : base_url_(std::move(base_url)),
      lang_(std::move(lang)),
      auth_store_(auth_store ? std::move(auth_store) : std::make_shared<BaseAuthStore>()),
      transport_(transport ? std::move(transport) : defaultHttpTransport()),
      sse_transport_(sse_transport ? std::move(sse_transport) : defaultSseTransport()),
      files_(std::make_unique<FileService>(*this)),
      collections_(std::make_unique<CollectionService>(*this)),
      logs_(std::make_unique<LogService>(*this)),
      health_(std::make_unique<HealthService>(*this)),
      settings_(std::make_unique<SettingsService>(*this)),
      backups_(std::make_unique<BackupService>(*this)),
      crons_(std::make_unique<CronService>(*this)),
      sql_(std::make_unique<SQLService>(*this)),
      realtime_(std::make_unique<RealtimeService>(*this)) {}

PocketBase::~PocketBase() = default;

std::string PocketBase::buildURL(const std::string& path) const {
    std::string url = base_url_;
    if (!path.empty()) {
        if (!url.empty() && url.back() != '/') {
            url.push_back('/');
        }
        url += path.front() == '/' ? path.substr(1) : path;
    }
    return url;
}

PocketBase& PocketBase::autoCancellation(bool enable) {
    enable_auto_cancellation_ = enable;
    return *this;
}

PocketBase& PocketBase::cancelRequest(const std::string& request_key) {
    {
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_.erase(request_key);
    }
    transport_->cancel(request_key);
    return *this;
}

PocketBase& PocketBase::cancelAllRequests() {
    {
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_.clear();
    }
    transport_->cancelAll();
    return *this;
}

PocketBase& PocketBase::autoClearAuthStore(bool enable) {
    enable_auto_clear_auth_store_ = enable;
    return *this;
}

json PocketBase::send(const std::string& path, json options) {
    options = normalizeSendOptions(std::move(options));
    std::string url = buildURL(path);

    if (beforeSend) {
        auto result = beforeSend(url, options);
        if (result.is_object()) {
            if (result.contains("url") && result["url"].is_string()) {
                url = result["url"].get<std::string>();
            }
            if (result.contains("options") && result["options"].is_object()) {
                options = result["options"];
            }
        }
        options = normalizeSendOptions(std::move(options));
    }

    const auto query = serializeQueryParams(options.value("query", json::object()));
    if (!query.empty()) {
        url += (url.find('?') == std::string::npos ? "?" : "&") + query;
    }

    const auto method = options.value("method", std::string("GET"));
    const json body = options.contains("body") ? options["body"] : json();
    const json files = options.contains("files") ? options["files"] : json();
    const auto prepared = prepareBody(body, files);

    json headers = options.contains("headers") && options["headers"].is_object()
                       ? options["headers"]
                       : json::object();

    if (!prepared.multipart && headerValue(headers, "Content-Type").empty()) {
        headers["Content-Type"] = "application/json";
    }
    if (headerValue(headers, "Accept-Language").empty()) {
        headers["Accept-Language"] = lang_;
    }
    if (!auth_store_->token().empty() && headerValue(headers, "Authorization").empty()) {
        headers["Authorization"] = auth_store_->token();
    }

    HttpRequest request;
    request.method = method;
    request.url = url;
    request.timeout = timeout;
    request.multipart = prepared.multipart;
    request.body = prepared.json_body;
    request.fields = prepared.fields;
    request.files = prepared.files;
    std::optional<std::string> request_key;
    if (options.contains("requestKey")) {
        if (options["requestKey"].is_null()) {
            request_key.reset();
        } else if (options["requestKey"].is_string()) {
            request_key = options["requestKey"].get<std::string>();
        }
    } else if (enable_auto_cancellation_) {
        request_key = method + " " + path;
    }
    if (request_key && !request_key->empty()) {
        cancelRequest(*request_key);
        request.request_key = *request_key;
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_[*request_key] = *request_key;
    }
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        request.headers[it.key()] =
            it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
    }

    HttpResponse response;
    try {
        response = transport_->send(request);
    } catch (const ClientResponseError&) {
        throw;
    } catch (const std::exception& ex) {
        throw ClientResponseError(url, 0, json{{"message", ex.what()}}, false, std::current_exception());
    }

    if (response.aborted) {
        throw ClientResponseError(url, 0, json{{"message", "Request aborted"}}, true);
    }
    if (!response.error.empty() && response.status == 0) {
        throw ClientResponseError(url, 0, json{{"message", response.error}});
    }

    if (request_key) {
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_.erase(*request_key);
    }

    json data = parseResponseBody(response.body);
    if (afterSend) {
        data = afterSend(response, data, options);
    }
    if (response.status >= 400) {
        if (enable_auto_clear_auth_store_ && response.status == 401 &&
            !auth_store_->token().empty() &&
            headerValue(headers, "Authorization") == auth_store_->token()) {
            auth_store_->clear();
        }
        throw ClientResponseError(url, response.status, data);
    }
    return data;
}

FileService& PocketBase::files() { return *files_; }
const FileService& PocketBase::files() const { return *files_; }
CollectionService& PocketBase::collections() { return *collections_; }
const CollectionService& PocketBase::collections() const { return *collections_; }
LogService& PocketBase::logs() { return *logs_; }
const LogService& PocketBase::logs() const { return *logs_; }
HealthService& PocketBase::health() { return *health_; }
const HealthService& PocketBase::health() const { return *health_; }
SettingsService& PocketBase::settings() { return *settings_; }
const SettingsService& PocketBase::settings() const { return *settings_; }
BackupService& PocketBase::backups() { return *backups_; }
const BackupService& PocketBase::backups() const { return *backups_; }
CronService& PocketBase::crons() { return *crons_; }
const CronService& PocketBase::crons() const { return *crons_; }
SQLService& PocketBase::sql() { return *sql_; }
const SQLService& PocketBase::sql() const { return *sql_; }
RealtimeService& PocketBase::realtime() { return *realtime_; }
const RealtimeService& PocketBase::realtime() const { return *realtime_; }

std::unique_ptr<BatchService> PocketBase::createBatch() {
    return std::make_unique<BatchService>(*this);
}

RecordService& PocketBase::collection(const std::string& id_or_name) {
    auto it = record_services_.find(id_or_name);
    if (it == record_services_.end()) {
        it = record_services_
                 .emplace(id_or_name, std::make_unique<RecordService>(*this, id_or_name))
                 .first;
    }
    return *it->second;
}

}  // namespace pb
