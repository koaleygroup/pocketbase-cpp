#include <pocketbase/services/record_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>
#include <pocketbase/jwt.hpp>
#include <pocketbase/services/realtime_service.hpp>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <sstream>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include <httplib.h>

namespace pocketbase {
namespace {

ListResult<RecordModel> to_record_list(const ListResult<json>& list) {
    ListResult<RecordModel> out;
    out.page = list.page;
    out.per_page = list.per_page;
    out.total_items = list.total_items;
    out.total_pages = list.total_pages;
    out.items.reserve(list.items.size());
    for (const auto& item : list.items) {
        out.items.emplace_back(item);
    }
    return out;
}

std::string decode_uri_component(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                return -1;
            };
            const int hi = hex(value[i + 1]);
            const int lo = hex(value[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(value[i] == '+' ? ' ' : value[i]);
    }
    return out;
}

std::string replace_query_params(std::string url, const std::unordered_map<std::string, std::string>& replacements) {
    std::string url_path = url;
    std::string query;
    const auto query_index = url.find('?');
    if (query_index != std::string::npos) {
        url_path = url.substr(0, query_index);
        query = url.substr(query_index + 1);
    }

    std::unordered_map<std::string, std::string> parsed;
    std::vector<std::string> order;
    std::size_t start = 0;
    while (start <= query.size()) {
        const auto amp = query.find('&', start);
        const auto part = query.substr(start, amp == std::string::npos ? std::string::npos : amp - start);
        if (!part.empty()) {
            const auto eq = part.find('=');
            const auto key = decode_uri_component(eq == std::string::npos ? part : part.substr(0, eq));
            const auto value = eq == std::string::npos ? std::string{} : decode_uri_component(part.substr(eq + 1));
            if (!parsed.contains(key)) {
                order.push_back(key);
            }
            parsed[key] = value;
        }
        if (amp == std::string::npos) {
            break;
        }
        start = amp + 1;
    }

    for (const auto& [key, value] : replacements) {
        if (!parsed.contains(key)) {
            order.push_back(key);
        }
        parsed[key] = value;
    }

    std::string rebuilt;
    for (const auto& key : order) {
        if (!rebuilt.empty()) {
            rebuilt.push_back('&');
        }
        rebuilt += encode_uri_component(key);
        rebuilt.push_back('=');
        rebuilt += encode_uri_component(parsed[key]);
    }
    return rebuilt.empty() ? url_path : url_path + "?" + rebuilt;
}

struct ParsedOrigin {
    std::string origin;
    std::string path;
};

ParsedOrigin split_origin(const std::string& url) {
    ParsedOrigin parsed;
    parsed.origin = url;
    parsed.path = "/";
    const auto scheme_pos = url.find("://");
    if (scheme_pos == std::string::npos) {
        return parsed;
    }
    const auto slash = url.find('/', scheme_pos + 3);
    if (slash != std::string::npos) {
        parsed.origin = url.substr(0, slash);
        parsed.path = url.substr(slash);
    }
    return parsed;
}

}  // namespace

RecordService::RecordService(Client& client, std::string collection_id_or_name)
    : CrudService(client), collection_id_or_name_(std::move(collection_id_or_name)) {}

std::string RecordService::base_collection_path() const {
    return "/api/collections/" + encode_uri_component(collection_id_or_name_);
}

std::string RecordService::base_crud_path() const {
    return base_collection_path() + "/records";
}

bool RecordService::is_superusers() const {
    return collection_id_or_name_ == "_superusers" || collection_id_or_name_ == "_admins";
}

UnsubscribeFunc RecordService::subscribe(const std::string& topic,
                                         RecordSubscriptionCallback callback,
                                         json options) {
    if (topic.empty()) {
        throw ClientResponseError(std::string("Missing topic."));
    }
    if (!callback) {
        throw ClientResponseError(std::string("Missing subscription callback."));
    }
    return client().realtime().subscribe(
        collection_id_or_name_ + "/" + topic,
        [callback = std::move(callback)](const json& data) {
            RecordSubscription event;
            event.action = data.value("action", std::string{});
            if (data.contains("record") && data["record"].is_object()) {
                event.record = RecordModel(data["record"]);
            }
            callback(event);
        },
        std::move(options));
}

void RecordService::unsubscribe(const std::string& topic) {
    if (!topic.empty()) {
        client().realtime().unsubscribe(collection_id_or_name_ + "/" + topic);
        return;
    }
    client().realtime().unsubscribe_by_prefix(collection_id_or_name_);
}

ListResult<RecordModel> RecordService::get_list(int page, int per_page, json options) {
    return to_record_list(CrudService::get_list(page, per_page, std::move(options)));
}

std::vector<RecordModel> RecordService::get_full_list(json options) {
    std::vector<RecordModel> out;
    for (const auto& item : CrudService::get_full_list(std::move(options))) {
        out.emplace_back(item);
    }
    return out;
}

RecordModel RecordService::get_first_list_item(const std::string& filter, json options) {
    return RecordModel(CrudService::get_first_list_item(filter, std::move(options)));
}

RecordModel RecordService::get_one(const std::string& id, json options) {
    return RecordModel(CrudService::get_one(id, std::move(options)));
}

RecordModel RecordService::create(json body, json options) {
    return RecordModel(CrudService::create(std::move(body), std::move(options)));
}

RecordModel RecordService::update(const std::string& id, json body, json options) {
    RecordModel record(CrudService::update(id, std::move(body), std::move(options)));
    sync_auth_record_after_update(record);
    return record;
}

bool RecordService::delete_one(const std::string& id, json options) {
    const bool ok = CrudService::delete_one(id, std::move(options));
    if (ok) {
        sync_auth_record_after_delete(id);
    }
    return ok;
}

void RecordService::sync_auth_record_after_update(const RecordModel& record) {
    auto& store = client().auth_store();
    const auto current = store.record();
    if (!current.is_object()) {
        return;
    }
    if (current.value("id", std::string{}) != record.id()) {
        return;
    }
    const auto current_collection_id = current.value("collectionId", std::string{});
    const auto current_collection_name = current.value("collectionName", std::string{});
    if ((!current_collection_id.empty() && current_collection_id != record.collection_id()) ||
        (current_collection_id.empty() && !current_collection_name.empty() &&
         current_collection_name != record.collection_name() &&
         current_collection_name != collection_id_or_name_)) {
        return;
    }

    json merged = current;
    for (auto it = record.data().begin(); it != record.data().end(); ++it) {
        merged[it.key()] = it.value();
    }
    if (record.data().contains("expand") && current.contains("expand") && current["expand"].is_object()) {
        merged["expand"] = current["expand"];
        if (record.data()["expand"].is_object()) {
            for (auto it = record.data()["expand"].begin(); it != record.data()["expand"].end(); ++it) {
                merged["expand"][it.key()] = it.value();
            }
        }
    }
    store.save(store.token(), merged);
}

RecordAuthResponse RecordService::auth_response(const json& response) {
    RecordAuthResponse result;
    result.token = response.value("token", std::string{});
    if (response.contains("record") && response["record"].is_object()) {
        result.record = RecordModel(response["record"]);
    }
    result.meta = response;
    if (!result.token.empty()) {
        client().auth_store().save(result.token, result.record.data());
    }
    return result;
}

RecordAuthResponse RecordService::authWithPassword(const std::string& username_or_email,
                                                   const std::string& password,
                                                   json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["identity"] = username_or_email;
    body["password"] = password;
    options["body"] = body;
    return auth_response(client().send(base_collection_path() + "/auth-with-password", std::move(options)));
}

RecordAuthResponse RecordService::authRefresh(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    auto result = auth_response(client().send(base_collection_path() + "/auth-refresh", std::move(options)));
    return result;
}

bool RecordService::requestVerification(const std::string& email, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["email"] = email;
    options["body"] = body;
    client().send(base_collection_path() + "/request-verification", std::move(options));
    return true;
}

bool RecordService::confirmVerification(const std::string& token, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["token"] = token;
    options["body"] = body;
    client().send(base_collection_path() + "/confirm-verification", std::move(options));

    auto& store = client().auth_store();
    auto current = store.record();
    if (current.is_object() && !current.value("verified", false)) {
        const auto payload = get_token_payload(token);
        if (payload.value("id", std::string{}) == current.value("id", std::string{}) &&
            payload.value("collectionId", std::string{}) == current.value("collectionId", std::string{})) {
            current["verified"] = true;
            store.save(store.token(), current);
        }
    }
    return true;
}

bool RecordService::requestPasswordReset(const std::string& email, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["email"] = email;
    options["body"] = body;
    client().send(base_collection_path() + "/request-password-reset", std::move(options));
    return true;
}

bool RecordService::confirmPasswordReset(const std::string& token,
                                         const std::string& password,
                                         const std::string& password_confirm,
                                         json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["token"] = token;
    body["password"] = password;
    body["passwordConfirm"] = password_confirm;
    options["body"] = body;
    client().send(base_collection_path() + "/confirm-password-reset", std::move(options));
    return true;
}

bool RecordService::requestEmailChange(const std::string& new_email, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["newEmail"] = new_email;
    options["body"] = body;
    client().send(base_collection_path() + "/request-email-change", std::move(options));
    return true;
}

bool RecordService::confirmEmailChange(const std::string& token,
                                       const std::string& password,
                                       json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["token"] = token;
    body["password"] = password;
    options["body"] = body;
    client().send(base_collection_path() + "/confirm-email-change", std::move(options));

    auto& store = client().auth_store();
    auto current = store.record();
    if (current.is_object()) {
        const auto payload = get_token_payload(token);
        if (payload.value("id", std::string{}) == current.value("id", std::string{}) &&
            payload.value("collectionId", std::string{}) == current.value("collectionId", std::string{})) {
            store.clear();
        }
    }
    return true;
}

json RecordService::listAuthMethods(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    if (!options.contains("fields")) {
        options["fields"] = "mfa,otp,password,oauth2";
    }
    return client().send(base_collection_path() + "/auth-methods", std::move(options));
}

OTPResponse RecordService::requestOTP(const std::string& email, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["email"] = email;
    options["body"] = body;
    const auto data = client().send(base_collection_path() + "/request-otp", std::move(options));
    return OTPResponse{data.value("otpId", std::string{})};
}

RecordAuthResponse RecordService::authWithOTP(const std::string& otp_id,
                                              const std::string& password,
                                              json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["otpId"] = otp_id;
    body["password"] = password;
    options["body"] = body;
    return auth_response(client().send(base_collection_path() + "/auth-with-otp", std::move(options)));
}

json RecordService::listExternalAuths(const std::string& record_id, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["filter"] = client().filter("recordRef = {:id}", json{{"id", record_id}});
    json items = json::array();
    for (const auto& item : client().collection("_externalAuths").get_full_list(std::move(options))) {
        items.push_back(item.data());
    }
    return items;
}

bool RecordService::unlinkExternalAuth(const std::string& record_id,
                                       const std::string& provider,
                                       json options) {
    const auto filter = client().filter("recordRef = {:recordId} && provider = {:provider}",
                                        json{{"recordId", record_id}, {"provider", provider}});
    const auto item = client().collection("_externalAuths").get_first_list_item(filter);
    return client().collection("_externalAuths").delete_one(item.id(), std::move(options));
}

std::unique_ptr<Client> RecordService::impersonate(const std::string& record_id,
                                                   int duration,
                                                   json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["duration"] = duration;
    options["body"] = body;
    const auto data = client().send(base_collection_path() + "/impersonate/" + encode_uri_component(record_id),
                                    std::move(options));
    auto impersonated = std::make_unique<Client>(client().base_url(), std::make_shared<BaseAuthStore>(),
                                                client().lang(), client().shared_transport(),
                                                client().shared_sse_transport());
    impersonated->auth_store().save(data.value("token", std::string{}),
                                    data.contains("record") ? data["record"] : json(nullptr));
    return impersonated;
}

RecordAuthResponse RecordService::authWithOAuth2Code(const std::string& provider,
                                                     const std::string& code,
                                                     const std::string& code_verifier,
                                                     const std::string& redirect_url,
                                                     json create_data,
                                                     json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    json body = options.contains("body") && options["body"].is_object() ? options["body"] : json::object();
    body["provider"] = provider;
    body["code"] = code;
    body["codeVerifier"] = code_verifier;
    body["redirectURL"] = redirect_url;
    if (!create_data.is_null()) {
        body["createData"] = create_data;
    }
    options["body"] = body;
    return auth_response(client().send(base_collection_path() + "/auth-with-oauth2", std::move(options)));
}

RecordAuthResponse RecordService::authWithOAuth2(const std::string& provider_name,
                                                 OAuth2UrlCallback url_callback,
                                                 json config) {
    if (!url_callback) {
        throw ClientResponseError(std::string(
            "Not in a browser context - please pass a custom urlCallback function."));
    }
    if (!config.is_object()) {
        config = json::object();
    }

    const auto methods = listAuthMethods();
    json provider;
    if (methods.contains("oauth2") && methods["oauth2"].contains("providers")) {
        for (const auto& item : methods["oauth2"]["providers"]) {
            if (item.value("name", std::string{}) == provider_name) {
                provider = item;
                break;
            }
        }
    }
    if (!provider.is_object()) {
        throw ClientResponseError(std::string("Missing or invalid provider \"") + provider_name + "\".");
    }

    const auto parsed = split_origin(client().build_url("/api/realtime"));

    std::mutex mutex;
    std::condition_variable cv;
    std::string client_id;
    json oauth_event;
    bool connected = false;
    bool done = false;
    std::string error;

    httplib::Client sse(parsed.origin);
    sse.set_follow_location(true);
    sse.set_connection_timeout(std::chrono::seconds(15));
    sse.set_read_timeout(std::chrono::seconds(300));
#ifdef CPPHTTPLIB_OPENSSL_SUPPORT
    sse.enable_server_certificate_verification(true);
#endif

    std::thread worker([&]() {
        std::string buffer;
        auto res = sse.Get(parsed.path, [&](const char* data, size_t len) {
            buffer.append(data, len);
            std::size_t pos;
            while ((pos = buffer.find("\n\n")) != std::string::npos) {
                const auto raw = buffer.substr(0, pos);
                buffer.erase(0, pos + 2);
                std::string event = "message";
                std::string payload;
                std::string event_id;
                std::istringstream lines(raw);
                std::string line;
                while (std::getline(lines, line)) {
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    if (line.rfind("id:", 0) == 0) {
                        event_id = line.substr(3);
                        if (!event_id.empty() && event_id.front() == ' ') {
                            event_id.erase(event_id.begin());
                        }
                    } else if (line.rfind("event:", 0) == 0) {
                        event = line.substr(6);
                        if (!event.empty() && event.front() == ' ') {
                            event.erase(event.begin());
                        }
                    } else if (line.rfind("data:", 0) == 0) {
                        auto value = line.substr(5);
                        if (!value.empty() && value.front() == ' ') {
                            value.erase(value.begin());
                        }
                        if (!payload.empty()) {
                            payload.push_back('\n');
                        }
                        payload += value;
                    }
                }
                try {
                    auto event_data = payload.empty() ? json::object() : json::parse(payload);
                    std::lock_guard<std::mutex> lock(mutex);
                    if (event == "PB_CONNECT") {
                        client_id = !event_id.empty() ? event_id : event_data.value("clientId", std::string{});
                        connected = !client_id.empty();
                        cv.notify_all();
                    } else if (event == "@oauth2") {
                        oauth_event = event_data;
                        done = true;
                        cv.notify_all();
                        return false;
                    }
                } catch (...) {
                }
            }
            return true;
        });
        std::lock_guard<std::mutex> lock(mutex);
        if (!done) {
            if (!res) {
                error = "realtime connection interrupted";
            } else if (!connected) {
                error = "Failed to establish realtime connection.";
            } else {
                error = "realtime connection interrupted";
            }
            done = true;
            cv.notify_all();
        }
        (void)res;
    });

    auto cleanup = [&]() {
        sse.stop();
        if (worker.joinable()) {
            worker.join();
        }
    };

    try {
        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(15), [&] { return connected || done; });
            if (!connected) {
                throw ClientResponseError(error.empty() ? std::string("EventSource connect took too long.") : error);
            }
        }

