/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Fixtures.hpp

File Description:
##  Helpers of the transfer and migration tests
\**************************************************************/

#ifndef FIXTURES_H
    #define FIXTURES_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #include "xnote/transfer/Export.hpp" // xnote::transfer::Base
    #include "xnote/api/Support.hpp"     // tests::api::FakeStore, expectCode
    #include <string_view>               // std::string_view
    #include <string>                    // std::string

namespace tests::transfer { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

inline xnote::crypto::SecureBuffer secret(const std::string_view text)
{
    xnote::crypto::SecureBuffer out;

    out.append(xnote::transfer::bytesOf(text));
    return out;
}

inline xnote::transfer::Base base(tests::api::FakeStore& store, const std::string& mode)
{
    return {mode, "Example base", &store, nullptr, false};
}

// A vault with one account, a notebook with two pages (all made up)
inline void fill(tests::api::FakeStore& store, const std::string& mode)
{
    const xnote::storage::Author author{"Ada example", false};

    if (mode == "vault") {
        store.create("entries", "mail", R"({"type":"account","title":"Example mail","fields":[{"key":"user","value":"ada@example.org"},{"key":"password","value":"fake-Passw0rd","secret":true}]})", author);
        return;
    }
    store.create("pages", "tides", R"({"title":"Tide log","body":"**High** water at noon"})", author);
    store.create("pages", "pier", R"({"title":"Pier tasks","body":"Check the ladder"})", author);
}

} // namespace end
#endif /* FIXTURES_H */
