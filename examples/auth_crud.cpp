#include <cstdlib>
#include <iostream>
#include <string>

#include <pocketbase/pocketbase.hpp>

int main() {
    const char* url = std::getenv("POCKETBASE_URL");
    pb::PocketBase app(url ? url : "http://127.0.0.1:8090");

    try {
        const auto auth = app.collection("users").authWithPassword("test@example.com", "1234567890");
        std::cout << "authenticated as " << auth.record.id() << "\n";

        auto created = app.collection("posts").create(pb::json{
            {"title", "Hello from C++"},
            {"status", "published"},
        });
        std::cout << "created " << created.id() << "\n";

        const auto page = app.collection("posts").getList(1, 30, pb::json{
            {"filter", app.filter("status = {:status}", pb::json{{"status", "published"}})},
            {"sort", "-created"},
        });
        std::cout << "listed " << page.items.size() << " posts\n";

        app.collection("posts").update(created.id(), pb::json{{"title", "Updated from C++"}});
        app.collection("posts").delete_one(created.id());
    } catch (const pb::ClientResponseError& err) {
        std::cerr << "request failed (" << err.status() << "): " << err.what() << "\n";
        return 1;
    }
    return 0;
}
