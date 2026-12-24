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
##  @file Formats.cpp

File Description:
##  Tests of the exports and of the imports
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/transfer/Fixtures.hpp"
#include "xnote/transfer/Import.hpp"
#include <gtest/gtest.h>
#include <string>

namespace transfer = xnote::transfer;
using utils::exception::ExternalCode;

namespace {

transfer::ExportRequest clear(const std::string& format)
{
    transfer::ExportRequest request;

    request.format = format;
    request.confirmClear = true;
    request.confirmClearAgain = true;
    return request;
}

// Export from a filled base, import into an empty one: the number of records created
std::size_t roundTrip(const std::string& mode, const std::string& format, const xnote::crypto::SecureBuffer* password)
{
    tests::api::FakeStore from;
    tests::api::FakeStore to;
    transfer::ExportRequest request = clear(format);

    tests::transfer::fill(from, mode);
    request.password = password;
    transfer::Exported out = transfer::exportBase(tests::transfer::base(from, mode), {}, request);
    const transfer::Parsed parsed = transfer::readImport(std::move(out.file), password, "");

    EXPECT_EQ(parsed.dataset.mode, mode) << parsed.format;
    return transfer::apply(parsed.dataset, tests::transfer::base(to, mode), {}, transfer::Conflict::Keep, {}).created;
}

} // namespace

TEST(Transfer, NotebookFormatsComeBack) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");

    for (const char* format: {"xnote", "json", "markdown", "obsidian"}) {
        SCOPED_TRACE(format);
        EXPECT_EQ(roundTrip("notebook", format, nullptr), 2u);
    }
    EXPECT_EQ(roundTrip("notebook", "xnbak", &password), 2u);
}

TEST(Transfer, VaultFormatsComeBack) {
    const xnote::crypto::SecureBuffer password = tests::transfer::secret("fake passphrase for tests");

    for (const char* format: {"xnote", "json", "bitwarden", "1pux", "proton", "csv"}) {
        SCOPED_TRACE(format);
        EXPECT_EQ(roundTrip("vault", format, nullptr), 1u);
    }
    for (const char* format: {"xnbak", "kdbx", "bitwarden-enc"}) {
        SCOPED_TRACE(format);
        EXPECT_EQ(roundTrip("vault", format, &password), 1u);
    }
}

TEST(Transfer, ReadableExportsAreRendered) {
    tests::api::FakeStore store;

    tests::transfer::fill(store, "notebook");
    for (const char* format: {"html", "pdf"}) {
        SCOPED_TRACE(format);
        const transfer::Exported out = transfer::exportBase(tests::transfer::base(store, "notebook"), {}, clear(format));

        EXPECT_GT(out.file.bytes.size(), 0u);
    }
}

TEST(Transfer, ProtectionsOfAnExport) {
    tests::api::FakeStore store;
    transfer::ExportRequest request = clear("json");
    transfer::Base base = tests::transfer::base(store, "vault");

    tests::transfer::fill(store, "vault");
    request.confirmClearAgain = false;
    tests::api::expectCode([&] {static_cast<void>(transfer::exportBase(base, {}, request));}, ExternalCode::TransferConfirmationRequired);
    tests::api::expectCode([&] {static_cast<void>(transfer::exportBase(base, {}, clear("kdbx")));}, ExternalCode::TransferPasswordRequired);
    base.sensitive = true;
    tests::api::expectCode([&] {static_cast<void>(transfer::exportBase(base, {}, clear("json")));}, ExternalCode::TransferPasswordRequired);
    tests::api::expectCode([&] {static_cast<void>(transfer::exportBase(tests::transfer::base(store, "notebook"), {}, clear("kdbx")));}, ExternalCode::TransferUnsupported);
}

TEST(Transfer, ConflictsKeepReplaceRename) {
    tests::api::FakeStore store;

    tests::transfer::fill(store, "notebook");
    const transfer::Base base = tests::transfer::base(store, "notebook");
    const transfer::Dataset dataset = transfer::collect(base, {});

    EXPECT_EQ(transfer::preview(dataset, base).conflictCount, 2u);
    EXPECT_EQ(transfer::apply(dataset, base, {}, transfer::Conflict::Keep, {}).skipped, 2u);
    EXPECT_EQ(transfer::apply(dataset, base, {}, transfer::Conflict::Replace, {}).replaced, 2u);
    EXPECT_EQ(transfer::apply(dataset, base, {}, transfer::Conflict::Rename, {}).created, 2u);
    tests::api::expectCode([] {static_cast<void>(transfer::conflictOf("merge"));}, ExternalCode::TransferUnsupported);
}

TEST(Transfer, ABrokenFileIsRefused) {
    for (const char* name: {"fake.json", "fake.kdbx", "fake.zip", "fake.1pux"}) {
        SCOPED_TRACE(name);
        EXPECT_THROW(static_cast<void>(transfer::readImport(transfer::makeFile(name, "not a file of this format"), nullptr, "")), utils::exception::IException);
    }
}
