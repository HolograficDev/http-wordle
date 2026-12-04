#include "HttpMessage.h"

#include <cctype>

namespace wordle::http {

std::string toLowerAscii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string urlDecode(const std::string& s, bool plusAsSpace) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+' && plusAsSpace) {
            out.push_back(' ');
        } else if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) {
            out.push_back(static_cast<char>(hex(s[i + 1]) * 16 + hex(s[i + 2])));
            i += 2;
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

const std::string* HttpRequest::header(const std::string& lowerName) const {
    auto it = headers.find(lowerName);
    return it == headers.end() ? nullptr : &it->second;
}

bool HttpRequest::keepAlive() const {
    const std::string* c = header("connection");
    const std::string v = c ? toLowerAscii(*c) : std::string();
    if (version == "HTTP/1.0") return v == "keep-alive";
    return v != "close";
}

const char* HttpResponse::reasonPhrase(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 415: return "Unsupported Media Type";
        case 422: return "Unprocessable Entity";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 503: return "Service Unavailable";
        default: return "Unknown";
    }
}

HttpResponse HttpResponse::json(int status, const json::Value& value) {
    HttpResponse r;
    r.status = status;
    r.headers["Content-Type"] = "application/json; charset=utf-8";
    r.body = value.dump();
    return r;
}

HttpResponse HttpResponse::error(int status, const std::string& code, const std::string& message) {
    json::Value err = json::Value::object();
    err.set("code", code).set("message", message);
    json::Value root = json::Value::object();
    root.set("error", std::move(err));
    return json(status, root);
}

HttpResponse HttpResponse::noContent() {
    HttpResponse r;
    r.status = 204;
    return r;
}

std::string HttpResponse::serialize(bool keepAlive) const {
    std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reasonPhrase(status) + "\r\n";
    for (const auto& [k, v] : headers) out += k + ": " + v + "\r\n";
    if (status != 204) out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    out += keepAlive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
    out += "\r\n";
    if (status != 204) out += body;
    return out;
}

} // namespace wordle::http
