/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Tools.cpp

File Description:
##  The external tools: arguments, run, output
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>         // utils::exception
#include "xnote/net/Fingerprint.hpp" // xnote::net::sha256Hex
#include "xnote/osint/Tools.hpp"
#include <x/app/process/Command.hpp> // x::app::run_command, CommandOptions
#include <x/app/doctor/Doctor.hpp> // x::app::find_program
#include <system_error>            // std::error_code
#include <algorithm>               // std::find_if, std::replace, std::min
#include <chrono>                  // std::chrono::steady_clock
#include <thread>                  // std::this_thread::sleep_for
#include <random>                  // std::random_device
#include <array>                   // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace osint = xnote::osint;

namespace {
constexpr std::size_t ROWS_MAX = 200;
constexpr std::size_t OUTPUT_MAX = 256 * 1024;

struct Tool {
    std::string_view id;
    std::string_view program;
    std::string_view proxy; // option that takes the proxy, empty when the tool cannot follow one
    std::array<osint::Seed, 2> seeds;
};

constexpr std::array<Tool, 9> TOOLS = {{
    {"sherlock", "sherlock", "--proxy", {osint::Seed::Username, osint::Seed::Username}},
    {"maigret", "maigret", "--proxy", {osint::Seed::Username, osint::Seed::Username}},
    {"holehe", "holehe", "", {osint::Seed::Email, osint::Seed::Email}},
    {"phoneinfoga", "phoneinfoga", "", {osint::Seed::Phone, osint::Seed::Phone}},
    {"theharvester", "theHarvester", "", {osint::Seed::Domain, osint::Seed::Domain}},
    {"amass", "amass", "", {osint::Seed::Domain, osint::Seed::Domain}},
    {"subfinder", "subfinder", "-proxy", {osint::Seed::Domain, osint::Seed::Domain}},
    {"whois", "whois", "", {osint::Seed::Domain, osint::Seed::Ip}},
    {"dig", "dig", "", {osint::Seed::Domain, osint::Seed::Ip}}
}};

const Tool* tool_of(const std::string_view id)
{
    const Tool* found = std::find_if(TOOLS.begin(), TOOLS.end(), [id](const Tool& one) -> bool { return one.id == id; });

    return found == TOOLS.end() ? nullptr : found;
}

// sherlock (python requests) resolves names through the proxy with socks5h only, the others with socks5
std::string proxy_of(const std::string_view tool, const std::string& proxy)
{
    std::string out = proxy;

    if (out.starts_with("socks5h://") && tool != "sherlock") out.replace(0, 10, "socks5://");
    if (out.starts_with("socks5://") && tool == "sherlock") out.replace(0, 9, "socks5h://");
    return out;
}

std::string_view trimmed(std::string_view text)
{
    const std::size_t start = text.find_first_not_of(" \t\r");

    if (start == std::string_view::npos) return "";
    return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}

// "Field: value" of whois and phoneinfoga
void field_row(std::vector<osint::Row>& rows, const std::string_view line)
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> FIELDS = {{
        {"Registrar", "registrar"}, {"Creation Date", "created"}, {"Name Server", "nameserver"}, {"Country", "country"},
        {"netname", "network"}, {"Carrier", "carrier"}
    }};
    const std::size_t colon = line.find(':');

    if (colon == std::string_view::npos) return;
    for (const std::pair<std::string_view, std::string_view>& field: FIELDS) {
        const std::string value(trimmed(line.substr(colon + 1)));

        if (trimmed(line.substr(0, colon)) == field.first && !value.empty()) rows.push_back({std::string(field.second), value});
    }
}

