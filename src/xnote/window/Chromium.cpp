/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Chromium.cpp

File Description:
##  Chromium-like --app window: the arguments, the RAM profile, the child
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Chromium.hpp"
#include "xnote/window/OpenUrl.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <utility>
#include <cstdint>
#include <string>
#include <vector>
#include <random>

#ifdef _WIN32
    #define PATH_SEPARATOR ';'
#else
    #define PATH_SEPARATOR ':'
#endif

std::filesystem::path xnote::window::find_executable(const std::vector<std::string>& names, const std::string_view pathList)
{
    std::vector<std::filesystem::path> folders;
    std::size_t start = 0;

    while (start <= pathList.size()) {
        std::size_t end = pathList.find(PATH_SEPARATOR, start);

        if (end == std::string_view::npos) end = pathList.size();
        if (end > start) folders.emplace_back(std::string(pathList.substr(start, end - start)));
        start = end + 1;
    }
    for (const std::string& name: names) {
        for (const std::filesystem::path& folder: folders) {
            std::error_code error;
            const std::filesystem::path candidate = folder / name;
            const std::filesystem::file_status status = std::filesystem::status(candidate, error);

            if (error || !std::filesystem::is_regular_file(status)) continue;
            #ifndef _WIN32
                if ((status.permissions() & (std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec)) == std::filesystem::perms::none) continue;
            #endif
            return candidate;
        }
    }
    return {};
}

std::vector<std::string> xnote::window::chromium_arguments(const std::filesystem::path& program, const std::string& url, const std::filesystem::path& profile, const xnote::window::WindowOptions& options)
{
    return {
        program.string(),
        "--app=" + url,
        "--user-data-dir=" + profile.string(),
        "--no-first-run",
        "--no-default-browser-check",
        "--disable-extensions",
        "--disable-sync",
        "--disable-background-networking",
        "--disable-breakpad",
        "--disable-component-update",
        "--disable-features=Translate,MediaRouter",
        "--password-store=basic",
        "--disk-cache-size=1",
        "--incognito",
        "--window-size=" + std::to_string(options.width) + "," + std::to_string(options.height),
    };
}

void xnote::window::RamProfile::create(const bool sensitive)
{
    std::lock_guard<std::mutex> lock(this->_mutex);

    if (!this->_path.empty()) return;

    const std::filesystem::path root = xnote::window::profile_root(sensitive);
    std::random_device device;
    std::error_code error;

    // A random name, created exclusively (0700): another user cannot guess or reuse it
    for (int attempt = 0; attempt < 8; attempt++) {
        const std::filesystem::path folder = root / ("xnote-window-" + std::to_string((static_cast<std::uint64_t>(device()) << 32) | device()));

        if (std::filesystem::create_directory(folder, error)) {
            std::filesystem::permissions(folder, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace, error);
            this->_path = folder;
            return;
        }
    }
    throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowProfileFailed, "the profile folder could not be created in " + root.string());
}

void xnote::window::RamProfile::wipe(void) noexcept
{
    std::lock_guard<std::mutex> lock(this->_mutex);
    std::error_code error;

    if (this->_path.empty()) return;
    // Files first, overwritten with zeros (a tmpfs frees the pages, a temp folder may be a disk), then the tree
    for (std::filesystem::recursive_directory_iterator it(this->_path, std::filesystem::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
        std::error_code local;

        if (it->is_symlink(local) || !it->is_regular_file(local)) continue;

        const std::uintmax_t size = it->file_size(local);

        if (local || size == 0) continue;

        std::ofstream file(it->path(), std::ios::binary | std::ios::in | std::ios::out);
        const std::string zeros(4096, '\0');

        for (std::uintmax_t done = 0; file && done < size; done += zeros.size())
            file.write(zeros.data(), static_cast<std::streamsize>(std::min<std::uintmax_t>(zeros.size(), size - done)));
    }
    std::filesystem::remove_all(this->_path, error);
    this->_path.clear();
}

xnote::window::RamProfile::~RamProfile()
{
    this->wipe();
}

void xnote::window::Chromium::open(const std::string& url)
{
    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");
    if (this->_child.running()) return; // already open
    this->_profile.create(this->_options.sensitive);
    try {
        this->_child.start(xnote::window::chromium_arguments(this->_program, url, this->_profile.path(), this->_options));
    } catch (...) {
        this->_profile.wipe();
        throw;
    }
}

void xnote::window::Chromium::wait(void)
{
    this->_child.wait();
    this->_profile.wipe();
}

void xnote::window::Chromium::close(void) noexcept
{
    this->_child.terminate();
    this->_profile.wipe(); // after the child: it no longer writes
}

bool xnote::window::Chromium::focus(void) noexcept
{
    return false;
}

xnote::window::Chromium::Chromium(std::filesystem::path program, xnote::window::WindowOptions options)
: _program{std::move(program)}, _options{std::move(options)}
{
    /* Nothing */
}

xnote::window::Chromium::~Chromium()
{
    this->close();
}
