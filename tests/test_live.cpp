#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <pocketbase/pocketbase.hpp>

using pb::ClientResponseError;
using pb::json;
using pb::PocketBase;

namespace {

std::string envOrEmpty(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string{};
}

std::string liveURL() {
    auto url = envOrEmpty("POCKETBASE_URL");
    if (url.empty()) {
        SKIP("Set POCKETBASE_URL to run the live PocketBase tests");
    }
    return url;
}

std::string uniqueName(const std::string& prefix) {
    static int counter = 0;
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return prefix + "_" + std::to_string(now % 1000000000) + "_" + std::to_string(++counter);
}

// Authenticated superuser client that removes any collections it created.
class LiveFixture {
public:
    LiveFixture() : client(liveURL()) {
        const auto email = envOrEmpty("POCKETBASE_SUPERUSER_EMAIL");
        const auto password = envOrEmpty("POCKETBASE_SUPERUSER_PASSWORD");
        if (email.empty() || password.empty()) {
            SKIP("Set POCKETBASE_SUPERUSER_EMAIL and POCKETBASE_SUPERUSER_PASSWORD to run this live test");
        }
        client.timeout = std::chrono::seconds(15);
        client.collection("_superusers").authWithPassword(email, password);
    }

    ~LiveFixture() {
        try {
            client.realtime().unsubscribe();
        } catch (...) {
        }
        for (auto it = collections_.rbegin(); it != collections_.rend(); ++it) {
            try {
                client.collections().deleteOne(*it);
            } catch (...) {
            }
        }
    }

    LiveFixture(const LiveFixture&) = delete;
    LiveFixture& operator=(const LiveFixture&) = delete;

    std::string createCollection(const std::string& type = "base") {
        const auto name = uniqueName("cpp_live");
        json body = {
            {"name", name},
            {"type", type},
            {"fields", json::array({
                {{"name", "title"}, {"type", "text"}},
                {{"name", "score"}, {"type", "number"}},
                {{"name", "document"}, {"type", "file"}, {"maxSelect", 1}},
            })},
        };
        const auto created = client.collections().create(body);
        collections_.push_back(created.id());
        return name;
    }

    PocketBase client;

private:
    std::vector<std::string> collections_;
};

json textFile(const std::string& filename, const std::string& content) {
    return {{"filename", filename}, {"content", content}, {"contentType", "text/plain"}};
}

}  // namespace

TEST_CASE("Live PocketBase health check", "[live]") {
    PocketBase client(liveURL());
    const auto health = client.health().check();
    REQUIRE(health.value("code", 0) == 200);
}

TEST_CASE("Live superuser authentication", "[live]") {
    LiveFixture live;
    auto& client = live.client;
    REQUIRE(client.authStore().isValid());
    REQUIRE(client.authStore().isSuperuser());

    const auto refreshed = client.collection("_superusers").authRefresh();
    REQUIRE_FALSE(refreshed.token.empty());
    REQUIRE(client.authStore().token() == refreshed.token);

    PocketBase anonymous(client.baseURL());
    REQUIRE_THROWS_AS(anonymous.collection("_superusers").authWithPassword("nobody@example.com", "wrong-password"),
                      ClientResponseError);
    REQUIRE_FALSE(anonymous.authStore().isValid());
}

