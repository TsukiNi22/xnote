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
##  @file App-init.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#define _Arguments
#define _Verbose
#include <utils/utils.hpp>
#include "xnote/core/app/App.hpp"
#include <x/app/cli/completion.hpp>
#include <system_error>
#include <filesystem>
#include <optional>
#include <charconv>
#include <cstdint>
#include <string>

// Level of --verbose
_nodiscard static std::optional<std::string> verboseParsingHook(const std::string& option)
{
    if (option == "none" || option == "basic" || option == "advanced" || option == "debug") return std::nullopt;
    return "Invalid verbose level, should be (none|basic|advanced|debug), but got: " + option;
}

// Port of --port: 0 (random) to 65535, digits only
_nodiscard static std::optional<std::string> portParsingHook(const std::string& option)
{
    const char* end = option.data() + option.size();
    std::uint32_t port = 0;
    std::from_chars_result res = std::from_chars(option.data(), end, port);

    if (option.empty() || res.ec != std::errc() || res.ptr != end || port > 65535)
        return "Invalid port, should be 0 (random) to 65535, but got: " + option;
    return std::nullopt;
}

// Seconds of --heartbeat-ttl: 2 to 600, digits only
_nodiscard static std::optional<std::string> heartbeatParsingHook(const std::string& option)
{
    const char* end = option.data() + option.size();
    std::uint32_t seconds = 0;
    std::from_chars_result res = std::from_chars(option.data(), end, seconds);

    if (option.empty() || res.ec != std::errc() || res.ptr != end || seconds < 2 || seconds > 600)
        return "Invalid heartbeat TTL, should be 2 to 600 seconds, but got: " + option;
    return std::nullopt;
}

// Backend of --window: auto, webview, app, browser or none
_nodiscard static std::optional<std::string> windowParsingHook(const std::string& option)
{
    if (option == "auto" || option == "webview" || option == "app" || option == "browser" || option == "none") return std::nullopt;
    return "Invalid window, should be (auto|webview|app|browser|none), but got: " + option;
}

// Install folder of --bases-dir: any word that is not a flag (created when the first base is made in it)
_nodiscard static std::optional<std::string> basesDirParsingHook(const std::string& option)
{
    if (option.empty() || option.starts_with('-')) return "Invalid install folder: " + option;
    return std::nullopt;
}

// Address of --bind: an IPv4 literal (checked whole when the listener starts)
_nodiscard static std::optional<std::string> bindParsingHook(const std::string& option)
{
    if (option.empty() || option.find_first_not_of("0123456789.") != std::string::npos) return "Invalid address, an IPv4 address is expected, but got: " + option;
    return std::nullopt;
}

// Base folder: any word that is not a flag nor the serve command, resolved when the base opens
_nodiscard static std::optional<std::string> baseParsingHook(const std::string& option)
{
    if (option.empty() || option.starts_with('-')) return "Invalid base folder: " + option;
    if (option == "serve") return "serve is the server command, a base folder with this name is given as ./serve";
    return std::nullopt;
}

// Shell of --completion: bash, zsh or fish
_nodiscard static std::optional<std::string> completionParsingHook(const std::string& option)
{
    if (x::app::shell_named(option).has_value()) return std::nullopt;
    return "Invalid shell, should be (bash|zsh|fish), but got: " + option;
}

