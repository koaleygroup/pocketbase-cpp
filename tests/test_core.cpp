#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

#include <pocketbase/pocketbase.hpp>

#include "mock_http.hpp"

using pocketbase::BaseAuthStore;
using pocketbase::Client;
using pocketbase::ClientResponseError;
using pocketbase::FileAuthStore;
using pocketbase::filter;
using pocketbase::get_token_payload;
using pocketbase::is_token_expired;
using pocketbase::is_token_valid;
using pocketbase::json;
using pocketbase::test::make_mock;

namespace {

const char* kPayloadToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjN9.da77dJt5jjPU43vaaCr6WeHEXrxzB37b0edfjwyD-2M";
const char* kExpiredToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjMsImV4cCI6MTYyNDc4ODAwMH0.WOzXh8TQh6fBXJJlOvHktBuv7D8eSyrYx4_IBj2Deyo";
const char* kFutureToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjMsImV4cCI6MTkwODc4NDgwMH0.vVbRVx-Bs7pusxfU8TTTOEtNcUEYSzmJUboC68PB5iE";

}  // namespace

TEST_CASE("Client constructor and collection cache", "[client]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "test_language", mock);

    REQUIRE(client.base_url() == "test_base_url");
    REQUIRE(client.lang() == "test_language");
    REQUIRE_FALSE(client.auth_store().is_valid());

    auto& first = client.collection("test1");
    auto& second = client.collection("test2");
    auto& again = client.collection("test1");
    REQUIRE(&first == &again);
    REQUIRE(&first != &second);
    REQUIRE(first.base_crud_path() == "/api/collections/test1/records");
    REQUIRE(second.base_crud_path() == "/api/collections/test2/records");
    REQUIRE(&client.admins() == &client.collection("_superusers"));
}

TEST_CASE("Client buildURL concatenates paths", "[client]") {
    Client trailing("test_base_url/");
    REQUIRE(trailing.build_url("test123") == "test_base_url/test123");
    REQUIRE(trailing.build_url("/test123") == "test_base_url/test123");

    Client plain("test_base_url");
    REQUIRE(plain.build_url("test123") == "test_base_url/test123");
    REQUIRE(plain.build_url("/test123") == "test_base_url/test123");
}

TEST_CASE("Client send serializes query, auth, and language headers", "[client]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "test_language_A", mock);
    mock->on("GET", "test_base_url/123?queryA=456", 200, R"({"ok":true})");

    const auto data = client.send("/123", json{{"queryA", 456}, {"queryB", nullptr}});
    REQUIRE(data["ok"] == true);
    REQUIRE(mock->last().headers.at("Accept-Language") == "test_language_A");
    REQUIRE(mock->last().headers.find("Authorization") == mock->last().headers.end());

    mock->on("GET", "test_base_url/admin", 200, "{}");
    client.auth_store().save("token123", json{{"id", "admin"}});
    client.send("/admin");
    REQUIRE(mock->last().headers.at("Authorization") == "token123");
}

TEST_CASE("Client send hooks and error handling", "[client]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);

    client.before_send = [](std::string& url, json& options) {
        options["headers"] = json{{"X-Custom-Header", "456"}};
        url = "test_base_url/new";
        return json{{"url", url}, {"options", options}};
    };
    mock->on("GET", "test_base_url/new", 200, R"({"value":123})");
    const auto hooked = client.send("/old");
    REQUIRE(hooked["value"] == 123);
    REQUIRE(mock->last().headers.at("X-Custom-Header") == "456");

    client.before_send = nullptr;
    client.after_send = [](const pocketbase::HttpResponse&, json, const json&) { return json{{"replaced", true}}; };
    mock->on("GET", "test_base_url/after", 200, R"({"value":1})");
    REQUIRE(client.send("/after")["replaced"] == true);

    mock->on("GET", "test_base_url/missing", 404, R"({"message":"not found"})");
    REQUIRE_THROWS_AS(client.send("/missing"), ClientResponseError);
}

TEST_CASE("Client 401 clears the auth store unless disabled", "[client]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);
    client.auth_store().save("token123", json{{"id", "u1"}});

    mock->on("GET", "test_base_url/secret", 401, R"({"message":"unauthorized"})");
    REQUIRE_THROWS_AS(client.send("/secret"), ClientResponseError);
    REQUIRE(client.auth_store().token().empty());

    client.auth_store().save("token123", json{{"id", "u1"}});
    client.auto_clear_auth_store(false);
    mock->on("GET", "test_base_url/secret", 401, R"({"message":"unauthorized"})");
    REQUIRE_THROWS_AS(client.send("/secret"), ClientResponseError);
    REQUIRE(client.auth_store().token() == "token123");
}

