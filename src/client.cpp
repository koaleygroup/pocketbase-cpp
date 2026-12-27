#include <pocketbase/client.hpp>

#include <pocketbase/error.hpp>
#include <pocketbase/form.hpp>
#include <pocketbase/services/record_service.hpp>

#include <cctype>

namespace pocketbase {
namespace {

std::string header_value(const json& headers, const std::string& name) {
    if (!headers.is_object()) {
        return {};
    }
    std::string needle = name;
    for (char& c : needle) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        std::string key = it.key();
        for (char& c : key) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (key == needle) {
            return it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
        }
    }
    return {};
}

json parse_response_body(const std::string& body) {
    if (body.empty()) {
        return json::object();
    }
    try {
        return json::parse(body);
    } catch (...) {
        return json::object();
    }
}

}  // namespace

Client::Client(std::string base_url,
               std::shared_ptr<BaseAuthStore> auth_store,
               std::string lang,
               std::shared_ptr<HttpTransport> transport)
    : base_url_(std::move(base_url)),
      lang_(std::move(lang)),
      auth_store_(auth_store ? std::move(auth_store) : std::make_shared<BaseAuthStore>()),
      transport_(transport ? std::move(transport) : default_http_transport()) {}

std::string Client::build_url(const std::string& path) const {
    std::string url = base_url_;
    if (!path.empty()) {
        if (!url.empty() && url.back() != '/') {
            url.push_back('/');
        }
        url += path.front() == '/' ? path.substr(1) : path;
    }
    return url;
}

json Client::send(const std::string& path, json options) {
    options = normalize_send_options(std::move(options));
    std::string url = build_url(path);

    const auto query = serialize_query_params(options.value("query", json::object()));
    if (!query.empty()) {
        url += (url.find('?') == std::string::npos ? "?" : "&") + query;
    }

    const auto method = options.value("method", std::string("GET"));
    const json body = options.contains("body") ? options["body"] : json();
    const json files = options.contains("files") ? options["files"] : json();
    const auto prepared = prepare_body(body, files);

    json headers = options.contains("headers") && options["headers"].is_object()
                       ? options["headers"]
                       : json::object();

    if (!prepared.multipart && header_value(headers, "Content-Type").empty()) {
        headers["Content-Type"] = "application/json";
    }
    if (header_value(headers, "Accept-Language").empty()) {
        headers["Accept-Language"] = lang_;
    }
    if (!auth_store_->token().empty() && header_value(headers, "Authorization").empty()) {
        headers["Authorization"] = auth_store_->token();
    }

    HttpRequest request;
    request.method = method;
    request.url = url;
    request.timeout = timeout;
    request.multipart = prepared.multipart;
    request.body = prepared.json_body;
    request.fields = prepared.fields;
    request.files = prepared.files;
    if (options.contains("requestKey") && options["requestKey"].is_string()) {
        request.request_key = options["requestKey"].get<std::string>();
    }
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        request.headers[it.key()] =
            it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
    }

    HttpResponse response;
    try {
        response = transport_->send(request);
    } catch (const ClientResponseError&) {
        throw;
    } catch (const std::exception& ex) {
        throw ClientResponseError(url, 0, json{{"message", ex.what()}}, false, std::current_exception());
    }

    if (response.aborted) {
        throw ClientResponseError(url, 0, json{{"message", "Request aborted"}}, true);
    }
    if (!response.error.empty() && response.status == 0) {
        throw ClientResponseError(url, 0, json{{"message", response.error}});
    }

    json data = parse_response_body(response.body);
    if (response.status >= 400) {
        throw ClientResponseError(url, response.status, data);
    }
    return data;
}

RecordService& Client::collection(const std::string& id_or_name) {
    auto it = record_services_.find(id_or_name);
    if (it == record_services_.end()) {
        it = record_services_
                 .emplace(id_or_name, std::make_unique<RecordService>(*this, id_or_name))
                 .first;
    }
    return *it->second;
}

}  // namespace pocketbase