// "name ttl IN type data" of dig
void dig_row(std::vector<osint::Row>& rows, const std::string_view line)
{
    std::string text(line);
    std::replace(text.begin(), text.end(), '\t', ' ');
    const std::size_t at = text.find(" IN ");

    if (at == std::string::npos) return;
    const std::string rest = text.substr(at + 4);
    const std::size_t space = rest.find(' ');

    if (space == std::string::npos) return;
    const std::string type = rest.substr(0, space);
    std::string data(trimmed(std::string_view(rest).substr(space)));

    if (!data.empty() && data.back() == '.') data.pop_back();
    if (type == "A" || type == "AAAA") rows.push_back({"ip", type + " " + data, data});
    else if (type == "MX") rows.push_back({"mx", "MX " + data, data.substr(data.rfind(' ') + 1)});
    else if (type == "NS") rows.push_back({"nameserver", data});
    else if (type == "TXT") rows.push_back({"txt", "TXT " + data});
    else if (type == "PTR") rows.push_back({"hostname", data});
}

void line_rows(std::vector<osint::Row>& rows, const std::string_view id, const std::string_view line, const std::string_view seed)
{
    if (id == "sherlock" || id == "maigret") {
        // "[+] Site: https://..."
        const std::size_t url = line.find(": http");

        if (!line.starts_with("[+] ") || url == std::string_view::npos) return;
        const std::string site(line.substr(4, url - 4));

        rows.push_back({"account", std::string(seed) + " @ " + site, std::string(seed) + " (" + site + ")", std::string(trimmed(line.substr(url + 2)))});
    } else if (id == "holehe") {
        if (line.starts_with("[+] ") && line.find(' ', 4) == std::string_view::npos && line.find('.') != std::string_view::npos)
            rows.push_back({"account", std::string(seed) + " @ " + std::string(line.substr(4))});
    } else if (id == "subfinder" || id == "amass" || id == "theharvester") {
        const bool word = !line.empty() && line.find(' ') == std::string_view::npos && line.find(seed) != std::string_view::npos;
        const std::string value(line.substr(0, line.find(':')));

        if (word && value.find('@') != std::string::npos) rows.push_back({"email", value});
        else if (word && value != seed && value.ends_with("." + std::string(seed))) rows.push_back({"subdomain", value});
    } else if (id == "dig") {
        dig_row(rows, line);
    } else field_row(rows, line);
}

// A folder of its own for the files a tool leaves, removed with all it holds
class Scratch {
    private:
        std::filesystem::path _path;

    public:
        explicit Scratch(const std::filesystem::path& root): _path(root / ("run-" + std::to_string(std::random_device{}())))
        {
            std::error_code failed;

            std::filesystem::create_directories(this->_path, failed);
            if (!failed) std::filesystem::permissions(this->_path, std::filesystem::perms::owner_all, failed);
            if (failed) throw ErrorException(ExternalCode::NetRequestFailed, "no temporary folder for the tool");
        }
        Scratch(const Scratch& other) = delete;
        Scratch(Scratch&& other) = delete;
        Scratch& operator=(const Scratch& other) = delete;
        Scratch& operator=(Scratch&& other) = delete;
        ~Scratch() noexcept
        {
            std::error_code ignored;

            std::filesystem::remove_all(this->_path, ignored);
        }
        inline const std::filesystem::path& path(void) const {return this->_path;};
};
} // namespace

