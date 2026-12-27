#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

#include <pocketbase/pocketbase.hpp>

int main() {
    const char* url = std::getenv("POCKETBASE_URL");
    pocketbase::Client pb(url ? url : "http://127.0.0.1:8090");

    try {
        auto unsubscribe = pb.collection("posts").subscribe("*", [](const pocketbase::RecordSubscription& event) {
            std::cout << event.action << " " << event.record.id() << "\n";
        });
        std::cout << "listening for posts changes; press Ctrl+C to stop\n";
        std::this_thread::sleep_for(std::chrono::seconds(30));
        unsubscribe();
    } catch (const pocketbase::ClientResponseError& err) {
        std::cerr << "realtime failed (" << err.status() << "): " << err.what() << "\n";
        return 1;
    }
    return 0;
}