// The options, the flags and the two usages of the command line
static void declare_arguments(utils::arguments::ArgParser& parser)
{
    // Setup the options: the serve command and the base folder
    parser.setOption("serve", "serve", "Run the local server only, without a window");
    parser.setOption("base", "base", baseParsingHook, "Base folder to open (default: the bases next to the binary)");

    // Setup the flags
    parser.setFlag("tty", {"", "", "tty", ""}, {}, "Terminal UI instead of a window");
    parser.setFlag("no-window", {"", "", "no-window", ""}, {}, "Print the address instead of opening a window");
    parser.setFlag("window", {"", "", "window", ""}, {{"backend", true, windowParsingHook}}, "Window backend auto|webview|app|browser|none (default: auto)");
    parser.setFlag("port", {"p", "", "port", ""}, {{"port", true, portParsingHook}}, "Port of the local server (default: 0 = random)");
    parser.setFlag("lan", {"", "", "lan", ""}, {}, "serve: also listen on the private network address, for paired devices");
    parser.setFlag("tailscale", {"", "", "tailscale", ""}, {}, "serve: also listen on the Tailscale address, for paired devices");
    parser.setFlag("bind", {"", "", "bind", ""}, {{"address", true, bindParsingHook}}, "serve: also listen on this IPv4 address, for paired devices (discouraged)");
    parser.setFlag("web-dir", {"", "", "web-dir", ""}, {{"folder", true, utils::arguments::defaultDirectoryParsingHook}}, "Serve the UI from this folder instead of the embedded one");
    parser.setFlag("bases-dir", {"", "", "bases-dir", ""}, {{"folder", true, basesDirParsingHook}}, "Install folder of the picker (default: bases next to the binary, else the user data folder)");
    parser.setFlag("heartbeat-ttl", {"", "", "heartbeat-ttl", ""}, {{"seconds", true, heartbeatParsingHook}}, "Seconds without a page heartbeat before a sensitive base is wiped (default: 20)");
    parser.setFlag("demo", {"", "", "demo", ""}, {}, "Open a generated base of fake data");
    parser.setFlag("licenses", {"", "", "licenses", ""}, {}, "Print the third-party code and its licenses");
    parser.setFlag("version", {"", "", "version", ""}, {}, "Print the version");
    parser.setFlag("completion", {"", "", "completion", ""}, {{"shell", true, completionParsingHook}}, "Print the completion script of bash|zsh|fish");
    parser.setFlag("verbose", {"v", "", "verbose", ""}, {{"level", true, verboseParsingHook}}, "Set the verbose level none|basic|advanced|debug (default: basic)");

    // Setup the usages: the app (window, browser or terminal) and the server only
    parser.setUsage("app",
        "app",
        false,
        {
            {"base", false},
            {"tty", false},
            {"no-window", false},
            {"window", false},
            {"port", false},
            {"web-dir", false},
            {"bases-dir", false},
            {"heartbeat-ttl", false},
            {"demo", false},
            {"licenses", false},
            {"version", false},
            {"completion", false},
            {"verbose", false},
        },
        "xnote [base]: open a base in a window, the browser or the terminal"
    );
    parser.setUsage("serve",
        "serve",
        false,
        {
            {"serve", true},
            {"base", false},
            {"port", false},
            {"lan", false},
            {"tailscale", false},
            {"bind", false},
            {"web-dir", false},
            {"bases-dir", false},
            {"heartbeat-ttl", false},
            {"demo", false},
            {"verbose", false},
        },
        "xnote serve [base]: run the local server only, --lan or --tailscale to reach it from a paired device"
    );
}

// One argument of the matched usage into the options of the run
static void read_argument(xnote::core::Options& options, const std::string& id, const std::string& value)
{
    if (id == "base")           options.base = std::filesystem::path(value);
    else if (id == "tty")       options.role = xnote::core::Role::Tty;
    else if (id == "no-window") options.noWindow = true;
    else if (id == "window")    options.windowChoice = value;
    else if (id == "port")      options.port = static_cast<std::uint16_t>(std::stoul(value));
    else if (id == "lan")       options.reach = "lan";
    else if (id == "tailscale") options.reach = "tailscale";
    else if (id == "bind") {
        options.reach = "other";
        options.bind = value;
    } else if (id == "web-dir")   options.webDir = std::filesystem::path(value);
    else if (id == "bases-dir") options.basesDir = std::filesystem::path(value);
    else if (id == "heartbeat-ttl") options.heartbeatTtl = static_cast<std::uint32_t>(std::stoul(value));
    else if (id == "demo")      options.demo = true;
    else if (id == "licenses")  options.licenses = true;
    else if (id == "version")   options.version = true;
    else if (id == "completion") options.completion = value;
    else if (id == "verbose") {
        if      (value == "none")     set_verbose(None)
        else if (value == "basic")    set_verbose(Basic)
        else if (value == "advanced") set_verbose(Advanced)
        else if (value == "debug")    set_verbose(Debug)
    }
}

void xnote::core::App::init(const int argc, const char* const argv[])
{
    utils::arguments::ArgParser parser = utils::arguments::ArgParser("xnote", "Notebook, Profiler and Vault in one local app");

    declare_arguments(parser);

    // Only one usage can match: serve is never a base folder
    utils::arguments::ParsedUsages usages = parser.parse(argc, argv);
    if (usages.empty()) _unlikely throw utils::exception::ErrorException(utils::exception::InternalCode::NoCompliantUsage);
    const utils::arguments::ParsedUsage& usage = usages.front();

    // Extract settings
    if (usage.id == "serve") this->_options.role = xnote::core::Role::Serve;
    for (const auto &[id, _, options]: usage.arguments) {
        read_argument(this->_options, id, options.empty() ? "" : options.front());
    }
    if (!this->_options.completion.empty()) { // the script is built from the declared flags: only the parser has them
        const x::app::Completion completion = {"xnote", {"serve"}, {{"window", {"auto", "webview", "app", "browser", "none"}}, {"verbose", {"none", "basic", "advanced", "debug"}}}};

        this->_options.completion = x::app::completion_script(*x::app::shell_named(this->_options.completion), parser, completion);
    }

    // The demo base is generated: no base folder with it
    if (this->_options.demo && this->_options.base.has_value()) _unlikely
        throw utils::exception::ErrorException(utils::exception::InternalCode::InvalidArgument, "--demo opens its own base, without a base folder: " + this->_options.base->string());
    onDebugVerbose("App setup!");
}