TEST_CASE("Live collection and record CRUD", "[live]") {
    LiveFixture live;
    auto& client = live.client;
    const auto name = live.createCollection();

    const auto collection = client.collections().getOne(name);
    REQUIRE(collection.name() == name);
    REQUIRE(collection.isBase());
    REQUIRE_FALSE(collection.fields().empty());

    auto& records = client.collection(name);
    const auto first = records.create(json{{"title", "alpha \"quoted\""}, {"score", 1}});
    const std::string secondTitle = "beta; user+tag@example.org";
    const auto second = records.create(json{{"title", secondTitle}, {"score", 2}});
    const auto third = records.create(json{{"title", "John Doe"}, {"score", 3}});
    REQUIRE_FALSE(first.id().empty());
    REQUIRE(first.collectionName() == name);

    REQUIRE(records.getOne(first.id()).get<std::string>("title") == "alpha \"quoted\"");

    const auto page = records.getList(1, 2, json{{"sort", "-score"}});
    REQUIRE(page.total_items == 3);
    REQUIRE(page.total_pages == 2);
    REQUIRE(page.items.size() == 2);
    REQUIRE(page.items.front().get<int>("score") == 3);

    REQUIRE(records.getFullList(json{{"batch", 2}}).size() == 3);

    const auto filter = client.filter("title = {:title}", json{{"title", "alpha \"quoted\""}});
    REQUIRE(records.getFirstListItem(filter).id() == first.id());

    const auto byName = records.getList(1, 3, json{{"filter", "(title='John Doe')"}});
    REQUIRE(byName.items.size() == 1);
    REQUIRE(byName.items.front().id() == third.id());

    // Go's query parser discards a parameter containing a raw semicolon.
    const auto byTitle = client.filter("title = {:title}", json{{"title", secondTitle}});
    const auto matches = records.getList(1, 3, json{{"filter", byTitle}});
    REQUIRE(matches.items.size() == 1);
    REQUIRE(matches.items.front().id() == second.id());

    const auto reserved = records.create(json{{"title", "a&b 100%"}, {"score", 4}});
    const auto byReserved = client.filter("title = {:title}", json{{"title", "a&b 100%"}});
    const auto reservedMatches = records.getList(1, 4, json{{"filter", byReserved}});
    REQUIRE(reservedMatches.items.size() == 1);
    REQUIRE(reservedMatches.items.front().id() == reserved.id());

    const auto byPlus = records.getList(1, 4, json{{"filter", "title ~ 'user+tag@example.org'"}});
    REQUIRE(byPlus.items.size() == 1);
    REQUIRE(byPlus.items.front().id() == second.id());

    const auto updated = records.update(second.id(), json{{"score", 20}});
    REQUIRE(updated.get<int>("score") == 20);

    REQUIRE(records.deleteOne(second.id()));
    try {
        records.getOne(second.id());
        FAIL("Expected a 404 for the deleted record");
    } catch (const ClientResponseError& err) {
        REQUIRE(err.status() == 404);
    }

    REQUIRE(client.collections().truncate(name));
    REQUIRE(records.getList().total_items == 0);
}

TEST_CASE("Live file upload and download", "[live]") {
    LiveFixture live;
    auto& client = live.client;
    auto& records = client.collection(live.createCollection());

    const auto record = records.create(json{
        {"title", "with file"},
        {"score", 5},
        {"document", textFile("notes.txt", "hello from c++")},
    });
    const auto filename = record.get<std::string>("document");
    REQUIRE(filename.find("notes") == 0);
    REQUIRE(record.get<std::string>("title") == "with file");
    REQUIRE(record.get<int>("score") == 5);

    pb::HttpRequest request;
    request.url = client.files().getURL(record.data(), filename);
    const auto response = client.transport().send(request);
    REQUIRE(response.status == 200);
    REQUIRE(response.body == "hello from c++");

    const auto replaced = records.update(record.id(), json{{"document", textFile("other.txt", "updated")}});
    REQUIRE(replaced.get<std::string>("document").find("other") == 0);

    REQUIRE_FALSE(client.files().getToken().empty());
}

TEST_CASE("Live auth collection flows", "[live]") {
    LiveFixture live;
    auto& client = live.client;
    const auto name = live.createCollection("auth");

    const auto user = client.collection(name).create(json{
        {"email", "user@example.com"},
        {"password", "user-password-123"},
        {"passwordConfirm", "user-password-123"},
    });

    PocketBase session(client.baseURL());
    const auto methods = session.collection(name).listAuthMethods();
    REQUIRE(methods.contains("password"));

    const auto auth = session.collection(name).authWithPassword("user@example.com", "user-password-123");
    REQUIRE(auth.record.id() == user.id());
    REQUIRE(session.authStore().isValid());
    REQUIRE_FALSE(session.authStore().isSuperuser());

    REQUIRE(client.collection(name).listExternalAuths(user.id()).empty());

    auto impersonated = client.collection(name).impersonate(user.id(), 600);
    REQUIRE(impersonated->authStore().isValid());
    REQUIRE(impersonated->authStore().record().value("id", std::string{}) == user.id());
    REQUIRE_FALSE(impersonated->files().getToken().empty());
}

