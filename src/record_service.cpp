#include <pocketbase/services/record_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>
#include <pocketbase/jwt.hpp>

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
    client().auth_store().clear();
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
    options["method"] = "GET";
    return client().send("/api/collections/" + encode_uri_component(collection_id_or_name_) +
                             "/records/" + encode_uri_component(record_id) + "/external-auths",
                         std::move(options));
}

bool RecordService::unlinkExternalAuth(const std::string& record_id,
                                       const std::string& provider,
                                       json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "DELETE";
    client().send("/api/collections/" + encode_uri_component(collection_id_or_name_) + "/records/" +
                      encode_uri_component(record_id) + "/external-auths/" + encode_uri_component(provider),
                  std::move(options));
    return true;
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
    const auto data = client().send(base_crud_path() + "/" + encode_uri_component(record_id) + "/impersonate",
                                    std::move(options));
    auto impersonated = std::make_unique<Client>(client().base_url(), std::make_shared<BaseAuthStore>(),
                                                client().lang());
    impersonated->auth_store().save(data.value("token", std::string{}),
                                    data.contains("record") ? data["record"] : json(nullptr));
    return impersonated;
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
