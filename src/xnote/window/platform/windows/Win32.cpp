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
##  @file Win32.cpp

File Description:
##  Windows helpers of the window module: command line, origin rule, Edge and WebView2 lookup, console close hook
\**************************************************************/

#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#include <objbase.h> // CoTaskMemFree

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Win32.hpp"
#include <string_view>
#include <type_traits>
#include <filesystem>
#include <algorithm>
#include <optional>
#include <utility>
#include <cstdlib>
#include <string>
#include <vector>
#include <mutex>

namespace {
struct Origin {
    std::string scheme;
    std::string host;
    int port = 0;
};

_nodiscard std::string lower(std::string_view text)
{
    std::string result(text);

    for (char& c: result)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return result;
}

// scheme://host[:port] of an http(s) address, nothing else accepted (no user info, no port out of 1..65535)
_nodiscard std::optional<Origin> parse_origin(std::string_view address)
{
    Origin origin;

    if (address.size() > 4096) return std::nullopt;
    if (address.starts_with("http://")) {origin.scheme = "http"; address.remove_prefix(7); origin.port = 80;}
    else if (address.starts_with("https://")) {origin.scheme = "https"; address.remove_prefix(8); origin.port = 443;}
    else return std::nullopt;

    const std::size_t end = address.find_first_of("/?#");
    std::string_view authority = address.substr(0, end);

    if (authority.empty() || authority.find('@') != std::string_view::npos) return std::nullopt;

    std::string_view host = authority;
    std::string_view port;

    if (authority.front() == '[') { // [::1]:8080
        const std::size_t close = authority.find(']');

        if (close == std::string_view::npos) return std::nullopt;
        host = authority.substr(0, close + 1);
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != ':') return std::nullopt;
            port = authority.substr(close + 2);
            if (port.empty()) return std::nullopt;
        }
    } else {
        const std::size_t colon = authority.rfind(':');

        if (colon != std::string_view::npos) {
            host = authority.substr(0, colon);
            port = authority.substr(colon + 1);
            if (port.empty()) return std::nullopt;
        }
    }
    if (host.empty()) return std::nullopt;
    origin.host = lower(host);
    if (!port.empty()) {
        int value = 0;

        for (const char c: port) {
            if (c < '0' || c > '9') return std::nullopt;
            value = value * 10 + (c - '0');
            if (value > 65535) return std::nullopt;
        }
        if (value == 0) return std::nullopt;
        origin.port = value;
    }
    return origin;
}

_nodiscard std::filesystem::path env_path(const wchar_t* name)
{
    std::wstring buffer(32768, L'\0');
    const DWORD size = GetEnvironmentVariableW(name, buffer.data(), static_cast<DWORD>(buffer.size()));

    if (size == 0 || size >= buffer.size()) return {};
    buffer.resize(size);
    return std::filesystem::path(buffer);
}

