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
##  @file Entry.cpp

File Description:
##  Tests of an entry: checks, masking, reveal and audit
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/vault/audit/Strength.hpp"
#include "xnote/vault/audit/Audit.hpp"
#include "xnote/vault/entry/Entry.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <algorithm>
#include <string>
#include <vector>

namespace {

namespace entry = xnote::vault::entry;
using utils::exception::ExternalCode;

const std::string ACCOUNT = R"({"type":"account","title":"Example mail","fields":[{"key":"username","value":"otter@example.org"},{"key":"password","value":"fake-Passw0rd-for-tests","secret":true}],)"
    R"("totp":{"secret":"GEZDGNBVGY3TQOJQ","digits":6,"period":30},"notes":"hidden words","noteHidden":true})";

bool has(const std::string& text, const std::string_view part)
{
    return text.find(part) != std::string::npos;
}

std::string text_of(const xnote::crypto::SecureBuffer& buffer)
{
    return std::string(reinterpret_cast<const char*>(buffer.data()), buffer.size());
}

} // namespace

TEST(VaultEntry, applies_to_the_entries_of_a_vault_only)
{
    EXPECT_TRUE(entry::applies("vault", "entries"));
    EXPECT_FALSE(entry::applies("notebook", "entries"));
    EXPECT_FALSE(entry::applies("vault", "pages"));
}

TEST(VaultEntry, redact_keeps_no_secret)
{
    const std::string shown = entry::redact(entry::merge({}, ACCOUNT));

    EXPECT_FALSE(has(shown, "fake-Passw0rd-for-tests"));
    EXPECT_FALSE(has(shown, "GEZDGNBVGY3TQOJQ"));
    EXPECT_FALSE(has(shown, "hidden words"));
    EXPECT_TRUE(has(shown, "otter@example.org"));
    EXPECT_TRUE(has(shown, R"("masked":true)"));
}

TEST(VaultEntry, a_masked_secret_sent_back_is_kept)
{
    const std::string stored = entry::merge({}, ACCOUNT);
    const std::string again = entry::merge(stored, entry::redact(stored));

    EXPECT_EQ(text_of(entry::reveal(again, "password")), "fake-Passw0rd-for-tests");
    EXPECT_EQ(text_of(entry::reveal(again, "totp")), "GEZDGNBVGY3TQOJQ");
    EXPECT_EQ(text_of(entry::reveal(again, "notes")), "hidden words");
}

TEST(VaultEntry, refuses_a_bad_entry_without_its_values)
{
    for (const std::string& bad : {std::string("[]"), std::string(R"({"type":"nope","title":"x"})"), std::string(R"({"type":"account","title":""})"),
            std::string(R"({"type":"account","title":"x","expires":"tomorrow"})"), std::string(R"({"type":"account","title":"x","totp":{"secret":"!!"}})"),
            std::string(R"({"type":"account","title":"x","fields":[{"key":"a","value":"1"},{"key":"a","value":"2"}]})")})
        tests::api::expectCode([&bad] {(void)entry::merge({}, bad);}, ExternalCode::VaultInvalidEntry);
    tests::api::expectCode([] {(void)entry::reveal(ACCOUNT, "missing");}, ExternalCode::VaultFieldNotFound);
}

TEST(VaultStrength, ranks_passwords)
{
    EXPECT_EQ(xnote::vault::strength("password").score, 0);
    EXPECT_LT(xnote::vault::strength("abc123").score, 2);
    EXPECT_GE(xnote::vault::strength("Tz7!qVd2#mLp9@rXw4").score, 3);
}

TEST(VaultAudit, finds_weak_reused_and_expired_without_their_values)
{
    const std::string weak = R"({"type":"account","title":"a","expires":"2000-01-01","fields":[{"key":"password","value":"abc123","secret":true}]})";
    const std::string twin = R"({"type":"account","title":"b","fields":[{"key":"password","value":"abc123","secret":true}]})";
    const std::vector<xnote::vault::AuditItem> items = {{"first", weak, 0}, {"second", twin, 0}};
    const std::string report = xnote::vault::audit(items, 20000);

    EXPECT_FALSE(has(report, "abc123"));
    for (const std::string_view key: {"\"weak\"", "\"reused\"", "\"expired\"", "\"score\"", "first", "second"})
        EXPECT_TRUE(has(report, key)) << key;
}
