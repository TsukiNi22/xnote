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
##  @file Random.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/Random.hpp"
#include <openssl/rand.h>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <climits>
#include <vector>
#include <span>

/* -------------------------------- random ------------------------------- */

void xnote::crypto::random::fill(const std::span<std::uint8_t> out)
{
    std::size_t done = 0;

    while (done < out.size()) {
        const std::size_t step = std::min<std::size_t>(out.size() - done, INT_MAX);

        if (RAND_bytes(out.data() + done, static_cast<int>(step)) != 1) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoRandom, "RAND_bytes");
        done += step;
    }
}

xnote::crypto::SecureBuffer xnote::crypto::random::secret(const std::size_t size)
{
    xnote::crypto::SecureBuffer bytes(size);

    xnote::crypto::random::fill(bytes.span());
    return bytes;
}

std::vector<std::uint8_t> xnote::crypto::random::bytes(const std::size_t size)
{
    std::vector<std::uint8_t> bytes(size);

    xnote::crypto::random::fill(bytes);
    return bytes;
}

std::uint64_t xnote::crypto::random::uniform(const std::uint64_t bound)
{
    // Values under 2^64 mod bound are drawn again: each result has the same chance
    const std::uint64_t threshold = (0 - bound) % (bound ? bound : 1);
    std::uint64_t value = 0;

    if (bound == 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "uniform bound of 0");
    do {
        xnote::crypto::random::fill(std::span<std::uint8_t>(reinterpret_cast<std::uint8_t*>(&value), sizeof(value)));
    } while (value < threshold);
    return value % bound;
}
