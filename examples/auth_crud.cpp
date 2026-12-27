#include <cstdlib>
#include <iostream>
#include <string>

#include <pocketbase/pocketbase.hpp>

int main() {
    const char* url = std::getenv("POCKETBASE_URL");
    pocketbase::Client pb(url ? url : "http://127.0.0.1:8090");

    try {
        const auto auth = pb.collection("users").authWithPassword("test@example.com", "1234567890");
        std::cout << "authenticated as " << auth.record.id() << "\n";

        auto created = pb.collection("posts").create(pocketbase::json{
            {"title", "Hello from C++"},
            {"status", "published"},
        });
        std::cout << "created " << created.id() << "\n";

        const auto page = pb.collection("posts").getList(1, 30, pocketbase::json{
            {"filter", pb.filter("status = {:status}", pocketbase::json{{"status", "published"}})},
            {"sort", "-created"},
        });
        std::cout << "listed " << page.items.size() << " posts\n";

        pb.collection("posts").update(created.id(), pocketbase::json{{"title", "Updated from C++"}});
        pb.collection("posts").delete_one(created.id());
    } catch (const pocketbase::ClientResponseError& err) {
        std::cerr << "request failed (" << err.status() << "): " << err.what() << "\n";
        return 1;
    }
    return 0;
}