// The default value of App Paths\msedge.exe in one hive
_nodiscard std::filesystem::path registry_path(HKEY hive)
{
    wchar_t buffer[MAX_PATH * 2] = {};
    DWORD size = sizeof(buffer) - sizeof(wchar_t);

    if (RegGetValueW(hive, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\msedge.exe", nullptr, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) return {};
    return std::filesystem::path(std::wstring(buffer));
}

std::mutex console_lock;
std::function<void()> console_callback;
bool console_set = false;

BOOL WINAPI console_handler(DWORD event)
{
    if (event != CTRL_CLOSE_EVENT && event != CTRL_LOGOFF_EVENT && event != CTRL_SHUTDOWN_EVENT) return FALSE;

    std::function<void()> callback;

    {
        const std::lock_guard<std::mutex> guard(console_lock);
        callback = console_callback;
    }
    if (!callback) return FALSE;
    (void)callback();
    return TRUE;
}

HMODULE loader_module(void)
{
    static HMODULE module = []() -> HMODULE {
        const std::filesystem::path path = xnote::window::executable_folder() / L"WebView2Loader.dll";

        std::error_code error;

        if (!std::filesystem::is_regular_file(path, error)) return nullptr;
        return LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    }();

    return module;
}
}

std::string xnote::window::quote_argument(const std::string& argument)
{
    if (!argument.empty() && argument.find_first_of(" \t\n\v\"") == std::string::npos) return argument;

    std::string result = "\"";
    std::size_t backslashes = 0;

    for (const char c: argument) {
        if (c == '\\') {
            backslashes++;
            continue;
        }
        if (c == '"') result.append(backslashes * 2 + 1, '\\'); // the backslashes before a quote are doubled, then the quote is escaped
        else result.append(backslashes, '\\');
        backslashes = 0;
        result.push_back(c);
    }
    result.append(backslashes * 2, '\\'); // before the closing quote
    result.push_back('"');
    return result;
}

std::wstring xnote::window::command_line(const std::vector<std::string>& argv)
{
    std::string line;

    for (std::size_t i = 0; i < argv.size(); i++) {
        if (i != 0) line.push_back(' ');
        line += xnote::window::quote_argument(argv[i]); // xstyle: ignore LU-ARGS (raw arguments of the platform entry, no parser needed)
    }
    return xnote::window::widen(line);
}

std::wstring xnote::window::widen(const std::string_view text)
{
    if (text.empty()) return {};

    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);

    if (size <= 0) return {};

    std::wstring result(static_cast<std::size_t>(size), L'\0');

    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

bool xnote::window::same_origin(const std::string_view allowed, const std::string_view address) noexcept
{
    try {
        const std::optional<Origin> first = parse_origin(allowed);
        const std::optional<Origin> second = parse_origin(address);

        if (!first || !second) return false;
        return first->scheme == second->scheme && first->host == second->host && first->port == second->port;
    } catch (...) {
        return false;
    }
}

std::filesystem::path xnote::window::first_existing(const std::vector<std::filesystem::path>& paths)
{
    for (const std::filesystem::path& path: paths) {
        std::error_code error;

        if (!path.empty() && std::filesystem::is_regular_file(path, error)) return path;
    }
    return {};
}

std::vector<std::filesystem::path> xnote::window::edge_candidates(void)
{
    std::vector<std::filesystem::path> paths;
    const std::filesystem::path suffix = std::filesystem::path(L"Microsoft") / L"Edge" / L"Application" / L"msedge.exe";

    paths.push_back(registry_path(HKEY_LOCAL_MACHINE));
    paths.push_back(registry_path(HKEY_CURRENT_USER));
    for (const wchar_t* name: {L"ProgramFiles(x86)", L"ProgramFiles"}) {
        const std::filesystem::path root = env_path(name);

        if (!root.empty()) paths.push_back(root / suffix);
    }
    return paths;
}

std::filesystem::path xnote::window::edge_executable(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return xnote::window::first_existing(xnote::window::edge_candidates());
}

std::filesystem::path xnote::window::executable_folder(void)
{
    std::wstring buffer(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

    if (size == 0 || size >= buffer.size()) return {};
    buffer.resize(size);
    return std::filesystem::path(buffer).parent_path();
}

void* xnote::window::webview2_loader_symbol(const char* name)
{
    HMODULE module = loader_module();

    if (module == nullptr) return nullptr;
    return reinterpret_cast<void*>(GetProcAddress(module, name));
}

bool xnote::window::webview2_available(void)
{
    using VersionFunction = std::add_pointer_t<HRESULT STDAPICALLTYPE(PCWSTR, PWSTR*)>;

    const VersionFunction version = reinterpret_cast<VersionFunction>(xnote::window::webview2_loader_symbol("GetAvailableCoreWebView2BrowserVersionString"));
    PWSTR text = nullptr;

    if (version == nullptr) return false;
    if (version(nullptr, &text) != S_OK || text == nullptr) return false;
    CoTaskMemFree(text);
    return true;
}

bool xnote::window::on_console_close(std::function<void()> callback)
{
    const std::lock_guard<std::mutex> guard(console_lock);
    const bool remove = !callback;

    console_callback = std::move(callback);
    if (remove == !console_set) return true; // already in the wanted state
    if (!SetConsoleCtrlHandler(console_handler, remove ? FALSE : TRUE)) return false;
    console_set = !remove;
    return true;
}
