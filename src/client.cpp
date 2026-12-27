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

namespace pocketbase {
namespace {

std::string header_value(const json& headers, const std::string& name) {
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

json parse_response_body(const std::string& body) {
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

Client::Client(std::string base_url,
               std::shared_ptr<BaseAuthStore> auth_store,
               std::string lang,
               std::shared_ptr<HttpTransport> transport,
               std::shared_ptr<SseTransport> sse_transport)
    : base_url_(std::move(base_url)),
      lang_(std::move(lang)),
      auth_store_(auth_store ? std::move(auth_store) : std::make_shared<BaseAuthStore>()),
      transport_(transport ? std::move(transport) : default_http_transport()),
      sse_transport_(sse_transport ? std::move(sse_transport) : default_sse_transport()),
      files_(std::make_unique<FileService>(*this)),
      collections_(std::make_unique<CollectionService>(*this)),
      logs_(std::make_unique<LogService>(*this)),
      health_(std::make_unique<HealthService>(*this)),
      settings_(std::make_unique<SettingsService>(*this)),
      backups_(std::make_unique<BackupService>(*this)),
      crons_(std::make_unique<CronService>(*this)),
      sql_(std::make_unique<SQLService>(*this)),
      realtime_(std::make_unique<RealtimeService>(*this)) {}

Client::~Client() = default;

std::string Client::build_url(const std::string& path) const {
    std::string url = base_url_;
    if (!path.empty()) {
        if (!url.empty() && url.back() != '/') {
            url.push_back('/');
        }
        url += path.front() == '/' ? path.substr(1) : path;
    }
    return url;
}

Client& Client::auto_cancellation(bool enable) {
    enable_auto_cancellation_ = enable;
    return *this;
}

Client& Client::cancel_request(const std::string& request_key) {
    {
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_.erase(request_key);
    }
    transport_->cancel(request_key);
    return *this;
}

Client& Client::cancel_all_requests() {
    {
        std::lock_guard<std::mutex> lock(cancel_mutex_);
        pending_requests_.clear();
    }
    transport_->cancel_all();
    return *this;
}

Client& Client::auto_clear_auth_store(bool enable) {
    enable_auto_clear_auth_store_ = enable;
    return *this;
}

json Client::send(const std::string& path, json options) {
    options = normalize_send_options(std::move(options));
    std::string url = build_url(path);

    if (before_send) {
        auto result = before_send(url, options);
        if (result.is_object()) {
            if (result.contains("url") && result["url"].is_string()) {
                url = result["url"].get<std::string>();
            }
            if (result.contains("options") && result["options"].is_object()) {
                options = result["options"];
            }
        }
        options = normalize_send_options(std::move(options));
    }

    const auto query = serialize_query_params(options.value("query", json::object()));
    if (!query.empty()) {
        url += (url.find('?') == std::string::npos ? "?" : "&") + query;
    }

    const auto method = options.value("method", std::string("GET"));
    const json body = options.contains("body") ? options["body"] : json();
    const json files = options.contains("files") ? options["files"] : json();
    const auto prepared = prepare_body(body, files);

    json headers = options.contains("headers") && options["headers"].is_object()
                       ? options["headers"]
                       : json::object();

    if (!prepared.multipart && header_value(headers, "Content-Type").empty()) {
        headers["Content-Type"] = "application/json";
    }
    if (header_value(headers, "Accept-Language").empty()) {
        headers["Accept-Language"] = lang_;
    }
    if (!auth_store_->token().empty() && header_value(headers, "Authorization").empty()) {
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
        cancel_request(*request_key);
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

    json data = parse_response_body(response.body);
    if (after_send) {
        data = after_send(response, data, options);
    }
    if (response.status >= 400) {
        if (enable_auto_clear_auth_store_ && response.status == 401 &&
            !auth_store_->token().empty() &&
            header_value(headers, "Authorization") == auth_store_->token()) {
            auth_store_->clear();
        }
        throw ClientResponseError(url, response.status, data);
    }
    return data;
}

FileService& Client::files() { return *files_; }
const FileService& Client::files() const { return *files_; }
CollectionService& Client::collections() { return *collections_; }
const CollectionService& Client::collections() const { return *collections_; }
LogService& Client::logs() { return *logs_; }
const LogService& Client::logs() const { return *logs_; }
HealthService& Client::health() { return *health_; }
const HealthService& Client::health() const { return *health_; }
SettingsService& Client::settings() { return *settings_; }
const SettingsService& Client::settings() const { return *settings_; }
BackupService& Client::backups() { return *backups_; }
const BackupService& Client::backups() const { return *backups_; }
CronService& Client::crons() { return *crons_; }
const CronService& Client::crons() const { return *crons_; }
SQLService& Client::sql() { return *sql_; }
const SQLService& Client::sql() const { return *sql_; }
RealtimeService& Client::realtime() { return *realtime_; }
const RealtimeService& Client::realtime() const { return *realtime_; }

std::unique_ptr<BatchService> Client::create_batch() {
    return std::make_unique<BatchService>(*this);
}

std::unique_ptr<BatchService> Client::createBatch() {
    return create_batch();
}

RecordService& Client::collection(const std::string& id_or_name) {
    auto it = record_services_.find(id_or_name);
    if (it == record_services_.end()) {
        it = record_services_
                 .emplace(id_or_name, std::make_unique<RecordService>(*this, id_or_name))
                 .first;
    }
    return *it->second;
}

}  // namespace pocketbase
