#include <pocketbase/services/health_service.hpp>

#include <pocketbase/client.hpp>

namespace pocketbase {

HealthService::HealthService(Client& client) : client_(&client) {}

json HealthService::check(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    return client_->send("/api/health", std::move(options));
}

}  // namespace pocketbase
