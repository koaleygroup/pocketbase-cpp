#include <pocketbase/services/cron_service.hpp>

#include <pocketbase/client.hpp>
#include <pocketbase/form.hpp>

namespace pocketbase {

CronService::CronService(Client& client) : client_(&client) {}

std::vector<CronJob> CronService::get_full_list(json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "GET";
    const auto data = client_->send("/api/crons", std::move(options));
    std::vector<CronJob> out;
    if (!data.is_array()) {
        return out;
    }
    for (const auto& item : data) {
        out.push_back(CronJob{item.value("id", std::string{}), item.value("expression", std::string{})});
    }
    return out;
}

bool CronService::run(const std::string& job_id, json options) {
    if (!options.is_object()) {
        options = json::object();
    }
    options["method"] = "POST";
    client_->send("/api/crons/" + encode_uri_component(job_id), std::move(options));
    return true;
}

}  // namespace pocketbase
