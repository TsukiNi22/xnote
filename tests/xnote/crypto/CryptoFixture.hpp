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
##  @file CryptoFixture.hpp

File Description:
##  Test helpers of the crypto: vector files of tests/fixtures/crypto, hex, exception codes
\**************************************************************/

#ifndef CRYPTOFIXTURE_H
    #define CRYPTOFIXTURE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>               // IException, InternalCode, ExternalCode
    #include "xnote/crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include <gtest/gtest.h>                 // ADD_FAILURE, EXPECT_EQ
    #include <filesystem>                    // std::filesystem::path
    #include <fstream>                       // std::ifstream
    #include <cstdint>                       // std::uint8_t
    #include <string>                        // std::string
    #include <vector>                        // std::vector
    #include <map>                           // std::map

namespace tests::crypto { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

using Vector = std::map<std::string, std::string>; // one block "Key = value" of a vector file ("FAIL" alone: key FAIL)

//----------------------------------------------------------------//
/* FUNCTION */

// The call must throw an exception whose code is `code`; its info is returned ("" when nothing was thrown)
template<typename Fn>
std::string expectCode(Fn fn, const utils::exception::ExternalCode code)
{
    try {
        fn();
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(code)) << e.what();
        return e.info();
    }
    ADD_FAILURE() << "no exception";
    return {};
}

inline std::vector<std::uint8_t> hex(const std::string& text)
{
    std::vector<std::uint8_t> bytes;

    for (std::size_t i = 0; i + 1 < text.size(); i += 2)
        bytes.push_back(static_cast<std::uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

inline xnote::crypto::SecureBuffer secret(const std::string& text)
{
    const std::vector<std::uint8_t> bytes = tests::crypto::hex(text);

    return xnote::crypto::SecureBuffer::from(bytes);
}

inline std::vector<std::uint8_t> bytes(const xnote::crypto::SecureBuffer& buffer)
{
    return {buffer.begin(), buffer.end()};
}

// tests/fixtures/crypto/<name>, found from this file (no working directory needed, wine included)
inline std::vector<tests::crypto::Vector> load(const std::string& name)
{
    const std::filesystem::path path = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "fixtures" / "crypto" / name;
    std::ifstream file(path);
    std::vector<tests::crypto::Vector> vectors(1);
    std::string line;

    if (!file) {
        ADD_FAILURE() << "missing fixture " << path.string();
        return {};
    }
    while (std::getline(file, line)) {
        const std::size_t equal = line.find('=');

        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') {
            if (line.empty() && !vectors.back().empty()) vectors.emplace_back();
            continue;
        }
        if (line == "FAIL") vectors.back()["FAIL"] = "1";
        else if (equal != std::string::npos) {
            std::string key = line.substr(0, equal);
            std::string value = line.substr(equal + 1);

            while (!key.empty() && key.back() == ' ') key.pop_back();
            while (!value.empty() && value.front() == ' ') value.erase(0, 1);
            while (!value.empty() && value.back() == ' ') value.pop_back();
            vectors.back()[key] = value;
        }
    }
    if (vectors.back().empty()) vectors.pop_back();
    return vectors;
}

} // namespace end
#endif /* CRYPTOFIXTURE_H */
