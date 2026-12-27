#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <pocketbase/auth_store.hpp>
#include <pocketbase/models.hpp>
#include <pocketbase/services/crud_service.hpp>

namespace pocketbase {

class Client;

class RecordService : public CrudService {
public:
    RecordService(Client& client, std::string collection_id_or_name);

    const std::string& collection_id_or_name() const { return collection_id_or_name_; }
    std::string base_collection_path() const;
    std::string base_crud_path() const override;
    bool is_superusers() const;

    using RecordSubscriptionCallback = std::function<void(const RecordSubscription& event)>;
    UnsubscribeFunc subscribe(const std::string& topic,
                              RecordSubscriptionCallback callback,
                              json options = json::object());
    void unsubscribe(const std::string& topic = "");

    ListResult<RecordModel> get_list(int page = 1, int per_page = 30, json options = json::object());
    ListResult<RecordModel> getList(int page = 1, int perPage = 30, json options = json::object()) {
        return get_list(page, perPage, std::move(options));
    }

    std::vector<RecordModel> get_full_list(json options = json::object());
    std::vector<RecordModel> getFullList(json options = json::object()) {
        return get_full_list(std::move(options));
    }

    RecordModel get_first_list_item(const std::string& filter, json options = json::object());
    RecordModel getFirstListItem(const std::string& filter, json options = json::object()) {
        return get_first_list_item(filter, std::move(options));
    }

    RecordModel get_one(const std::string& id, json options = json::object());
    RecordModel getOne(const std::string& id, json options = json::object()) {
        return get_one(id, std::move(options));
    }

    RecordModel create(json body = json::object(), json options = json::object());
    RecordModel update(const std::string& id, json body = json::object(), json options = json::object());
    bool delete_one(const std::string& id, json options = json::object());
    bool remove(const std::string& id, json options = json::object()) {
        return delete_one(id, std::move(options));
    }

    RecordAuthResponse auth_response(const json& response);
    RecordAuthResponse authWithPassword(const std::string& username_or_email,
                                        const std::string& password,
                                        json options = json::object());
    RecordAuthResponse auth_with_password(const std::string& username_or_email,
                                          const std::string& password,
                                          json options = json::object()) {
        return authWithPassword(username_or_email, password, std::move(options));
    }
    RecordAuthResponse authRefresh(json options = json::object());
    RecordAuthResponse auth_refresh(json options = json::object()) { return authRefresh(std::move(options)); }

    bool requestVerification(const std::string& email, json options = json::object());
    bool confirmVerification(const std::string& token, json options = json::object());
    bool requestPasswordReset(const std::string& email, json options = json::object());
    bool confirmPasswordReset(const std::string& token,
                              const std::string& password,
                              const std::string& password_confirm,
                              json options = json::object());
    bool requestEmailChange(const std::string& new_email, json options = json::object());
    bool confirmEmailChange(const std::string& token,
                            const std::string& password,
                            json options = json::object());

    json listAuthMethods(json options = json::object());
    OTPResponse requestOTP(const std::string& email, json options = json::object());
    RecordAuthResponse authWithOTP(const std::string& otp_id,
                                   const std::string& password,
                                   json options = json::object());
    json listExternalAuths(const std::string& record_id, json options = json::object());
    bool unlinkExternalAuth(const std::string& record_id,
                            const std::string& provider,
                            json options = json::object());
    std::unique_ptr<Client> impersonate(const std::string& record_id,
                                        int duration,
                                        json options = json::object());

    RecordAuthResponse authWithOAuth2Code(const std::string& provider,
                                          const std::string& code,
                                          const std::string& code_verifier,
                                          const std::string& redirect_url,
                                          json create_data = json::object(),
                                          json options = json::object());
    using OAuth2UrlCallback = std::function<void(const std::string& url)>;
    RecordAuthResponse authWithOAuth2(const std::string& provider,
                                      OAuth2UrlCallback url_callback,
                                      json config = json::object());

private:
    void sync_auth_record_after_update(const RecordModel& record);
    void sync_auth_record_after_delete(const std::string& id);

    std::string collection_id_or_name_;
};

}  // namespace pocketbase
