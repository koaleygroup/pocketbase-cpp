#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include <httplib.h>

#include <pocketbase/pocketbase.hpp>

#include "../src/query_encoding.hpp"
#include "mock_http.hpp"

using pb::BaseAuthStore;
using pb::PocketBase;
using pb::ClientResponseError;
using pb::FileAuthStore;
using pb::filter;
using pb::getTokenPayload;
using pb::isTokenExpired;
using pb::isTokenValid;
using pb::json;
using pb::test::makeMock;

namespace {

const char* kPayloadToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjN9.da77dJt5jjPU43vaaCr6WeHEXrxzB37b0edfjwyD-2M";
const char* kExpiredToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjMsImV4cCI6MTYyNDc4ODAwMH0.WOzXh8TQh6fBXJJlOvHktBuv7D8eSyrYx4_IBj2Deyo";
const char* kFutureToken =
    "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJ0ZXN0IjoxMjMsImV4cCI6MTkwODc4NDgwMH0.vVbRVx-Bs7pusxfU8TTTOEtNcUEYSzmJUboC68PB5iE";

}  // namespace

TEST_CASE("PocketBase constructor and collection cache", "[client]") {
    auto mock = makeMock();
    PocketBase client("test_base_url", nullptr, "test_language", mock);

    REQUIRE(client.baseURL() == "test_base_url");
    REQUIRE(client.lang() == "test_language");
    REQUIRE_FALSE(client.authStore().isValid());

    auto& first = client.collection("test1");
    auto& second = client.collection("test2");
    auto& again = client.collection("test1");
    REQUIRE(&first == &again);
    REQUIRE(&first != &second);
    REQUIRE(first.baseCrudPath() == "/api/collections/test1/records");
    REQUIRE(second.baseCrudPath() == "/api/collections/test2/records");
    REQUIRE(&client.admins() == &client.collection("_superusers"));
}

TEST_CASE("PocketBase buildURL concatenates paths", "[client]") {
    PocketBase trailing("test_base_url/");
    REQUIRE(trailing.buildURL("test123") == "test_base_url/test123");
    REQUIRE(trailing.buildURL("/test123") == "test_base_url/test123");

    PocketBase plain("test_base_url");
    REQUIRE(plain.buildURL("test123") == "test_base_url/test123");
    REQUIRE(plain.buildURL("/test123") == "test_base_url/test123");
}

TEST_CASE("PocketBase send serializes query, auth, and language headers", "[client]") {
    auto mock = makeMock();
    PocketBase client("test_base_url", nullptr, "test_language_A", mock);
    mock->on("GET", "test_base_url/123?queryA=456", 200, R"({"ok":true})");

    const auto data = client.send("/123", json{{"queryA", 456}, {"queryB", nullptr}});
    REQUIRE(data["ok"] == true);
    REQUIRE(mock->last().headers.at("Accept-Language") == "test_language_A");
    REQUIRE(mock->last().headers.find("Authorization") == mock->last().headers.end());

    mock->on("GET", "test_base_url/admin", 200, "{}");
    client.authStore().save("token123", json{{"id", "admin"}});
    client.send("/admin");
    REQUIRE(mock->last().headers.at("Authorization") == "token123");
}

TEST_CASE("PocketBase send hooks and error handling", "[client]") {
    auto mock = makeMock();
    PocketBase client("test_base_url", nullptr, "en-US", mock);

    client.beforeSend = [](std::string& url, json& options) {
        options["headers"] = json{{"X-Custom-Header", "456"}};
        url = "test_base_url/new";
        return json{{"url", url}, {"options", options}};
    };
    mock->on("GET", "test_base_url/new", 200, R"({"value":123})");
    const auto hooked = client.send("/old");
    REQUIRE(hooked["value"] == 123);
    REQUIRE(mock->last().headers.at("X-Custom-Header") == "456");

    client.beforeSend = nullptr;
    client.afterSend = [](const pb::HttpResponse&, json, const json&) { return json{{"replaced", true}}; };
    mock->on("GET", "test_base_url/after", 200, R"({"value":1})");
    REQUIRE(client.send("/after")["replaced"] == true);

    mock->on("GET", "test_base_url/missing", 404, R"({"message":"not found"})");
    REQUIRE_THROWS_AS(client.send("/missing"), ClientResponseError);
}

