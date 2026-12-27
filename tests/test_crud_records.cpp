#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include <pocketbase/pocketbase.hpp>

#include "mock_http.hpp"

using pocketbase::Client;
using pocketbase::ClientResponseError;
using pocketbase::json;
using pocketbase::test::make_mock;

namespace {

bool header_eq(const pocketbase::HttpRequest& request, const std::string& key, const std::string& value) {
    const auto it = request.headers.find(key);
    return it != request.headers.end() && it->second == value;
}

}  // namespace

TEST_CASE("CRUD suite against record and collection services", "[crud]") {
    auto mock = make_mock();
    Client client("test_base_url/", nullptr, "en-US", mock);
    auto& records = client.collection("sub=");
    REQUIRE(records.base_crud_path() == "/api/collections/sub%3D/records");
    REQUIRE(client.collections().base_crud_path() == "/api/collections");

    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=1&perPage=1", 200,
        R"({"page":1,"perPage":1,"totalItems":-1,"totalPages":-1,"items":[{"id":"item1"}]})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("skipTotal=") != std::string::npos && req.url.find("q1=emptyRequest") != std::string::npos &&
                   header_eq(req, "x-test", "789");
        }});
    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=2&perPage=1", 200,
        R"({"page":2,"perPage":1,"totalItems":-1,"totalPages":-1,"items":[{"id":"item2"}]})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=emptyRequest") != std::string::npos; }});
    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=3&perPage=1", 200,
        R"({"page":3,"perPage":1,"totalItems":-1,"totalPages":-1,"items":[]})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=emptyRequest") != std::string::npos; }});

    const auto full = records.get_full_list(json{{"batch", 1}, {"q1", "emptyRequest"}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(full.size() == 2);
    REQUIRE(full[0].id() == "item1");
    REQUIRE(full[1].id() == "item2");

    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=1&perPage=2", 200,
        R"({"page":1,"perPage":2,"totalItems":-1,"totalPages":-1,"items":[{"id":"item1"},{"id":"item2"}]})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=noEmptyRequest") != std::string::npos; }});
    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=2&perPage=2", 200,
        R"({"page":2,"perPage":2,"totalItems":-1,"totalPages":-1,"items":[{"id":"item3"}]})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=noEmptyRequest") != std::string::npos; }});
    const auto full2 = records.get_full_list(json{{"batch", 2}, {"q1", "noEmptyRequest"}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(full2.size() == 3);
    REQUIRE(full2[2].id() == "item3");

    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records?page=2&perPage=1", 200,
        R"({"page":2,"perPage":1,"totalItems":3,"totalPages":3,"items":[{"id":"item3"}]})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("q1=abc") != std::string::npos && header_eq(req, "x-test", "789");
        }});
    const auto page = records.get_list(2, 1, json{{"q1", "abc"}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(page.page == 2);
    REQUIRE(page.per_page == 1);
    REQUIRE(page.total_items == 3);
    REQUIRE(page.items.size() == 1);
    REQUIRE(page.items[0].id() == "item3");

    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records", 200,
        R"({"page":1,"perPage":1,"totalItems":-1,"totalPages":-1,"items":[{"id":"item1"}]})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("filter=test%3D123") != std::string::npos && req.url.find("q1=abc") != std::string::npos;
        }});
    REQUIRE(records.get_first_list_item("test=123", json{{"q1", "abc"}, {"headers", {{"x-test", "789"}}}}).id() == "item1");

    mock->on(pocketbase::test::MockReply{
        "GET", "/api/collections/sub%3D/records/abc%3D", 200, R"({"id":"item-one"})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=abc") != std::string::npos; }});
    REQUIRE(records.get_one("abc=", json{{"q1", "abc"}, {"headers", {{"x-test", "789"}}}}).id() == "item-one");

    try {
        records.get_one("");
        FAIL("expected missing id error");
    } catch (const ClientResponseError& err) {
        REQUIRE(err.status() == 404);
        REQUIRE(std::string(err.what()) == "Missing required record id.");
    }

    mock->on(pocketbase::test::MockReply{
        "POST", "/api/collections/sub%3D/records", 200, R"({"id":"item-create"})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("q1=456") != std::string::npos && req.body.find("\"b1\":123") != std::string::npos;
        }});
    REQUIRE(records.create(json{{"b1", 123}}, json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}).id() == "item-create");

    mock->on(pocketbase::test::MockReply{
        "PATCH", "/api/collections/sub%3D/records/abc%3D", 200, R"({"id":"item-update"})",
        [](const pocketbase::HttpRequest& req) { return req.url.find("q1=456") != std::string::npos; }});
    REQUIRE(records.update("abc=", json{{"b1", 123}}, json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}).id() ==
            "item-update");

    mock->on("DELETE", "/api/collections/sub%3D/records/abc%3D", 204, "");
    REQUIRE(records.delete_one("abc=", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}));
}