        json subscribe_opts = {
            {"method", "POST"},
            {"body", {{"clientId", client_id}, {"subscriptions", json::array({"@oauth2"})}}},
        };
        client().send("/api/realtime", subscribe_opts);

        const auto redirect = client().build_url("/api/oauth2-redirect");
        std::unordered_map<std::string, std::string> replacements{{"state", client_id}};
        if (config.contains("scopes") && config["scopes"].is_array() && !config["scopes"].empty()) {
            std::string scopes;
            for (const auto& scope : config["scopes"]) {
                if (!scope.is_string()) {
                    continue;
                }
                if (!scopes.empty()) {
                    scopes.push_back(' ');
                }
                scopes += scope.get<std::string>();
            }
            if (!scopes.empty()) {
                replacements["scope"] = scopes;
            }
        }
        const auto auth_url = replace_query_params(
            provider.value("authURL", provider.value("authUrl", std::string{})) + redirect, replacements);
        url_callback(auth_url);

        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait(lock, [&] { return done; });
        }
        cleanup();

        if (!error.empty()) {
            throw ClientResponseError(error);
        }
        if (oauth_event.value("state", std::string{}) != client_id) {
            throw ClientResponseError(std::string("State parameters don't match."));
        }
        if ((oauth_event.contains("error") && !oauth_event["error"].is_null() &&
             !(oauth_event["error"].is_string() && oauth_event["error"].get<std::string>().empty())) ||
            oauth_event.value("code", std::string{}).empty()) {
            throw ClientResponseError(std::string("OAuth2 redirect error or missing code: ") +
                                      oauth_event.value("error", std::string{}));
        }

        json options = config;
        options.erase("provider");
        options.erase("scopes");
        options.erase("createData");
        options.erase("urlCallback");
        return authWithOAuth2Code(provider.value("name", provider_name),
                                  oauth_event.value("code", std::string{}),
                                  provider.value("codeVerifier", std::string{}),
                                  redirect,
                                  config.contains("createData") ? config["createData"] : json::object(),
                                  options);
    } catch (...) {
        cleanup();
        throw;
    }
}

void RecordService::sync_auth_record_after_delete(const std::string& id) {
    auto& store = client().auth_store();
    const auto current = store.record();
    if (!current.is_object() || current.value("id", std::string{}) != id) {
        return;
    }
    const auto current_collection_id = current.value("collectionId", std::string{});
    const auto current_collection_name = current.value("collectionName", std::string{});
    if (!current_collection_id.empty() || !current_collection_name.empty()) {
        if (current_collection_name != collection_id_or_name_ &&
            current_collection_id != collection_id_or_name_ &&
            current_collection_name != "_superusers") {
            if (current_collection_name != collection_id_or_name_) {
                return;
            }
        }
    }
    if (current_collection_name == collection_id_or_name_ ||
        current_collection_id == collection_id_or_name_ ||
        (current_collection_name.empty() && current_collection_id.empty())) {
        store.clear();
    }
}

}  // namespace pocketbase