TEST_CASE("PocketBase 401 clears the auth store unless disabled", "[client]") {
    auto mock = makeMock();
    PocketBase client("test_base_url", nullptr, "en-US", mock);
    client.authStore().save("token123", json{{"id", "u1"}});

    mock->on("GET", "test_base_url/secret", 401, R"({"message":"unauthorized"})");
    REQUIRE_THROWS_AS(client.send("/secret"), ClientResponseError);
    REQUIRE(client.authStore().token().empty());

    client.authStore().save("token123", json{{"id", "u1"}});
    client.autoClearAuthStore(false);
    mock->on("GET", "test_base_url/secret", 401, R"({"message":"unauthorized"})");
    REQUIRE_THROWS_AS(client.send("/secret"), ClientResponseError);
    REQUIRE(client.authStore().token() == "token123");
}

TEST_CASE("ClientResponseError stores response metadata", "[error]") {
    ClientResponseError err("http://example.com", 400, json{{"message", "test message"}}, true);
    REQUIRE(err.url() == "http://example.com");
    REQUIRE(err.status() == 400);
    REQUIRE(err.response()["message"] == "test message");
    REQUIRE(err.isAbort());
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
    REQUIRE(getTokenPayload(kPayloadToken) == json{{"test", 123}});
    REQUIRE(getTokenPayload("") == json::object());
    REQUIRE(getTokenPayload("abc") == json::object());
    REQUIRE(getTokenPayload("a.b.c") == json::object());

    REQUIRE(isTokenExpired(""));
    REQUIRE(isTokenExpired(
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.e30.Et9HFtf9R3GEMA0IICOfFMVXY7kkTX1wr4qCyhIf58U"));
    REQUIRE_FALSE(isTokenExpired(kPayloadToken));
    REQUIRE(isTokenExpired(kExpiredToken));
    REQUIRE_FALSE(isTokenExpired(kFutureToken));
    REQUIRE(isTokenValid(kFutureToken));
    REQUIRE_FALSE(isTokenValid(kExpiredToken));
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
    auto unsub = store.onChange([&](const std::string&, const json&) { ++changes; });

    store.save(kFutureToken, json{{"id", "u1"}, {"collectionName", "users"}});
    REQUIRE(store.token() == kFutureToken);
    REQUIRE(store.record()["id"] == "u1");
    REQUIRE(store.isValid());
    REQUIRE_FALSE(store.isSuperuser());
    REQUIRE(changes == 1);

    store.clear();
    REQUIRE(store.token().empty());
    REQUIRE_FALSE(store.isValid());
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
    const auto cookie = store.exportToCookie();
    REQUIRE(cookie.find("pb_auth=") == 0);

    BaseAuthStore loaded;
    loaded.loadFromCookie(cookie);
    REQUIRE(loaded.token() == kFutureToken);
    REQUIRE(loaded.record()["id"] == "cookie-user");
}

TEST_CASE("Encoded queries keep semicolons without changing redirect encoding", "[http]") {
    // Use cpp-httplib's actual request writer and redirect logic without a socket.
    class RedirectClient final : public httplib::ClientImpl {
    public:
        RedirectClient() : ClientImpl("example.invalid", 80) {}
        std::vector<std::string> requests;

    private:
        bool ensure_socket_connection(Socket&, httplib::Error&) override { return true; }

        bool process_socket(const Socket&, std::chrono::steady_clock::time_point,
                            std::function<bool(httplib::Stream&)> process) override {
            const std::string response = requests.empty()
                ? "HTTP/1.1 302 Found\r\nLocation: /next+page\r\nContent-Length: 0\r\n\r\n"
                : "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n";
            httplib::detail::BufferStream stream;
            stream.write(response.data(), response.size());
            const auto index = requests.size();
            requests.emplace_back();
            const auto ok = process(stream);
            const auto request = stream.get_buffer().substr(response.size());
            requests[index] = request.substr(0, request.find("\r\n"));
            return ok;
        }
    };

    RedirectClient client;
    const std::string path = "/records?filter=user%3Bname%2Btag%40example.org";
    pb::detail::configureQueryEncoding(client, path);
    client.set_follow_location(true);
    const auto response = client.Get(path);
    REQUIRE(response);
    REQUIRE(response->status == 200);
    REQUIRE(client.requests.size() == 2);
    REQUIRE(client.requests[0] == "GET " + path + " HTTP/1.1");
    REQUIRE(client.requests[1] == "GET /next%2Bpage HTTP/1.1");

    REQUIRE_FALSE(pb::detail::preserveEncodedQuery("/raw path?filter=%3B"));
    REQUIRE_FALSE(pb::detail::preserveEncodedQuery("/path?filter=%3B&value=raw\nline"));
    REQUIRE_FALSE(pb::detail::preserveEncodedQuery("/path?filter=%3B&bad=%G0"));
}
