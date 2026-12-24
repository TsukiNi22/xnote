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
##  Addresses of the interfaces (GetAdaptersAddresses)
\**************************************************************/

#include <winsock2.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#include <ws2tcpip.h>
#include <iphlpapi.h>
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/server/e2e/Interfaces.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

std::vector<std::string> xnote::server::e2e::local_addresses(const xnote::server::e2e::Reach reach)
{
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    std::vector<std::string> out;
    std::vector<std::byte> buffer(16 << 10);
    ULONG size = static_cast<ULONG>(buffer.size());
    ULONG status = GetAdaptersAddresses(AF_INET, flags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);

    if (status == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        status = GetAdaptersAddresses(AF_INET, flags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
    }
    if (status != NO_ERROR) return out;
    for (const IP_ADAPTER_ADDRESSES* adapter = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(buffer.data()); adapter != nullptr; adapter = adapter->Next) {
        if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (const IP_ADAPTER_UNICAST_ADDRESS* entry = adapter->FirstUnicastAddress; entry != nullptr; entry = entry->Next) {
            const sockaddr_in* address = reinterpret_cast<const sockaddr_in*>(entry->Address.lpSockaddr); // xstyle: ignore LU-SOCKET (address listing, no socket)
            char text[INET_ADDRSTRLEN] = {};

            if (!xnote::server::e2e::in_reach(reach, ntohl(address->sin_addr.s_addr))) continue;
            if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text)) != nullptr) out.emplace_back(text);
        }
    }
    return out;
}
