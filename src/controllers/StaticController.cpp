#include "controllers/StaticController.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

#include "utils/Response.hpp"

namespace fs = std::filesystem;

namespace trustbank {
namespace {

const char* mimeFor(const std::string& ext) {
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".txt") return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

std::optional<fs::path> resolve(const fs::path& root, std::string url) {
    if (url.find('\0') != std::string::npos || url.find('\\') != std::string::npos) return std::nullopt;
    if (url.empty() || url[0] != '/') return std::nullopt;
    fs::path rel = fs::path(url.substr(1)).lexically_normal();
    for (const auto& part : rel) {
        if (part == "..") return std::nullopt;
    }
    std::error_code ec;
    fs::path candidate = root / rel;
    if (fs::is_directory(candidate, ec)) candidate /= "index.html";
    candidate = fs::weakly_canonical(candidate, ec);
    if (ec || !fs::is_regular_file(candidate, ec)) return std::nullopt;
    auto r = root.begin();
    auto c = candidate.begin();
    for (; r != root.end(); ++r, ++c) {
        if (c == candidate.end() || *r != *c) return std::nullopt;
    }
    return candidate;
}

}  // namespace

void registerStaticRoutes(crow::SimpleApp& app, const std::string& frontendDir) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(fs::path(frontendDir), ec);

    constexpr auto M_GET = crow::HTTPMethod::GET;
    constexpr auto M_POST = crow::HTTPMethod::POST;
    constexpr auto M_PUT = crow::HTTPMethod::PUT;
    constexpr auto M_PATCH = crow::HTTPMethod::PATCH;
    constexpr auto M_DELETE = crow::HTTPMethod::Delete;
    auto apiNotFound = []() { return response::error(404, "NOT_FOUND", "API endpoint not found."); };
    CROW_ROUTE(app, "/api").methods(M_GET, M_POST, M_PUT, M_PATCH, M_DELETE)(apiNotFound);
    CROW_ROUTE(app, "/api/<path>").methods(M_GET, M_POST, M_PUT, M_PATCH, M_DELETE)([apiNotFound](const std::string&) { return apiNotFound(); });

    // Static files use ordinary routes (not the catch-all): Crow 1.2.0 mis-frames responses that are
    // written into the catch-all's response object once several headers are set (see DECISIONS D-009).
    // Literal API routes registered earlier take priority over these wildcards.
    auto serve = [root](const crow::request& req) {
        if (req.method != crow::HTTPMethod::GET && req.method != crow::HTTPMethod::HEAD) {
            crow::response r(405, "405 Method Not Allowed");
            r.set_header("Content-Type", "text/plain; charset=utf-8");
            return r;
        }
        auto file = resolve(root, req.url);
        if (!file) {
            crow::response r(404, "404 Not Found");
            r.set_header("Content-Type", "text/plain; charset=utf-8");
            response::applySecurityHeaders(r);
            return r;
        }
        std::ifstream in(*file, std::ios::binary);
        crow::response r(200);
        r.set_header("Content-Type", mimeFor(file->extension().string()));
        response::applySecurityHeaders(r);
        r.set_header("Cache-Control", "no-cache");
        if (req.method == crow::HTTPMethod::GET) {
            r.body.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        return r;
    };
    CROW_ROUTE(app, "/").methods(M_GET, crow::HTTPMethod::HEAD, M_POST, M_PUT, M_PATCH, M_DELETE)(serve);
    CROW_ROUTE(app, "/<path>").methods(M_GET, crow::HTTPMethod::HEAD, M_POST, M_PUT, M_PATCH, M_DELETE)(
        [serve](const crow::request& req, const std::string&) { return serve(req); });
}

}  // namespace trustbank
