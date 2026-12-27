#include <catch2/catch_test_macros.hpp>

#include <pocketbase/pocketbase.hpp>

#include "mock_http.hpp"

using pocketbase::Client;
using pocketbase::ClientResponseError;
using pocketbase::json;
using pocketbase::test::make_mock;
using pocketbase::test::MockReply;

namespace {

bool header_eq(const pocketbase::HttpRequest& request, const std::string& key, const std::string& value) {
    const auto it = request.headers.find(key);
    return it != request.headers.end() && it->second == value;
}

json opts() { return json{{"q1", 123}, {"headers", {{"x-test", "456"}}}}; }

}  // namespace

TEST_CASE("FileService URL and token helpers", "[files]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);

    REQUIRE(client.files().getURL(json{{"id", ""}, {"collectionId", "123"}}, "demo.png").empty());
    REQUIRE(client.files().getURL(json{{"id", "456"}, {"collectionId", "123"}}, "").empty());
    REQUIRE(client.files().getURL(json{{"id", "456"}, {"collectionId", "123"}, {"collectionName", "789"}}, "demo.png") ==
            "test_base_url/api/files/123/456/demo.png");

    const auto url = client.files().getURL(json{{"id", "456"}, {"collectionId", "123"}}, "demo=",
                                           json{{"test", "abc"}, {"skip1", nullptr}, {"arr", json::array({1, 2})}});
    REQUIRE(url.find("test_base_url/api/files/123/456/demo%3D?") == 0);
    REQUIRE(url.find("test=abc") != std::string::npos);
    REQUIRE(url.find("arr=1") != std::string::npos);
    REQUIRE(url.find("arr=2") != std::string::npos);

    mock->on(MockReply{"POST", "/api/files/token", 200, R"({"token":"789"})",
                       [](const pocketbase::HttpRequest& req) {
                           return req.url.find("q1=123") != std::string::npos && header_eq(req, "x-test", "456");
                       }});
    REQUIRE(client.files().getToken(opts()) == "789");
}

TEST_CASE("CollectionService extra endpoints", "[collections]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);
    auto& collections = client.collections();

    mock->on(MockReply{"PUT", "/api/collections/import", 204, "",
                       [](const pocketbase::HttpRequest& req) {
                           return req.body.find("deleteMissing") != std::string::npos &&
                                  header_eq(req, "x-test", "123");
                       }});
    REQUIRE(collections.import_collections(json::array({json{{"id", "id1"}}, json{{"id", "id2"}}}), true,
                                           json{{"q1", 456}, {"headers", {{"x-test", "123"}}}}));

    mock->on(MockReply{"DELETE", "/api/collections/test%3D/truncate", 204, "",
                       [](const pocketbase::HttpRequest& req) { return header_eq(req, "x-test", "123"); }});
    REQUIRE(collections.truncate("test=", json{{"q1", 456}, {"headers", {{"x-test", "123"}}}}));

    mock->on("GET", "/api/collections/meta/scaffolds", 200, R"({"base":{"name":"base"}})");
    REQUIRE(collections.get_scaffolds(json{{"q1", 456}, {"headers", {{"x-test", "123"}}}}).at("base").name() == "base");

    mock->on("GET", "/api/collections/meta/oauth2-providers", 200, R"([{"name":"test_name"}])");
    REQUIRE(collections.get_all_oauth2_providers(json{{"q1", 456}})[0]["name"] == "test_name");

    mock->on(MockReply{"POST", "/api/collections/meta/dry-run-view", 200, R"([{"id":1}])",
                       [](const pocketbase::HttpRequest& req) {
                           return req.body.find("test_query") != std::string::npos;
                       }});
    REQUIRE(collections.dry_run_view_query("test_query", json{{"q1", 456}})[0]["id"] == 1);
}

TEST_CASE("LogService and HealthService requests", "[logs]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);

    mock->on(MockReply{"GET", "/api/logs", 200,
                       R"({"page":2,"perPage":1,"totalItems":3,"totalPages":3,"items":[{"id":"test123"}]})",
                       [](const pocketbase::HttpRequest& req) {
                           return req.url.find("page=2") != std::string::npos && header_eq(req, "x-test", "456");
                       }});
    const auto list = client.logs().get_list(2, 1, json{{"q1", "abc"}, {"headers", {{"x-test", "456"}}}});
    REQUIRE(list.page == 2);
    REQUIRE(list.items[0].id() == "test123");

    mock->on("GET", "/api/logs/test%3F123", 200, R"({"id":"test123"})");
    REQUIRE(client.logs().get_one("test?123", json{{"q1", "abc"}, {"headers", {{"x-test", "456"}}}}).id() == "test123");

    try {
        client.logs().get_one("");
        FAIL("expected missing log id");
    } catch (const ClientResponseError& err) {
        REQUIRE(std::string(err.what()) == "Missing required log id.");
    }

    mock->on("GET", "/api/logs/stats", 200, R"([{"total":123,"date":"2022-01-01 00:00:00"}])");
    REQUIRE(client.logs().get_stats(json{{"q1", "abc"}})[0]["total"] == 123);

    mock->on("DELETE", "/api/logs", 204, "");
    REQUIRE(client.logs().truncate(json{{"q1", 456}, {"headers", {{"x-test", "123"}}}}));

    mock->on("GET", "/api/health", 200, R"({"code":200,"message":"test","data":{}})");
    REQUIRE(client.health().check(opts())["message"] == "test");
}

