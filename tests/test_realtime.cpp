#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include <pocketbase/pocketbase.hpp>

#include "mock_http.hpp"
#include "mock_sse.hpp"

using pb::PocketBase;
using pb::json;
using pb::test::FakeSseTransport;
using pb::test::makeMock;

TEST_CASE("RealtimeService subscribe, dispatch, and unsubscribe", "[realtime]") {
    auto mock = makeMock();
    auto sse = std::make_shared<FakeSseTransport>();
    PocketBase client("test_base_url", nullptr, "en-US", mock, sse);

    mock->on("POST", "/api/realtime", 204, "");

    std::string action;
    std::string record_id;
    auto unsub = client.collection("posts").subscribe("*", [&](const pb::RecordSubscription& event) {
        action = event.action;
        record_id = event.record.id();
    });

    REQUIRE(client.realtime().isConnected());
    REQUIRE(client.realtime().clientId() == "client123");
    REQUIRE(sse->last_url.find("/api/realtime") != std::string::npos);
    REQUIRE(mock->last().method == "POST");
    REQUIRE(mock->last().body.find("posts/*") != std::string::npos);

    sse->emit(pb::SseMessage{
        "",
        "posts/*",
        R"({"action":"create","record":{"id":"rec1","collectionName":"posts"}})",
    });
    REQUIRE(action == "create");
    REQUIRE(record_id == "rec1");

    mock->on("POST", "/api/realtime", 204, "");
    unsub();
    REQUIRE_FALSE(client.realtime().isConnected());
}

TEST_CASE("RealtimeService rejects empty topic", "[realtime]") {
    auto mock = makeMock();
    auto sse = std::make_shared<FakeSseTransport>();
    PocketBase client("test_base_url", nullptr, "en-US", mock, sse);
    REQUIRE_THROWS(client.realtime().subscribe("", [](const json&) {}));
}
