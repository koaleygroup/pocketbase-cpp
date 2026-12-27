#include <cstdlib>
#include <iostream>

#include <pocketbase/pocketbase.hpp>

int main(int argc, char** argv) {
    const char* url = std::getenv("POCKETBASE_URL");
    pocketbase::Client pb(url ? url : "http://127.0.0.1:8090");
    const std::string path = argc > 1 ? argv[1] : "avatar.png";

    try {
        pb.collection("users").authWithPassword("test@example.com", "1234567890");
        auto record = pb.collection("posts").create(pocketbase::json{
            {"title", "Post with file"},
            {"document", {{"path", path}, {"filename", "document.bin"}}},
        });
        const auto file_url = pb.files().getURL(record.data(), record.get<std::string>("document"));
        std::cout << "uploaded file: " << file_url << "\n";
    } catch (const pocketbase::ClientResponseError& err) {
        std::cerr << "upload failed (" << err.status() << "): " << err.what() << "\n";
        return 1;
    }
    return 0;
}