TEST_CASE("RecordService auth store sync and auth flows", "[records]") {
    auto mock = make_mock();
    Client client("test_base_url/", nullptr, "en-US", mock);
    auto& service = client.collection("sub=");

    mock->on("PATCH", "/api/collections/sub%3D/records/test123", 200,
             R"({"id":"test123","email":"new@example.com","name":"name_new","expand":{"b":3}})");
    client.auth_store().save("test_token", json{{"id", "test123"},
                                                {"collectionName", "sub="},
                                                {"name", "abc"},
                                                {"expand", {{"a", 1}, {"b", 2}}}});
    service.update("test123", json::object());
    REQUIRE(client.auth_store().record()["name"] == "name_new");
    REQUIRE(client.auth_store().record()["email"] == "new@example.com");
    REQUIRE(client.auth_store().record()["expand"]["a"] == 1);
    REQUIRE(client.auth_store().record()["expand"]["b"] == 3);

    mock->on("PATCH", "/api/collections/sub%3D/records/test123", 200,
             R"({"id":"test123","email":"new@example.com"})");
    client.auth_store().save("test_token", json{{"id", "test123"}, {"email", "old@example.com"}, {"collectionName", "diff"}});
    service.update("test123", json::object());
    REQUIRE(client.auth_store().record()["email"] == "old@example.com");

    mock->on("DELETE", "/api/collections/sub%3D/records/test123", 204, "");
    client.auth_store().save("test_token", json{{"id", "test123"}, {"collectionName", "sub="}});
    service.delete_one("test123");
    REQUIRE(client.auth_store().record().is_null());

    mock->on("DELETE", "/api/collections/sub%3D/records/test123", 204, "");
    client.auth_store().save("test_token", json{{"id", "test123"}, {"collectionName", "diff"}});
    service.delete_one("test123");
    REQUIRE(client.auth_store().record().is_object());

    const std::string verify_token =
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpZCI6IjEyMyIsInR5cGUiOiJhdXRoUmVjb3JkIiwiY29sbGVjdGlvbklkIjoiNDU2In0.c9ZkXkC8rSqkKlpyx3kXt9ID3qYsIoy1Vz3a2m3ly0c";
    mock->on("POST", "/confirm-verification", 204, "");
    client.auth_store().save("auth_token", json{{"id", "123"}, {"collectionId", "456"}, {"verified", false}});
    REQUIRE(service.confirmVerification(verify_token));
    REQUIRE(client.auth_store().record()["verified"] == true);

    mock->on("POST", "/confirm-verification", 204, "");
    client.auth_store().save("auth_token", json{{"id", "123"}, {"collectionId", "789"}, {"verified", false}});
    REQUIRE(service.confirmVerification(verify_token));
    REQUIRE(client.auth_store().record()["verified"] == false);

    mock->on("POST", "/confirm-email-change", 204, "");
    client.auth_store().save("auth_token", json{{"id", "123"}, {"collectionId", "456"}});
    REQUIRE(service.confirmEmailChange(verify_token, "1234"));
    REQUIRE(client.auth_store().token().empty());

    mock->on("POST", "/confirm-email-change", 204, "");
    client.auth_store().save("auth_token", json{{"id", "123"}, {"collectionId", "789"}});
    REQUIRE(service.confirmEmailChange(verify_token, "1234"));
    REQUIRE_FALSE(client.auth_store().token().empty());

    mock->on(pocketbase::test::MockReply{
        "GET", "/auth-methods", 200, R"({"password":{"enabled":true}})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("fields=mfa%2Cotp%2Cpassword%2Coauth2") != std::string::npos &&
                   req.url.find("q1=123") != std::string::npos && header_eq(req, "x-test", "456");
        }});
    REQUIRE(service.listAuthMethods(json{{"q1", 123}, {"headers", {{"x-test", "456"}}}})["password"]["enabled"] == true);

    mock->on(pocketbase::test::MockReply{
        "POST", "/auth-with-password", 200, R"({"token":"token_auth","record":{"id":"id_auth"}})",
        [](const pocketbase::HttpRequest& req) {
            return req.body.find("test@example.com") != std::string::npos && req.url.find("q1=456") != std::string::npos &&
                   header_eq(req, "x-test", "789");
        }});
    const auto auth = service.authWithPassword("test@example.com", "123456",
                                               json{{"q1", 456}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(auth.token == "token_auth");
    REQUIRE(auth.record.id() == "id_auth");
    REQUIRE(client.auth_store().token() == "token_auth");

    mock->on(pocketbase::test::MockReply{
        "POST", "/auth-with-oauth2", 200, R"({"token":"token_auth","record":{"id":"id_auth"}})",
        [](const pocketbase::HttpRequest& req) {
            return req.body.find("\"provider\":\"test\"") != std::string::npos &&
                   req.body.find("\"codeVerifier\":\"v123\"") != std::string::npos &&
                   header_eq(req, "x-test", "789");
        }});
    const auto oauth = service.authWithOAuth2Code("test", "c123", "v123", "http://example.com", json{{"test", 1}},
                                                 json{{"q1", 456}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(oauth.token == "token_auth");

    mock->on(pocketbase::test::MockReply{
        "POST", "/auth-refresh", 200, R"({"token":"token_refresh","record":{"id":"id_refresh"}})",
        [](const pocketbase::HttpRequest& req) {
            return req.url.find("q1=456") != std::string::npos && header_eq(req, "x-test", "789");
        }});
    REQUIRE(service.authRefresh(json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}).token == "token_refresh");

    mock->on("POST", "/request-password-reset", 204, "");
    REQUIRE(service.requestPasswordReset("test@example.com", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}));
    mock->on("POST", "/confirm-password-reset", 204, "");
    REQUIRE(service.confirmPasswordReset("test", "123", "456", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}));
    mock->on("POST", "/request-verification", 204, "");
    REQUIRE(service.requestVerification("test@example.com", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}));
    mock->on("POST", "/request-email-change", 204, "");
    REQUIRE(service.requestEmailChange("test@example.com", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}));

    mock->on("POST", "/request-otp", 200, R"({"otpId":"otp123"})");
    REQUIRE(service.requestOTP("test@example.com", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}).otp_id == "otp123");

    mock->on(pocketbase::test::MockReply{
        "POST", "/auth-with-otp", 200, R"({"token":"token_auth","record":{"id":"id_auth"}})",
        [](const pocketbase::HttpRequest& req) { return req.body.find("test_otp") != std::string::npos; }});
    REQUIRE(service.authWithOTP("test_otp", "123456", json{{"q1", 456}, {"headers", {{"x-test", "789"}}}}).token ==
            "token_auth");

    mock->on(pocketbase::test::MockReply{
        "POST", "/impersonate/%40test", 200,
        R"({"token":"impersonate_token","record":{"id":"impersonate_record_id"}})",
        [](const pocketbase::HttpRequest& req) {
            return header_eq(req, "x-test", "789") && header_eq(req, "Authorization", "auth_token");
        }});
    client.auth_store().save("auth_token", json(nullptr));
    auto impersonated = service.impersonate("@test", 3600, json{{"q1", 456}, {"headers", {{"x-test", "789"}}}});
    REQUIRE(impersonated->auth_store().token() == "impersonate_token");
    REQUIRE(impersonated->auth_store().record()["id"] == "impersonate_record_id");
}
