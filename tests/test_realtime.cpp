#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <memory>
#include <string>

#include <pocketbase/pocketbase.hpp>

#include "mock_http.hpp"
#include "mock_sse.hpp"

using pocketbase::Client;
using pocketbase::json;
using pocketbase::test::FakeSseTransport;
using pocketbase::test::make_mock;

TEST_CASE("RealtimeService subscribe, dispatch, and unsubscribe", "[realtime]") {
    auto mock = make_mock();
    auto sse = std::make_shared<FakeSseTransport>();
    Client client("test_base_url", nullptr, "en-US", mock, sse);

    mock->on("POST", "/api/realtime", 204, "");

    std::string action;
    std::string record_id;
    auto unsub = client.collection("posts").subscribe("*", [&](const pocketbase::RecordSubscription& event) {
        action = event.action;
        record_id = event.record.id();
    });

    REQUIRE(client.realtime().is_connected());
    REQUIRE(client.realtime().client_id() == "client123");
    REQUIRE(sse->last_url.find("/api/realtime") != std::string::npos);
    REQUIRE(mock->last().method == "POST");
    REQUIRE(mock->last().body.find("posts/*") != std::string::npos);

    sse->emit(pocketbase::SseMessage{
        "",
        "posts/*",
        R"({"action":"create","record":{"id":"rec1","collectionName":"posts"}})",
    });
    REQUIRE(action == "create");
    REQUIRE(record_id == "rec1");

    mock->on("POST", "/api/realtime", 204, "");
    unsub();
    REQUIRE_FALSE(client.realtime().is_connected());
}

TEST_CASE("RealtimeService rejects empty topic", "[realtime]") {
    auto mock = make_mock();
    auto sse = std::make_shared<FakeSseTransport>();
    Client client("test_base_url", nullptr, "en-US", mock, sse);
    REQUIRE_THROWS(client.realtime().subscribe("", [](const json&) {}));
}

TEST_CASE("optional live PocketBase smoke test", "[smoke]") {
    const char* base = std::getenv("POCKETBASE_URL");
    if (base == nullptr || std::string(base).empty()) {
        SKIP("Set POCKETBASE_URL to run the live PocketBase 0.43 smoke test");
    }

    Client client(base);
    const auto health = client.health().check();
    REQUIRE(health.value("code", 0) == 200);
}