std::vector<std::string> osint::toolArguments(const osint::LookupRequest& request)
{
    const Tool* tool = tool_of(request.tool);
    const std::optional<osint::Seed> type = osint::seedOf(request.seedType);
    const std::string& seed = request.seed;

    if (tool == nullptr) throw ErrorException(ExternalCode::OsintToolMissing, "xnote does not run this tool, copy its command");
    if (!type || (tool->seeds[0] != *type && tool->seeds[1] != *type) || !osint::isValidSeed(*type, seed))
        throw ErrorException(ExternalCode::OsintInvalidSeed);
    // the tool does its own requests: without a proxy option it would leave the route
    if (!request.proxy.empty() && tool->proxy.empty())
        throw ErrorException(ExternalCode::OsintToolMissing, request.tool + " cannot follow Tor or a proxy, direct route only");
    std::vector<std::string> args;

    if (request.tool == "sherlock") args = {"--print-found", "--no-color", "--no-txt", "--timeout", "10", seed};
    else if (request.tool == "maigret") args = {"--timeout", "10", "--no-color", "--no-progressbar", "--no-recursion", seed};
    else if (request.tool == "holehe") args = {"--only-used", "--no-color", seed};
    else if (request.tool == "phoneinfoga") args = {"scan", "-n", seed};
    else if (request.tool == "theharvester") args = {"-d", seed, "-b", "crtsh,duckduckgo"};
    else if (request.tool == "amass") args = {"enum", "-passive", "-d", seed};
    else if (request.tool == "subfinder") args = {"-silent", "-d", seed};
    else if (request.tool == "whois") args = {seed};
    else if (*type == osint::Seed::Ip) args = {"+noall", "+answer", "-x", seed};
    else args = {"+noall", "+answer", seed, "A", seed, "AAAA", seed, "MX", seed, "NS", seed, "TXT"};
    if (!request.proxy.empty()) args.insert(args.begin(), {std::string(tool->proxy), proxy_of(request.tool, request.proxy)});
    return args;
}

std::vector<osint::Row> osint::toolRows(const std::string_view id, const std::string_view output, const std::string_view seed)
{
    std::vector<osint::Row> rows;
    std::size_t start = 0;

    while (start < output.size() && rows.size() < ROWS_MAX) {
        std::size_t end = output.find('\n', start);

        if (end == std::string_view::npos) end = output.size();
        line_rows(rows, id, trimmed(output.substr(start, end - start)), seed);
        start = end + 1;
    }
    return rows;
}

std::vector<osint::ToolStatus> osint::ToolRunner::detect(void) const
{
    std::vector<osint::ToolStatus> found;

    for (const Tool& tool: TOOLS) {
        const std::optional<std::filesystem::path> path = x::app::find_program(std::string(tool.program));

        found.push_back({std::string(tool.id), path ? path->string() : "", !tool.proxy.empty()});
    }
    return found;
}

osint::Answer osint::ToolRunner::run(const osint::LookupRequest& request) const
{
    std::vector<std::string> args = osint::toolArguments(request);
    const std::optional<std::filesystem::path> program = x::app::find_program(std::string(tool_of(request.tool)->program));
    x::app::CommandOptions options;

    if (!program) throw ErrorException(ExternalCode::OsintToolMissing, request.tool + " is not installed");
    options.timeout = std::chrono::minutes(3);
    options.limit = OUTPUT_MAX;
    const Scratch scratch(this->_folder);
    std::string command = program->string();
    #if !defined(_WIN32)
        // env gives the child its folder and its TMPDIR
        args.insert(args.begin(), {"-C", scratch.path().string(), "TMPDIR=" + scratch.path().string(), command});
        command = "env";
    #endif
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + options.timeout;
    x::app::Command child(command, args, options); // killed when this leaves before its end
    std::string output;
    std::string chunk;
    bool open = true;

    // the output can be closed before the end of the program: both are waited for
    while (open || child.running()) {
        if (std::chrono::steady_clock::now() >= deadline) throw ErrorException(ExternalCode::NetRequestFailed, request.tool + " did not end in time");
        if (request.stopped && request.stopped()) throw ErrorException(ExternalCode::NetRequestFailed, request.tool + " was stopped");
        if (open) open = child.read(chunk, std::chrono::milliseconds(100));
        else std::this_thread::sleep_for(std::chrono::milliseconds(2));
        output.append(chunk, 0, std::min(chunk.size(), options.limit - output.size()));
        chunk.clear();
    }
    if (child.wait() != 0 && output.empty()) throw ErrorException(ExternalCode::NetRequestFailed, request.tool + " failed");
    osint::Answer answer{request.tool, request.seedType, request.seed, osint::toolRows(request.tool, output, request.seed), output, ""};

    answer.fingerprint = xnote::net::sha256Hex(answer.raw);
    return answer;
}
