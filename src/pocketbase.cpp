#include <httplib.h>
#include <nlohmann/json.hpp>

// Translation unit placeholder until the SDK sources land in later tasks.
namespace pocketbase {
int version_stub() {
    nlohmann::json payload = {{"ok", true}};
    return payload.value("ok", false) ? 0 : 1;
}
}