TEST_CASE("Settings, backup, cron, and SQL services", "[admin]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);

    mock->on("GET", "/api/settings", 200, R"({"test":"abc"})");
    REQUIRE(client.settings().get_all(opts())["test"] == "abc");

    mock->on(MockReply{"PATCH", "/api/settings", 200, R"({"test":"abc"})",
                       [](const pocketbase::HttpRequest& req) { return req.body.find("\"b1\":123") != std::string::npos; }});
    REQUIRE(client.settings().update(json{{"b1", 123}}, json{{"headers", {{"x-test", "456"}}}})["test"] == "abc");

    mock->on("POST", "/api/settings/test/s3", 204, "");
    REQUIRE(client.settings().test_s3("storage", opts()));
    mock->on("POST", "/api/settings/test/email", 204, "");
    REQUIRE(client.settings().test_email("test_collection", "test@example.com", "abc", opts()));
    mock->on("POST", "/api/settings/apple/generate-client-secret", 200, R"({"secret":"test"})");
    REQUIRE(client.settings().generate_apple_client_secret("1", "2", "3", "4", 5, opts())["secret"] == "test");

    mock->on("GET", "/api/backups", 200,
             R"([{"key":"test1","size":100,"modified":"2023-05-18 10:00:00.123Z"}])");
    REQUIRE(client.backups().get_full_list(json{{"q1", 123}, {"headers", {{"x-test", "123"}}}})[0].key == "test1");
    mock->on("POST", "/api/backups/upload", 204, "");
    REQUIRE(client.backups().upload(json{{"file", "123"}}, json{{"q1", 123}}));
    mock->on("POST", "/api/backups", 204, "");
    REQUIRE(client.backups().create("@test", json{{"q1", 123}}));
    mock->on("DELETE", "/api/backups/%40test", 204, "");
    REQUIRE(client.backups().delete_one("@test", json{{"q1", 123}}));
    mock->on("POST", "/api/backups/%40test/restore", 204, "");
    REQUIRE(client.backups().restore("@test", json{{"q1", 123}}));
    REQUIRE(client.backups().getDownloadURL("@token", "@test") == "test_base_url/api/backups/%40test?token=%40token");

    mock->on("GET", "/api/crons", 200, R"([{"id":"test1","expression":"* * * * *"}])");
    REQUIRE(client.crons().get_full_list(json{{"q1", 123}})[0].id == "test1");
    mock->on("POST", "/api/crons/%40test", 204, "");
    REQUIRE(client.crons().run("@test", json{{"q1", 123}}));

    mock->on(MockReply{"POST", "/api/sql", 200,
                       R"({"execTime":1,"affectedRows":2,"columns":[{"name":"col1"}],"rows":[["a"],[null]]})",
                       [](const pocketbase::HttpRequest& req) { return req.body.find("test_query") != std::string::npos; }});
    REQUIRE(client.sql().run("test_query", opts())["affectedRows"] == 2);
}

TEST_CASE("BatchService sends multipart payload", "[batch]") {
    auto mock = make_mock();
    Client client("test_base_url", nullptr, "en-US", mock);
    auto batch = client.createBatch();
    batch->collection("@test1").create(json{{"create_test", 1}}, json{{"fields", "1abc"}});
    batch->collection("@test1").upsert(json{{"upsert_test", 2}}, json{{"fields", "2abc"}});
    batch->collection("@test2").update("@update", json{{"update_test", 3}}, json{{"fields", "3abc"}});
    batch->collection("@test2").delete_one("@delete", json{{"fields", "4abc"}});

    mock->on(MockReply{"POST", "/api/batch", 200, R"([{"status":200}])",
                       [](const pocketbase::HttpRequest& req) {
                           if (!req.multipart || !header_eq(req, "x-test", "123")) {
                               return false;
                           }
                           bool has_payload = false;
                           for (const auto& field : req.fields) {
                               if (field.first == "@jsonPayload" && field.second.find("create_test") != std::string::npos &&
                                   field.second.find("%40test1") != std::string::npos) {
                                   has_payload = true;
                               }
                           }
                           return has_payload;
                       }});
    const auto result = batch->send(json{{"q1", 123}, {"headers", {{"x-test", "123"}}}});
    REQUIRE(result.is_array());
}
