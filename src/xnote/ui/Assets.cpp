/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file Assets.cpp

File Description:
##  Embedded pack and folder of the web UI, served with their ETag and cache headers
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/server/Router.hpp"
#include "xnote/ui/Assets.hpp"
#include "xnote/ui/Mime.hpp"
#include "xnote/ui/Pack.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <optional>
#include <fstream>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

// Limits of what the folder mode reads: path length and file size
static constexpr std::size_t MAX_PATH_SIZE = 512;
static constexpr std::uintmax_t MAX_FILE_SIZE = 32ull * 1024 * 1024;

// A served path: "/a/b.js", no "..", no hidden name, no "tests" folder, no "{" (router pattern), no ":" or "\" (Windows)
_nodiscard static bool safe_path(const std::string_view path)
{
    if (path.empty() || path.size() > MAX_PATH_SIZE || path.front() != '/') return false;
    if (path.find_first_of(std::string_view("\\:{}\0", 5)) != std::string_view::npos) return false;
    if (path.starts_with("/tests/")) return false; // not packed, not served from a folder either

    std::size_t start = 1;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find('/', start), path.size());
        const std::string_view name = path.substr(start, end - start);

        if (name.empty() || name.front() == '.') return false; // "//", ".", ".." and hidden files
        start = end + 1;
    }
    return true;
}

// Compare the weak or strong tags of an If-None-Match list with the ETag of an asset
_nodiscard static bool etag_matches(std::string_view list, const std::string_view etag)
{
    while (!list.empty()) {
        std::size_t end = std::min(list.find(','), list.size());
        std::string_view tag = list.substr(0, end);

        tag.remove_prefix(std::min(tag.find_first_not_of(" \t"), tag.size()));
        tag.remove_suffix(tag.size() - std::min(tag.find_last_not_of(" \t") + 1, tag.size()));
        if (tag == "*") return true;
        if (tag.starts_with("W/")) tag.remove_prefix(2); // the tag of a GET compares weakly
        if (tag.size() == etag.size() + 2 && tag.front() == '"' && tag.back() == '"' && tag.substr(1, etag.size()) == etag) return true;
        list.remove_prefix(std::min(end + 1, list.size()));
    }
    return false;
}

// Embedded pack: bisection on the sorted index
_nodiscard static std::optional<xnote::ui::Asset> find_packed(const std::string_view path)
{
    const xnote::ui::PackEntry* end = xnote::ui::pack_entries + xnote::ui::pack_count;
    const xnote::ui::PackEntry* it = std::lower_bound(xnote::ui::pack_entries, end, path, [](const xnote::ui::PackEntry& entry, const std::string_view value) {return std::string_view(entry.path) < value;});

    if (it == end || std::string_view(it->path) != path) return std::nullopt;
    return xnote::ui::Asset{it->mime, it->etag, std::string(reinterpret_cast<const char*>(xnote_ui_pack) + it->offset, it->size), true};
}

// Folder (--web-dir): read at each request, a symbolic link out of the folder is refused
_nodiscard static std::optional<xnote::ui::Asset> find_in_folder(const std::filesystem::path& root, const std::string_view path)
{
    std::error_code ec;
    const std::filesystem::path file = std::filesystem::canonical(root / std::string(path.substr(1)), ec);

    if (ec || file.lexically_relative(root).native().starts_with(std::filesystem::path("..").native())) return std::nullopt; // out of the folder
    if (!std::filesystem::is_regular_file(file, ec)) return std::nullopt;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec || size > MAX_FILE_SIZE) return std::nullopt;

    std::ifstream stream(file, std::ios::binary);
    xnote::ui::Asset asset{std::string(xnote::ui::mime_of(path)), "", std::string(size, '\0'), false};
    if (!stream.read(asset.body.data(), static_cast<std::streamsize>(size))) return std::nullopt;
    return asset;
}

void xnote::ui::Assets::setWebDir(const std::filesystem::path& folder)
{
    std::error_code ec;
    const std::filesystem::path root = std::filesystem::canonical(folder, ec);

    if (ec || !std::filesystem::is_regular_file(root / "index.html", ec)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::UiWebDirInvalid, folder.string());
    this->_webDir = root;
}

std::optional<xnote::ui::Asset> xnote::ui::Assets::find(const std::string_view path) const
{
    const std::string_view wanted = (path == "/" ? std::string_view("/index.html") : path);

    if (!safe_path(wanted)) return std::nullopt;
    if (this->_webDir.has_value()) return find_in_folder(*this->_webDir, wanted);
    return find_packed(wanted);
}

std::vector<std::string> xnote::ui::Assets::paths(void) const
{
    std::vector<std::string> list;

    if (!this->_webDir.has_value()) {
        for (std::size_t i = 0; i < xnote::ui::pack_count; ++i)
            list.emplace_back(xnote::ui::pack_entries[i].path);
        return list;
    }
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(*this->_webDir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string path = "/" + it->path().lexically_relative(*this->_webDir).generic_string();
        if (safe_path(path)) list.push_back(path);
    }
    std::sort(list.begin(), list.end());
    return list;
}

xnote::server::Response xnote::ui::Assets::serve(const xnote::server::Request& request) const
{
    xnote::server::Response response;

    if (request.method != xnote::server::Method::Get) {
        response.status = 405;
        response.contentType = "text/plain; charset=utf-8";
        response.headers["Allow"] = "GET";
        response.body = "Method not allowed";
        return response;
    }
    std::optional<xnote::ui::Asset> asset = this->find(request.path);
    if (!asset.has_value()) {
        response.status = 404;
        response.contentType = "text/plain; charset=utf-8";
        response.body = "Not found";
        return response;
    }

    // Names are not hashed: the browser asks again at each load (no-cache), the ETag makes the answer a 304.
    // A sensitive session keeps nothing in the browser cache (ARCHITECTURE section 6, "no-store"): no ETag, no 304
    const bool keep = !asset->etag.empty() && !this->noStore();

    response.contentType = asset->mime;
    response.headers["X-Content-Type-Options"] = "nosniff";
    response.headers["Cache-Control"] = (keep ? "no-cache" : "no-store"); // a folder is for development: never kept
    if (asset->gzip) {
        response.headers["Content-Encoding"] = "gzip";
        response.headers["Vary"] = "Accept-Encoding";
    }
    if (keep) response.headers["ETag"] = "\"" + asset->etag + "\"";

    auto none_match = request.headers.find("if-none-match");
    if (keep && none_match != request.headers.end() && etag_matches(none_match->second, asset->etag)) {
        response.status = 304;
        response.headers.erase("Content-Encoding"); // no body to describe
        return response;
    }
    response.body = std::move(asset->body);
    return response;
}

void xnote::ui::Assets::mount(xnote::server::Router& router) const
{
    const xnote::server::Handler handler = [this](const xnote::server::Request& request) {return this->serve(request);};

    router.add(xnote::server::Method::Get, "/", handler);
    for (const std::string& path: this->paths())
        router.add(xnote::server::Method::Get, path, handler);
}