TEST_CASE("Live batch requests", "[live]") {
    LiveFixture live;
    auto& client = live.client;
    const auto name = live.createCollection();
    auto& records = client.collection(name);
    const auto existing = records.create(json{{"title", "existing"}});
    const auto doomed = records.create(json{{"title", "doomed"}});

    const auto previous = client.settings().getAll().value("batch", json::object());
    json enabled = previous;
    enabled["enabled"] = true;
    client.settings().update(json{{"batch", enabled}});

    auto batch = client.createBatch();
    batch->collection(name).create(json{{"title", "created"}, {"document", textFile("batch.txt", "batch file")}});
    batch->collection(name).update(existing.id(), json{{"title", "updated"}});
    batch->collection(name).upsert(json{{"id", "batchupsert0001"}, {"title", "upserted"}});
    batch->collection(name).deleteOne(doomed.id());
    const auto result = batch->send();

    client.settings().update(json{{"batch", previous}});

    REQUIRE(result.is_array());
    REQUIRE(result.size() == 4);
    const auto created = result[0].value("body", json::object());
    REQUIRE(created.value("title", std::string{}) == "created");
    REQUIRE(created.value("document", std::string{}).find("batch") == 0);
    REQUIRE(records.getOne(existing.id()).get<std::string>("title") == "updated");
    REQUIRE(records.getOne("batchupsert0001").get<std::string>("title") == "upserted");
    REQUIRE(records.getList().total_items == 3);
}

TEST_CASE("Live realtime subscription", "[live]") {
    // Declared before the fixture so the realtime thread is stopped first.
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<std::pair<std::string, std::string>> events;

    LiveFixture live;
    auto& client = live.client;
    auto& records = client.collection(live.createCollection());

    auto unsubscribe = records.subscribe("*", [&](const pb::RecordSubscription& event) {
        std::lock_guard<std::mutex> lock(mutex);
        events.emplace_back(event.action, event.record.id());
        cv.notify_all();
    });
    REQUIRE(client.realtime().isConnected());

    const auto created = records.create(json{{"title", "live"}});
    records.update(created.id(), json{{"title", "changed"}});

    {
        std::unique_lock<std::mutex> lock(mutex);
        REQUIRE(cv.wait_for(lock, std::chrono::seconds(10), [&] { return events.size() >= 2; }));
        REQUIRE(events[0] == std::make_pair(std::string("create"), created.id()));
        REQUIRE(events[1] == std::make_pair(std::string("update"), created.id()));
    }

    unsubscribe();
    REQUIRE_FALSE(client.realtime().isConnected());
}

TEST_CASE("Live admin services", "[live]") {
    LiveFixture live;
    auto& client = live.client;

    const auto scaffolds = client.collections().getScaffolds();
    REQUIRE(scaffolds.contains("base"));
    REQUIRE(scaffolds.contains("auth"));
    REQUIRE(client.collections().getAllOAuth2Providers().is_array());
    REQUIRE(client.collections().dryRunViewQuery("SELECT id FROM _superusers").contains("fields"));

    REQUIRE(client.settings().getAll().contains("meta"));
    REQUIRE(client.logs().getList(1, 5).page == 1);
    REQUIRE(client.logs().getStats().is_array());

    const auto crons = client.crons().getFullList();
    REQUIRE_FALSE(crons.empty());
    REQUIRE(client.crons().run(crons.front().id));

    const auto sql = client.sql().run("SELECT 1 AS one");
    REQUIRE(sql.value("rows", json::array()).size() == 1);

    const auto backup = uniqueName("cpp_live") + ".zip";
    REQUIRE(client.backups().create(backup));
    const auto backups = client.backups().getFullList();
    REQUIRE(std::any_of(backups.begin(), backups.end(), [&](const pb::BackupFileInfo& info) {
        return info.key == backup;
    }));

    pb::HttpRequest request;
    request.url = client.backups().getDownloadURL(client.files().getToken(), backup);
    REQUIRE(client.transport().send(request).status == 200);
    REQUIRE(client.backups().deleteOne(backup));
}
