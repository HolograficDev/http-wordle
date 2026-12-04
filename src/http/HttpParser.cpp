#include "HttpParser.h"

#include <cstdlib>

namespace wordle::http {

namespace {

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return s.substr(b, e - b);
}

void parseQuery(const std::string& q, std::map<std::string, std::string>& out) {
    size_t pos = 0;
    while (pos <= q.size()) {
        size_t amp = q.find('&', pos);
        if (amp == std::string::npos) amp = q.size();
        const std::string pair = q.substr(pos, amp - pos);
        if (!pair.empty()) {
            const size_t eq = pair.find('=');
            if (eq == std::string::npos) out[urlDecode(pair)] = "";
            else out[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
        }
        pos = amp + 1;
    }
}

} // namespace

HttpParser::State HttpParser::fail(int status, const std::string& message) {
    errorStatus_ = status;
    errorMessage_ = message;
    state_ = State::Error;
    return state_;
}

HttpParser::State HttpParser::feed(const char* data, size_t len) {
    if (state_ == State::Error) return state_;
    buffer_.append(data, len);
    return poll();
}

bool HttpParser::parseHead(const std::string& head) {
    size_t lineEnd = head.find("\r\n");
    const std::string requestLine = head.substr(0, lineEnd);

    // Строка запроса: METHOD SP TARGET SP VERSION
    const size_t sp1 = requestLine.find(' ');
    const size_t sp2 = sp1 == std::string::npos ? std::string::npos : requestLine.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) {
        fail(400, "malformed request line");
        return false;
    }
    request_.method = requestLine.substr(0, sp1);
    request_.target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);
    request_.version = requestLine.substr(sp2 + 1);

    if (request_.method.empty() || request_.target.empty() || request_.target[0] != '/') {
        fail(400, "malformed request target");
        return false;
    }
    if (request_.version != "HTTP/1.1" && request_.version != "HTTP/1.0") {
        fail(400, "unsupported HTTP version");
        return false;
    }

    const size_t qm = request_.target.find('?');
    request_.path = urlDecode(request_.target.substr(0, qm), false);
    if (qm != std::string::npos) parseQuery(request_.target.substr(qm + 1), request_.query);

    // Заголовки
    size_t pos = lineEnd == std::string::npos ? head.size() : lineEnd + 2;
    size_t count = 0;
    while (pos < head.size()) {
        size_t end = head.find("\r\n", pos);
        if (end == std::string::npos) end = head.size();
        const std::string line = head.substr(pos, end - pos);
        pos = end + 2;
        if (line.empty()) continue;
        if (++count > limits_.maxHeaderCount) {
            fail(431, "too many headers");
            return false;
        }
        const size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) {
            fail(400, "malformed header");
            return false;
        }
        request_.headers[toLowerAscii(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
    }

    if (request_.header("transfer-encoding")) {
        fail(501, "Transfer-Encoding is not supported, use Content-Length");
        return false;
    }
    contentLength_ = 0;
    if (const std::string* cl = request_.header("content-length")) {
        if (cl->empty() || cl->find_first_not_of("0123456789") != std::string::npos || cl->size() > 12) {
            fail(400, "invalid Content-Length");
            return false;
        }
        contentLength_ = static_cast<size_t>(std::strtoull(cl->c_str(), nullptr, 10));
        if (contentLength_ > limits_.maxBodyBytes) {
            fail(413, "request body is too large");
            return false;
        }
    }
    return true;
}

HttpParser::State HttpParser::poll() {
    if (state_ == State::Error) return state_;
    if (state_ == State::Complete) return state_;

    if (!headParsed_) {
        const size_t headEnd = buffer_.find("\r\n\r\n");
        if (headEnd == std::string::npos) {
            if (buffer_.size() > limits_.maxHeaderBytes) return fail(431, "headers are too large");
            return State::NeedMore;
        }
        if (headEnd > limits_.maxHeaderBytes) return fail(431, "headers are too large");
        if (!parseHead(buffer_.substr(0, headEnd))) return State::Error;
        bodyStart_ = headEnd + 4;
        headParsed_ = true;
    }

    if (buffer_.size() < bodyStart_ + contentLength_) return State::NeedMore;
    request_.body = buffer_.substr(bodyStart_, contentLength_);
    state_ = State::Complete;
    return state_;
}

HttpRequest HttpParser::takeRequest() {
    HttpRequest r = std::move(request_);
    buffer_.erase(0, bodyStart_ + contentLength_);
    request_ = HttpRequest();
    headParsed_ = false;
    bodyStart_ = 0;
    contentLength_ = 0;
    state_ = State::NeedMore;
    return r;
}

} // namespace wordle::http
