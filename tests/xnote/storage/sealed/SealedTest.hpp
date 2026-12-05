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
##  @file SealedTest.hpp

File Description:
##  Helpers of the sealed base tests: fast Argon2id, fake passphrases, file bytes
\**************************************************************/

#ifndef SEALEDTEST_H
    #define SEALEDTEST_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "xnote/storage/sealed/SealedType.hpp" // xnote::storage::sealed::CreateSpec, DuressAction
    #include "xnote/crypto/SecureBuffer.hpp"       // xnote::crypto::SecureBuffer
    #include "xnote/crypto/CryptoType.hpp"         // xnote::crypto::Argon2Params
    #include <filesystem>                          // std::filesystem::path
    #include <cstdint>                             // std::uint8_t
    #include <cstddef>                             // std::size_t
    #include <fstream>                             // std::ifstream, std::ofstream, std::streamsize
    #include <string>                              // std::string
    #include <vector>                              // std::vector
    #include <span>                                // std::span

namespace tests::sealed { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

inline constexpr xnote::crypto::Argon2Params FAST = {256, 1, 1}; // 256 KiB, t = 1, p = 1: tests only
inline constexpr const char* REAL = "correct horse example";
inline constexpr const char* DURESS = "duress staple example";
inline constexpr const char* WRONG = "wrong battery example";

//----------------------------------------------------------------//
/* FUNCTION */

// A fake passphrase in a SecureBuffer
inline xnote::crypto::SecureBuffer secret(const std::string& text)
{
    return xnote::crypto::SecureBuffer::from(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

// The spec of the tests: profiler, restricted, fake names, fast Argon2id
inline xnote::storage::sealed::CreateSpec spec(const xnote::storage::sealed::DuressAction duress = xnote::storage::sealed::DuressAction::None, const int max_failures = 5)
{
    xnote::storage::sealed::CreateSpec out;

    out.mode = xnote::storage::Mode::Profiler;
    out.level = 3;
    out.name = "Real example";
    out.owner = "Ada example";
    out.alias = "work-example";
    out.displayName = "Work example";
    out.maxFailures = max_failures;
    out.duress = duress;
    out.params = FAST;
    return out;
}

// size bytes of a pattern that depends on seed
inline std::vector<std::uint8_t> pattern(const std::size_t size, const std::uint8_t seed)
{
    std::vector<std::uint8_t> out(size);

    for (std::size_t i = 0; i < size; ++i)
        out[i] = static_cast<std::uint8_t>((i * 31 + seed) ^ (i >> 8));
    return out;
}

inline std::vector<std::uint8_t> load(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    std::vector<std::uint8_t> bytes;

    if (!stream) return bytes;
    bytes.resize(static_cast<std::size_t>(stream.tellg()));
    (void)stream.seekg(0);
    (void)stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); // one call: the file is held for a moment only (a save renames over it)
    return bytes;
}

inline void store(const std::filesystem::path& file, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);

    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

} // namespace end

#endif /* SEALEDTEST_H */
