#include <pocketbase/pocketbase.hpp>

namespace pb {

int versionStub() {
    json payload = {{"ok", true}, {"version", version}};
    return payload.value("ok", false) ? 0 : 1;
}

}  // namespace pb
