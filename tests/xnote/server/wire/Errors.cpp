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
##  @file Errors.cpp

File Description:
##  Unit tests of the error mapping: exception code to HTTP status and wire code
\**************************************************************/

#include "xnote/server/wire/Errors.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <exception>
#include <string>

using Code = utils::exception::ExternalCode;

/* ------------------------------- Errors ------------------------------- */

namespace {

// A foreign exception (not a libutils one): the message must never leave the process
struct Foreign: public std::exception {
    const char* what(void) const noexcept override {return "boom: /home/someone/file";};
};

xnote::server::Failure describe(const Code code, const std::string& info = "")
{
    return xnote::server::Errors::describe(utils::exception::ErrorException(code, info));
}

} // namespace

TEST(Errors, TableOfStatuses) {
    struct Case {Code code; int status; const char* wire;};
    const Case cases[] = {
        {Code::ApiBadRequest, 400, "api.bad_request"},
        {Code::ApiBaseNotFound, 404, "api.base_not_found"},
        {Code::ApiBaseLocked, 423, "api.base_locked"},
        {Code::ApiPreconditionRequired, 428, "api.precondition_required"},
        {Code::ApiTimeout, 504, "api.timeout"},
        {Code::StorageNotFound, 404, "storage.not_found"},
        {Code::StorageConflict, 409, "storage.conflict"},
        {Code::StorageReadOnly, 403, "storage.read_only"},
        {Code::StorageInvalidKind, 400, "storage.invalid_kind"},
        {Code::StorageInvalidId, 400, "storage.invalid_id"},
        {Code::StorageBaseLocked, 423, "storage.base_locked"},
        {Code::StorageInvalidCursor, 400, "storage.invalid_cursor"},
        {Code::StorageIo, 500, "storage.io"},
        {Code::StorageNotSealed, 409, "storage.not_sealed"},
        {Code::StorageInvalidSpec, 400, "storage.invalid_spec"},
        {Code::StorageTooLarge, 413, "storage.too_large"},
        {Code::StorageAllocator, 500, "storage.allocator"},
        {Code::CryptoOutOfMemory, 503, "crypto.out_of_memory"},
        {Code::CryptoAuthFailed, 500, "crypto.auth_failed"},
        {Code::CryptoBackend, 500, "crypto.backend"},
        {Code::CryptoRandom, 500, "crypto.random"},
        {Code::GuardDestroy, 500, "guard.destroy"},
        {Code::InstallSealed, 409, "install.sealed"},
        {Code::NotebookInvalid, 400, "notebook.invalid"},
        {Code::NotebookLimit, 400, "notebook.limit"},
        {Code::NotebookUnknownKind, 400, "notebook.unknown_kind"},
        {Code::ServerBadHost, 403, "server.bad_host"},
        {Code::ServerBadOrigin, 403, "server.bad_origin"},
        {Code::ServerUnauthorized, 401, "server.unauthorized"},
        {Code::ServerBadTicket, 403, "server.bad_ticket"},
        {Code::ServerPayloadTooLarge, 413, "server.payload_too_large"},
        {Code::ServerUnsupportedMedia, 415, "server.unsupported_media"},
        {Code::ServerNotFound, 404, "server.not_found"},
        {Code::ServerMethodNotAllowed, 405, "server.method_not_allowed"},
        {Code::ServerTooManyStreams, 503, "server.too_many_streams"},
        {Code::WindowInvalidUrl, 400, "window.invalid_url"},
        {Code::WindowOpenFailed, 500, "window.open_failed"},
        {Code::WindowInvalidChoice, 400, "window.invalid_choice"},
        {Code::WindowNoBackend, 503, "window.no_backend"},
        {Code::WindowSensitiveRefused, 403, "window.sensitive_refused"},
        {Code::WindowProfileRefused, 403, "window.profile_refused"},
        {Code::WindowProfileFailed, 500, "window.profile_failed"},
        {Code::WindowSpawnFailed, 500, "window.spawn_failed"},
        {Code::TtyNoTerminal, 503, "tty.no_terminal"},
        {Code::TtyTerminalFailed, 500, "tty.terminal_failed"},
        {Code::TtyEditorFailed, 500, "tty.editor_failed"},
        {Code::InstallSettingsLocked, 403, "install.settings_locked"},
        {Code::InstallLaunchRefused, 409, "install.launch_refused"},
        {Code::InstallBinaryMissing, 409, "install.binary_missing"},
    };

    for (const Case& test: cases) {
        const xnote::server::Failure failure = describe(test.code);

        EXPECT_EQ(failure.status, test.status) << test.wire;
        EXPECT_EQ(failure.code, test.wire);
    }
}

TEST(Errors, ClientErrorsCarryTheDetail) {
    const xnote::server::Failure failure = describe(Code::ApiBadRequest, "limit \"x\"");

    EXPECT_NE(failure.info.find("detail"), std::string::npos);
    EXPECT_NE(failure.info.find("limit \\\"x\\\""), std::string::npos);
}

TEST(Errors, ServerErrorsHideTheDetail) {
    const xnote::server::Failure failure = describe(Code::StorageSql, "SELECT secret FROM t");

    EXPECT_EQ(failure.status, 500);
    EXPECT_TRUE(failure.info.empty());
    EXPECT_EQ(failure.message.find("SELECT"), std::string::npos);
}

TEST(Errors, UnknownExceptionIsAnInternalError) {
    try {
        throw Foreign();
    } catch (...) {
        const xnote::server::Response response = xnote::server::Errors::fromCurrent();

        EXPECT_EQ(response.status, 500);
        EXPECT_NE(response.body.find("server.internal"), std::string::npos);
        EXPECT_EQ(response.body.find("boom"), std::string::npos);
    }
}

TEST(Errors, LibutilsExceptionInACatchBlock) {
    try {
        throw utils::exception::ErrorException(Code::StorageNotFound);
    } catch (...) {
        EXPECT_EQ(xnote::server::Errors::fromCurrent().status, 404);
    }
}

TEST(Errors, ResponseIsJson) {
    const xnote::server::Response response = xnote::server::Errors::response(409, "storage.conflict", "changed", R"({"rev":5})");

    EXPECT_EQ(response.status, 409);
    EXPECT_EQ(response.contentType, "application/json");
    EXPECT_NE(response.body.find(R"("info":{"rev":5})"), std::string::npos);
}
