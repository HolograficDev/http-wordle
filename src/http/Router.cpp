#include "Router.h"

#include <algorithm>
#include <exception>

namespace wordle::http {

void Router::add(const std::string& method, const std::string& pattern, Handler handler) {
    routes_.push_back(Route{method, split(pattern), std::move(handler)});
}

std::vector<std::string> Router::split(const std::string& path) {
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos <= path.size()) {
        size_t slash = path.find('/', pos);
        if (slash == std::string::npos) slash = path.size();
        if (slash > pos) out.push_back(path.substr(pos, slash - pos));
        pos = slash + 1;
    }
    return out;
}

bool Router::match(const Route& route, const std::vector<std::string>& seg,
                   std::map<std::string, std::string>& params) {
    if (route.segments.size() != seg.size()) return false;
    std::map<std::string, std::string> found;
    for (size_t i = 0; i < seg.size(); ++i) {
        const std::string& pat = route.segments[i];
        if (!pat.empty() && pat[0] == ':') found[pat.substr(1)] = seg[i];
        else if (pat != seg[i]) return false;
    }
    params = std::move(found);
    return true;
}

HttpResponse Router::handle(HttpRequest& request) const {
    const std::vector<std::string> seg = split(request.path);
    std::vector<std::string> allowed;

    for (const Route& r : routes_) {
        std::map<std::string, std::string> params;
        if (!match(r, seg, params)) continue;
        if (r.method == request.method) {
            request.params = std::move(params);
            try {
                return r.handler(request);
            } catch (const std::exception& e) {
                return HttpResponse::error(500, "internal_error", e.what());
            } catch (...) {
                return HttpResponse::error(500, "internal_error", "unknown error");
            }
        }
        if (std::find(allowed.begin(), allowed.end(), r.method) == allowed.end()) allowed.push_back(r.method);
    }

    if (allowed.empty()) return HttpResponse::error(404, "not_found", "no such endpoint: " + request.path);

    std::string allow;
    for (const std::string& m : allowed) allow += (allow.empty() ? "" : ", ") + m;
    allow += ", OPTIONS";

    if (request.method == "OPTIONS") {
        HttpResponse r = HttpResponse::noContent();
        r.headers["Allow"] = allow;
        return r;
    }
    HttpResponse r = HttpResponse::error(405, "method_not_allowed",
                                         request.method + " is not allowed for " + request.path);
    r.headers["Allow"] = allow;
    return r;
}

} // namespace wordle::http
