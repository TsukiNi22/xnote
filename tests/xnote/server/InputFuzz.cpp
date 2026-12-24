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
##  @file InputFuzz.cpp

File Description:
##  Mutated input of the network side: addresses, base64 and sealed frames of a paired device
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/e2e/Envelope.hpp"
#include "xnote/net/Url.hpp"
#include "tools/Mutate.hpp"
#include <gtest/gtest.h>
#include <random>
#include <string>
#include <vector>

namespace e2e = xnote::server::e2e;

namespace {

constexpr std::size_t ROUNDS = 20000;

} // namespace

TEST(InputFuzz, AddressesAreParsedOrRefused) {
    static const std::vector<std::string> SEEDS = {
        "https://user@host.example:8080/a/b?c=d&utm_source=e#f",
        "http://[2001:db8::1]:65535/%2e%2e/x",
        "http://192.0.2.1"
    };
    std::mt19937 random(1);

    for (std::size_t round = 0; round < ROUNDS; round++) {
        const std::string input = tests::tools::mutate(SEEDS[round % SEEDS.size()], random);
        const std::optional<xnote::net::Url> url = xnote::net::parseUrl(input);

        if (!url)
            continue;
        EXPECT_TRUE(url->scheme == "http" || url->scheme == "https") << input;
        EXPECT_FALSE(url->host.empty()) << input;
        (void)xnote::net::isLocalHost(url->host);
        (void)xnote::net::textOf(*url);
    }
}

TEST(InputFuzz, AChangedFrameNeverOpens) {
    const std::vector<std::uint8_t> key(e2e::KEY_SIZE, 7);
    const std::string sealed = e2e::seal(key, "request", "fake body of a request");
    std::mt19937 random(2);

    for (std::size_t round = 0; round < ROUNDS; round++) {
        const std::string input = tests::tools::mutate(sealed, random);

        if (input != sealed) {
            EXPECT_FALSE(e2e::open(key, "request", input).has_value());
        }
        (void)e2e::from_base64(tests::tools::mutate("ZmFrZSBib2R5IG9mIGEgcmVxdWVzdA==", random));
    }
}
