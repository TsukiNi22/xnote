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
##  @file System.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Encapsulation
#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/guard/System.hpp"
#include <sys/stat.h>
#include <filesystem>
#include <optional>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <chrono>
#include <string>
#include <ctime>

/* ------------------------------- helpers ------------------------------- */

namespace {

// The few sd-bus calls of libsystemd, loaded at run time: no build or package dependency, a system without it has no screen lock trigger
struct SdBus;
struct SdBusError {
    const char* name;
    const char* message;
    int _need_free;
};

using bus_open_fn = int (*)(SdBus** bus);
using bus_unref_fn = SdBus* (*)(SdBus* bus);
using bus_property_fn = int (*)(SdBus* bus, const char* destination, const char* path, const char* interface, const char* member, SdBusError* error, char type, void* value);
using bus_error_free_fn = void (*)(SdBusError* error);

struct Systemd {
    std::unique_ptr<utils::encapsulation::SharedObject> library;
    bus_open_fn open = nullptr;
    bus_unref_fn unref = nullptr;
    bus_property_fn property = nullptr;
    bus_error_free_fn errorFree = nullptr;

    Systemd()
    {
        try {
            this->library = std::make_unique<utils::encapsulation::SharedObject>("libsystemd.so.0");
            this->open = this->library->loadFunction<bus_open_fn>("sd_bus_open_system");
            this->unref = this->library->loadFunction<bus_unref_fn>("sd_bus_unref");
            this->property = this->library->loadFunction<bus_property_fn>("sd_bus_get_property_trivial");
            this->errorFree = this->library->loadFunction<bus_error_free_fn>("sd_bus_error_free");
        } catch (...) { // no libsystemd (musl, a container): the probe answers "unknown"
            this->library.reset();
            this->property = nullptr;
        }
    };
};

const Systemd& systemd(void)
{
    static const Systemd loaded; // loaded once, kept until the end (a dlclose under a live bus would crash)

    return loaded;
}

// One system bus connection per thread (sd-bus objects belong to one thread): the guard thread keeps its own
struct Bus {
    SdBus* bus = nullptr;

    ~Bus()
    {
        if (this->bus != nullptr && systemd().unref != nullptr) systemd().unref(this->bus);
    };
};

std::chrono::nanoseconds read_clock(const clockid_t id)
{
    timespec time{};

    if (clock_gettime(id, &time) != 0) return std::chrono::nanoseconds(0);
    return std::chrono::seconds(time.tv_sec) + std::chrono::nanoseconds(time.tv_nsec);
}

} // namespace

/* ------------------------------- system -------------------------------- */

std::chrono::nanoseconds xnote::guard::system::suspended(void) noexcept
{
    const std::chrono::nanoseconds monotonic = read_clock(CLOCK_MONOTONIC); // read first: the gap can only look smaller, never bigger
    const std::chrono::nanoseconds boot = read_clock(CLOCK_BOOTTIME);

    return boot > monotonic ? boot - monotonic : std::chrono::nanoseconds(0);
}

std::optional<bool> xnote::guard::system::screenLocked(void) noexcept
{
    thread_local Bus connection;
    const Systemd& sd = systemd();
    SdBusError error{nullptr, nullptr, 0};
    int locked = 0;
    int status = 0;

    if (sd.property == nullptr) return std::nullopt;
    if (connection.bus == nullptr && sd.open(&connection.bus) < 0) {
        connection.bus = nullptr;
        return std::nullopt;
    }
    // "auto": the session of this process, or the graphical session of the user when the process has none (a service)
    status = sd.property(connection.bus, "org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session", "LockedHint", &error, 'b', &locked);
    sd.errorFree(&error);
    if (status < 0) { // no logind, no session, or the bus went away: a new connection next time
        sd.unref(connection.bus);
        connection.bus = nullptr;
        return std::nullopt;
    }
    return locked != 0;
}

std::optional<std::uint64_t> xnote::guard::system::device(const std::filesystem::path& folder) noexcept
{
    struct stat info{};

    if (::stat(folder.c_str(), &info) != 0 || !S_ISDIR(info.st_mode)) return std::nullopt;
    return static_cast<std::uint64_t>(info.st_dev);
}