TEST_CASE("ClientResponseError stores response metadata", "[error]") {
    ClientResponseError err("http://example.com", 400, json{{"message", "test message"}}, true);
    REQUIRE(err.url() == "http://example.com");
    REQUIRE(err.status() == 400);
    REQUIRE(err.response()["message"] == "test message");
    REQUIRE(err.is_abort());
    REQUIRE(std::string(err.what()) == "test message");

    ClientResponseError from_json(json{
        {"url", "http://example.com"},
        {"status", 400},
        {"response", {{"message", "test message"}}},
        {"isAbort", true},
    });
    REQUIRE(from_json.url() == "http://example.com");
    REQUIRE(from_json.status() == 400);
    REQUIRE(std::string(from_json.what()) == "test message");
}

TEST_CASE("JWT helpers decode payloads and expiry", "[jwt]") {
    REQUIRE(get_token_payload(kPayloadToken) == json{{"test", 123}});
    REQUIRE(get_token_payload("") == json::object());
    REQUIRE(get_token_payload("abc") == json::object());
    REQUIRE(get_token_payload("a.b.c") == json::object());

    REQUIRE(is_token_expired(""));
    REQUIRE(is_token_expired(
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.e30.Et9HFtf9R3GEMA0IICOfFMVXY7kkTX1wr4qCyhIf58U"));
    REQUIRE_FALSE(is_token_expired(kPayloadToken));
    REQUIRE(is_token_expired(kExpiredToken));
    REQUIRE_FALSE(is_token_expired(kFutureToken));
    REQUIRE(is_token_valid(kFutureToken));
    REQUIRE_FALSE(is_token_valid(kExpiredToken));
}

TEST_CASE("filter binds placeholders", "[filter]") {
    const std::string raw = "a > {:test1} && b = {:test2} || c = {:test2}";
    REQUIRE(filter(raw) == raw);
    REQUIRE(filter(raw, json::object()) == raw);
    REQUIRE(filter(raw, json{{"test2", "test$$"}}) == R"(a > {:test1} && b = "test$$" || c = "test$$")");
    REQUIRE(filter("a > {:test1} && b = {:test2} || c = {:test3}",
                   json{{"test1", "{:test2}"}, {"test2", "{:test1}"}, {"test3", "{:test3}"}}) ==
            R"(a > "{:test2}" && b = "{:test1}" || c = "{:test3}")");
    REQUIRE(filter("ok = {:ok}", json{{"ok", true}}) == "ok = true");
    REQUIRE(filter("n = {:n}", json{{"n", nullptr}}) == "n = null");
}

TEST_CASE("BaseAuthStore save, clear, validity, and listeners", "[store]") {
    BaseAuthStore store;
    int changes = 0;
    auto unsub = store.on_change([&](const std::string&, const json&) { ++changes; });

    store.save(kFutureToken, json{{"id", "u1"}, {"collectionName", "users"}});
    REQUIRE(store.token() == kFutureToken);
    REQUIRE(store.record()["id"] == "u1");
    REQUIRE(store.is_valid());
    REQUIRE_FALSE(store.is_superuser());
    REQUIRE(changes == 1);

    store.clear();
    REQUIRE(store.token().empty());
    REQUIRE_FALSE(store.is_valid());
    REQUIRE(changes == 2);
    unsub();
    store.save("abc", json::object());
    REQUIRE(changes == 2);
}

TEST_CASE("FileAuthStore persists and reloads", "[store]") {
    const auto path = (std::filesystem::temp_directory_path() / "pb_auth_store_test.json").string();
    std::filesystem::remove(path);

    {
        FileAuthStore store(path);
        store.save(kFutureToken, json{{"id", "file-user"}});
    }

    FileAuthStore loaded(path);
    REQUIRE(loaded.token() == kFutureToken);
    REQUIRE(loaded.record()["id"] == "file-user");
    loaded.clear();
    std::filesystem::remove(path);
}

TEST_CASE("Auth store cookie helpers round-trip", "[store]") {
    BaseAuthStore store;
    store.save(kFutureToken, json{{"id", "cookie-user"}, {"email", "a@b.c"}});
    const auto cookie = store.export_to_cookie();
    REQUIRE(cookie.find("pb_auth=") == 0);

    BaseAuthStore loaded;
    loaded.load_from_cookie(cookie);
    REQUIRE(loaded.token() == kFutureToken);
    REQUIRE(loaded.record()["id"] == "cookie-user");
}
