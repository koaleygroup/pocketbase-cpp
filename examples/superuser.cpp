#include <cstdlib>
#include <iostream>

#include <pocketbase/pocketbase.hpp>

int main() {
    const char* url = std::getenv("POCKETBASE_URL");
    pocketbase::Client pb(url ? url : "http://127.0.0.1:8090");

    try {
        pb.collection("_superusers").authWithPassword("admin@example.com", "1234567890");
        const auto collections = pb.collections().get_full_list();
        std::cout << "collections: " << collections.size() << "\n";
        const auto health = pb.health().check();
        std::cout << "health: " << health.value("message", "") << "\n";
        const auto settings = pb.settings().getAll();
        std::cout << "app name: " << settings.value("meta", pocketbase::json::object()).value("appName", "") << "\n";
    } catch (const pocketbase::ClientResponseError& err) {
        std::cerr << "superuser request failed (" << err.status() << "): " << err.what() << "\n";
        return 1;
    }
    return 0;
}
