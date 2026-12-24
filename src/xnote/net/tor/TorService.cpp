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
##  @file TorService.cpp

File Description:
##  The Tor child of xnote
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>              // utils::exception
#include "xnote/net/tor/TorService.hpp"
#include "xnote/net/tor/Embedded.hpp"   // xnote::net::tor::isEmbedded
#include "xnote/net/tor/Control.hpp"    // xnote::net::tor::controlPort, socksPort, progress, ended
#include <x/app/doctor/Doctor.hpp>      // x::app::find_program
#include <x/app/paths/Paths.hpp>        // x::app::executable_path
#include <system_error>                 // std::error_code
#include <fstream>                      // std::ifstream
#include <sstream>                      // std::ostringstream
#include <thread>                       // std::this_thread
#include <chrono>                       // std::chrono
#include <vector>                       // std::vector

#ifdef _WIN32
    #include <process.h>                // _getpid
    #define XNOTE_PID() _getpid()
#else
    #include <unistd.h>                 // getpid
    #define XNOTE_PID() getpid()
#endif

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::net::tor::TorService;
namespace tor = xnote::net::tor;

namespace {
constexpr std::chrono::seconds BOOTSTRAP_MAX{90};
constexpr std::chrono::milliseconds STEP{100};

std::string content(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    std::ostringstream out;

    out << stream.rdbuf();
    return out.str();
}

std::optional<std::string> system_tor(void)
{
    const std::optional<std::filesystem::path> found = x::app::find_program("tor");

    return found ? std::optional<std::string>(found->string()) : std::nullopt;
}
} // namespace

TorService::~TorService()
{
    this->stop_();
}

void TorService::stop_(void)
{
    this->_running = false;
    this->_progress = 0;
    this->_control.reset();
    this->_child.reset(); // killed when still alive
}

std::string TorService::ask_(const std::string& command)
{
    const std::string line = command + "\r\n";
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    std::size_t sent = 0;
    std::string reply;

    while (std::chrono::steady_clock::now() < end) {
        if (sent < line.size()) {
            std::size_t written = 0;

            if (this->_control->write(std::string_view(line).substr(sent), written) == x::net::Io::Gone) break;
            sent += written;
        }
        if (this->_control->read(reply) == x::net::Io::Gone) break;
        const std::optional<bool> done = tor::ended(reply);

        if (done && *done) return reply;
        if (done) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    throw ErrorException(ExternalCode::NetTorUnavailable, "control port");
}

void TorService::start_(void)
{
    const std::filesystem::path port = this->_folder / "control-port";
    const std::filesystem::path cookie = this->_folder / "cookie";
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + BOOTSTRAP_MAX;
    std::error_code error;
    std::vector<std::string> args;
    std::string program;
    std::optional<std::uint16_t> control;
    x::app::CommandOptions options;

    if (tor::isEmbedded()) {
        program = x::app::executable_path().string();
        args.emplace_back("--internal-tor");
    } else if (const std::optional<std::string> found = system_tor(); found) program = *found;
    else throw ErrorException(ExternalCode::NetTorUnavailable, "no Tor in this build nor on the PATH");
    std::filesystem::create_directories(this->_folder, error);
    std::filesystem::permissions(this->_folder, std::filesystem::perms::owner_all, error);
    if (error) throw ErrorException(ExternalCode::NetTorUnavailable, "state folder");
    std::filesystem::remove(port, error);
    for (const std::string& arg: {std::string("--ignore-missing-torrc"), std::string("-f"), (this->_folder / "torrc").string(),
            std::string("--SocksPort"), std::string("127.0.0.1:auto"), std::string("--ControlPort"), std::string("127.0.0.1:auto"),
            std::string("--ControlPortWriteToFile"), port.string(), std::string("--CookieAuthentication"), std::string("1"),
            std::string("--CookieAuthFile"), cookie.string(), std::string("--DataDirectory"), this->_folder.string(),
            std::string("--__OwningControllerProcess"), std::to_string(XNOTE_PID()), std::string("--Log"), std::string("err stderr")})
        args.push_back(arg);
    options.capture = false;
    this->_child.emplace(program, args, options);
    while (!control) {
        if (std::chrono::steady_clock::now() > end || !this->_child->running()) throw ErrorException(ExternalCode::NetTorUnavailable, "start");
        std::this_thread::sleep_for(STEP);
        control = tor::controlPort(content(port));
    }
    this->_control.emplace(x::net::Socket::connect("127.0.0.1", *control, std::chrono::seconds(5)));
    const std::string secret = content(cookie);
    static constexpr std::string_view HEX = "0123456789abcdef";
    std::string hex;

    for (const char c: secret)
        hex += {HEX[static_cast<unsigned char>(c) >> 4], HEX[static_cast<unsigned char>(c) & 15]};
    (void)this->ask_("AUTHENTICATE " + hex);
    (void)this->ask_("TAKEOWNERSHIP");
    while (this->_progress < 100) {
        if (std::chrono::steady_clock::now() > end || !this->_child->running()) throw ErrorException(ExternalCode::NetTorUnavailable, "bootstrap at " + std::to_string(this->_progress) + "%");
        std::this_thread::sleep_for(STEP);
        this->_progress = tor::progress(this->ask_("GETINFO status/bootstrap-phase"));
    }
    const std::optional<std::uint16_t> socks = tor::socksPort(this->ask_("GETINFO net/listeners/socks"));

    if (!socks) throw ErrorException(ExternalCode::NetTorUnavailable, "SOCKS port");
    this->_socks = *socks;
    this->_running = true;
}

std::string TorService::tor(void)
{
    const std::lock_guard<std::mutex> lock(this->_mutex);

    if (!this->_running || !this->_child || !this->_child->running()) {
        this->stop_();
        try {
            this->start_();
        } catch (...) {
            this->stop_(); // a half started Tor is not kept
            throw;
        }
    }
    return "socks5h://127.0.0.1:" + std::to_string(this->_socks);
}

xnote::net::TorStatus TorService::status(void)
{
    xnote::net::TorStatus status;

    if (tor::isEmbedded()) status.source = "embedded";
    else if (system_tor()) status.source = "system";
    status.available = !status.source.empty();
    // Read without the lock: a bootstrap in progress stays visible
    status.running = this->_running;
    status.progress = this->_progress;
    return status;
}
