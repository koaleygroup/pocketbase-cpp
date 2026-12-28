#include <pocketbase/http.hpp>

#include <pocketbase/error.hpp>

#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>

#include <httplib.h>

#include "query_encoding.hpp"

namespace pb {
namespace {

struct ParsedUrl {
    std::string scheme_host_port;
    std::string path_query;
};

ParsedUrl parseURL(const std::string& url) {
    ParsedUrl parsed;
    const auto scheme_pos = url.find("://");
    if (scheme_pos == std::string::npos) {
        parsed.scheme_host_port = url;
        parsed.path_query = "/";
        return parsed;
    }
    const auto path_pos = url.find('/', scheme_pos + 3);
    if (path_pos == std::string::npos) {
        parsed.scheme_host_port = url;
        parsed.path_query = "/";
    } else {
        parsed.scheme_host_port = url.substr(0, path_pos);
        parsed.path_query = url.substr(path_pos);
    }
    return parsed;
}

std::string readFileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw ClientResponseError("Failed to open file: " + path);
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string guessContentType(const FileAttachment& file) {
    if (!file.content_type.empty()) {
        return file.content_type;
    }
    const auto& name = file.filename.empty() ? file.path : file.filename;
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos) {
        return "application/octet-stream";
    }
    const auto ext = name.substr(dot + 1);
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif") return "image/gif";
    if (ext == "webp") return "image/webp";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "txt") return "text/plain";
    if (ext == "json") return "application/json";
    if (ext == "pdf") return "application/pdf";
    return "application/octet-stream";
}

}  // namespace

struct HttplibTransport::Impl {
    std::mutex mutex;
    std::unordered_map<std::string, httplib::Client*> clients;
};

HttplibTransport::HttplibTransport() : impl_(std::make_unique<Impl>()) {}

HttplibTransport::~HttplibTransport() = default;

HttpResponse HttplibTransport::send(const HttpRequest& request) {
    HttpResponse response;
    response.url = request.url;

    const auto parsed = parseURL(request.url);
    httplib::Client client(parsed.scheme_host_port);
    detail::configureQueryEncoding(client, parsed.path_query);
    client.set_follow_location(true);
    client.set_connection_timeout(request.timeout);
    client.set_read_timeout(request.timeout);
    client.set_write_timeout(request.timeout);
#ifdef CPPHTTPLIB_OPENSSL_SUPPORT
    client.enable_server_certificate_verification(true);
#endif

    if (!request.request_key.empty()) {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->clients[request.request_key] = &client;
    }

    httplib::Headers headers;
    for (const auto& [key, value] : request.headers) {
        headers.emplace(key, value);
    }

    httplib::Result result;
    const auto method = request.method;
    if (request.multipart) {
        httplib::UploadFormDataItems items;
        for (const auto& [key, value] : request.fields) {
            items.push_back({key, value, "", "text/plain"});
        }
        for (const auto& file : request.files) {
            httplib::UploadFormData item;
            item.name = file.field;
            item.filename = file.filename.empty() ? "file" : file.filename;
            item.content = file.content.empty() && !file.path.empty() ? readFileBytes(file.path) : file.content;
            item.content_type = guessContentType(file);
            items.push_back(std::move(item));
        }
        if (method == "POST") {
            result = client.Post(parsed.path_query, headers, items);
        } else if (method == "PUT") {
            result = client.Put(parsed.path_query, headers, items);
        } else if (method == "PATCH") {
            result = client.Patch(parsed.path_query, headers, items);
        } else {
            result = client.Post(parsed.path_query, headers, items);
        }
    } else if (method == "GET") {
        result = client.Get(parsed.path_query, headers);
    } else if (method == "POST") {
        result = client.Post(parsed.path_query, headers, request.body, "application/json");
    } else if (method == "PUT") {
        result = client.Put(parsed.path_query, headers, request.body, "application/json");
    } else if (method == "PATCH") {
        result = client.Patch(parsed.path_query, headers, request.body, "application/json");
    } else if (method == "DELETE") {
        if (request.body.empty()) {
            result = client.Delete(parsed.path_query, headers);
        } else {
            result = client.Delete(parsed.path_query, headers, request.body, "application/json");
        }
    } else if (method == "HEAD") {
        result = client.Head(parsed.path_query, headers);
    } else {
        result = client.Post(parsed.path_query, headers, request.body, "application/json");
    }

    if (!request.request_key.empty()) {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->clients.erase(request.request_key);
    }

    if (!result) {
        response.status = 0;
        response.error = httplib::to_string(result.error());
        response.aborted = result.error() == httplib::Error::Canceled;
        return response;
    }

    response.status = result->status;
    response.body = result->body;
    for (const auto& header : result->headers) {
        response.headers[header.first] = header.second;
    }
    return response;
}

void HttplibTransport::cancel(const std::string& request_key) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto it = impl_->clients.find(request_key);
    if (it != impl_->clients.end() && it->second != nullptr) {
        it->second->stop();
    }
}

void HttplibTransport::cancelAll() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (auto& [_, client] : impl_->clients) {
        if (client != nullptr) {
            client->stop();
        }
    }
}

std::shared_ptr<HttpTransport> defaultHttpTransport() {
    return std::make_shared<HttplibTransport>();
}

}  // namespace pb
