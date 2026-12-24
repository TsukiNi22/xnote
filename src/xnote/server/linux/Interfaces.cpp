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
##  @file Interfaces.cpp

File Description:
##  Addresses of the interfaces (getifaddrs)
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/server/e2e/Interfaces.hpp"
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <string_view>
#include <ifaddrs.h>
#include <net/if.h>
#include <cstdint>
#include <string>
#include <vector>

std::vector<std::string> xnote::server::e2e::local_addresses(const xnote::server::e2e::Reach reach)
{
    std::vector<std::string> out;
    ifaddrs* list = nullptr;

    if (getifaddrs(&list) != 0) return out;
    for (const ifaddrs* entry = list; entry != nullptr; entry = entry->ifa_next) {
        if (entry->ifa_addr == nullptr || entry->ifa_addr->sa_family != AF_INET) continue;
        if (!(entry->ifa_flags & IFF_UP) || (entry->ifa_flags & IFF_LOOPBACK)) continue;

        const std::string_view name = entry->ifa_name;
        const sockaddr_in* address = reinterpret_cast<const sockaddr_in*>(entry->ifa_addr); // xstyle: ignore LU-SOCKET (address listing, no socket)
        char text[INET_ADDRSTRLEN] = {};

        if (name.starts_with("docker") || name.starts_with("podman") || name.starts_with("br-") || name.starts_with("veth") || name.starts_with("virbr")) continue;
        if (!xnote::server::e2e::in_reach(reach, ntohl(address->sin_addr.s_addr))) continue;
        if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text)) != nullptr) out.emplace_back(text);
    }
    freeifaddrs(list);
    return out;
}
