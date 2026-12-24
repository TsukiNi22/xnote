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
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/ServerType.hpp"
#include "xnote/server/wire/Errors.hpp"
#include "xnote/server/wire/Json.hpp"
#include <string_view>
#include <exception>
#include <iterator>
#include <cstddef>
#include <string>

/* ------------------------------- table ------------------------------- */

namespace {

struct Row {
    utils::exception::ExternalCode code;
    int status;
    std::string_view wire;
};

// Every code a request can end with; a code missing here answers 500 server.internal
const Row ROWS[] = {
    {utils::exception::ExternalCode::StorageBaseNotFound, 404, "storage.base_not_found"},
    {utils::exception::ExternalCode::StorageBaseInvalid, 500, "storage.base_invalid"},
    {utils::exception::ExternalCode::StorageBaseExists, 409, "storage.base_exists"},
    {utils::exception::ExternalCode::StorageBaseLocked, 423, "storage.base_locked"},
    {utils::exception::ExternalCode::StorageBaseClosed, 503, "storage.base_closed"},
    {utils::exception::ExternalCode::StorageSchemaTooNew, 500, "storage.schema_too_new"},
    {utils::exception::ExternalCode::StorageReadOnly, 403, "storage.read_only"},
    {utils::exception::ExternalCode::StorageNotFound, 404, "storage.not_found"},
    {utils::exception::ExternalCode::StorageConflict, 409, "storage.conflict"},
    {utils::exception::ExternalCode::StorageInvalidKind, 400, "storage.invalid_kind"},
    {utils::exception::ExternalCode::StorageInvalidId, 400, "storage.invalid_id"},
    {utils::exception::ExternalCode::StorageInvalidCursor, 400, "storage.invalid_cursor"},
    {utils::exception::ExternalCode::StorageInvalidJson, 400, "storage.invalid_json"},
    {utils::exception::ExternalCode::StorageIo, 500, "storage.io"},
    {utils::exception::ExternalCode::StorageSql, 500, "storage.sql"},
    {utils::exception::ExternalCode::StorageNotSealed, 409, "storage.not_sealed"},
    {utils::exception::ExternalCode::StorageInvalidSpec, 400, "storage.invalid_spec"},
    {utils::exception::ExternalCode::StorageTooLarge, 413, "storage.too_large"},
    {utils::exception::ExternalCode::StorageAllocator, 500, "storage.allocator"},
    {utils::exception::ExternalCode::StorageBlobNotFound, 404, "storage.blob_not_found"},
    {utils::exception::ExternalCode::StorageBlobTooLarge, 413, "storage.blob_too_large"},
    {utils::exception::ExternalCode::StorageBlobInUse, 409, "storage.blob_in_use"},
    {utils::exception::ExternalCode::StorageBlobDamaged, 500, "storage.blob_damaged"},
    {utils::exception::ExternalCode::StorageBlobRange, 416, "storage.blob_range"},
    {utils::exception::ExternalCode::StorageBlobBusy, 429, "storage.blob_busy"},
    {utils::exception::ExternalCode::StorageNoSpace, 507, "storage.no_space"},
    {utils::exception::ExternalCode::StorageBlobMime, 415, "storage.blob_mime"},
    {utils::exception::ExternalCode::CryptoOutOfMemory, 503, "crypto.out_of_memory"},
    {utils::exception::ExternalCode::CryptoAuthFailed, 500, "crypto.auth_failed"},
    {utils::exception::ExternalCode::CryptoBackend, 500, "crypto.backend"},
    {utils::exception::ExternalCode::CryptoRandom, 500, "crypto.random"},
    {utils::exception::ExternalCode::GuardDestroy, 500, "guard.destroy"},
    {utils::exception::ExternalCode::NotebookInvalid, 400, "notebook.invalid"},
    {utils::exception::ExternalCode::NotebookLimit, 400, "notebook.limit"},
    {utils::exception::ExternalCode::NotebookUnknownKind, 400, "notebook.unknown_kind"},
    {utils::exception::ExternalCode::NotebookTableCell, 400, "notebook.table_cell"},
    {utils::exception::ExternalCode::NotebookTableColumn, 400, "notebook.table_column"},
    {utils::exception::ExternalCode::NotebookTableQuery, 400, "notebook.table_query"},
    {utils::exception::ExternalCode::NotebookTableMissing, 404, "notebook.table_missing"},
    {utils::exception::ExternalCode::GraphInvalidQuery, 400, "graph.invalid_query"},
    {utils::exception::ExternalCode::GraphNodeNotFound, 404, "graph.node_not_found"},
    {utils::exception::ExternalCode::GraphUnsupported, 404, "graph.unsupported"},
    {utils::exception::ExternalCode::VaultInvalidEntry, 400, "vault.invalid_entry"},
    {utils::exception::ExternalCode::VaultFieldNotFound, 404, "vault.field_not_found"},
    {utils::exception::ExternalCode::VaultUnsupported, 404, "vault.unsupported"},
    {utils::exception::ExternalCode::VaultInvalidGenerator, 400, "vault.invalid_generator"},
    {utils::exception::ExternalCode::VaultCryptoFailure, 500, "vault.crypto"},
    {utils::exception::ExternalCode::TransferUnsupported, 400, "transfer.unsupported"},
    {utils::exception::ExternalCode::TransferInvalidFile, 400, "transfer.invalid_file"},
    {utils::exception::ExternalCode::TransferPasswordRequired, 401, "transfer.password_required"},
    {utils::exception::ExternalCode::TransferWrongPassword, 401, "transfer.wrong_password"},
    {utils::exception::ExternalCode::TransferConfirmationRequired, 409, "transfer.confirmation_required"},
    {utils::exception::ExternalCode::TransferFailure, 500, "transfer.failure"},
    {utils::exception::ExternalCode::NetInvalidUrl, 400, "net.invalid_url"},
    {utils::exception::ExternalCode::NetBlockedAddress, 403, "net.blocked_address"},
    {utils::exception::ExternalCode::NetRequestFailed, 502, "net.request_failed"},
    {utils::exception::ExternalCode::NetTorUnavailable, 503, "net.tor_unavailable"},
    {utils::exception::ExternalCode::NetConfirmationRequired, 409, "net.confirmation_required"},
    {utils::exception::ExternalCode::NetDisabled, 403, "net.disabled"},
    {utils::exception::ExternalCode::OsintInvalidSeed, 400, "osint.invalid_seed"},
    {utils::exception::ExternalCode::OsintToolMissing, 409, "osint.tool_missing"},
    {utils::exception::ExternalCode::MigrationImpossible, 409, "migration.impossible"},
    {utils::exception::ExternalCode::ProfilerInvalidRecord, 400, "profiler.invalid_record"},
    {utils::exception::ExternalCode::ProfilerInvalidRequest, 400, "profiler.invalid_request"},
    {utils::exception::ExternalCode::ProfilerUnsupported, 404, "profiler.unsupported"},
    {utils::exception::ExternalCode::ProfilerEntityNotFound, 404, "profiler.entity_not_found"},
    {utils::exception::ExternalCode::McpInboxFull, 409, "mcp.inbox_full"},
    {utils::exception::ExternalCode::McpToolFailed, 400, "mcp.tool_failed"},
    {utils::exception::ExternalCode::SearchInvalidQuery, 400, "search.invalid_query"},
    {utils::exception::ExternalCode::SearchInvalidCursor, 400, "search.invalid_cursor"},
    {utils::exception::ExternalCode::SearchRebuildBusy, 409, "search.rebuild_busy"},
    {utils::exception::ExternalCode::SearchIndexDamaged, 503, "search.index_damaged"},
    {utils::exception::ExternalCode::StorageRevisionNotFound, 404, "storage.revision_not_found"},
    {utils::exception::ExternalCode::StoragePurgeBusy, 409, "storage.purge_busy"},
    {utils::exception::ExternalCode::InstallInvalidLevel, 400, "install.invalid_level"},
    {utils::exception::ExternalCode::InstallInvalidAlias, 400, "install.invalid_alias"},
    {utils::exception::ExternalCode::InstallInvalidPassphrase, 400, "install.invalid_passphrase"},
    {utils::exception::ExternalCode::InstallWrongPassphrase, 403, "install.wrong_passphrase"},
    {utils::exception::ExternalCode::InstallLevelRefused, 403, "install.level_refused"},
    {utils::exception::ExternalCode::InstallNotSealed, 409, "install.not_sealed"},
    {utils::exception::ExternalCode::InstallSealed, 409, "install.sealed"},
    {utils::exception::ExternalCode::InstallAlreadyUnlocked, 409, "install.already_unlocked"},
    {utils::exception::ExternalCode::InstallUnlockBusy, 409, "install.unlock_busy"},
    {utils::exception::ExternalCode::InstallBaseExists, 409, "install.base_exists"},
    {utils::exception::ExternalCode::InstallBaseDestroyed, 410, "install.base_destroyed"},
    {utils::exception::ExternalCode::InstallInvalidTarget, 400, "install.invalid_target"},
    {utils::exception::ExternalCode::InstallRoleRefused, 403, "install.role_refused"},
    {utils::exception::ExternalCode::InstallSettingsLocked, 403, "install.settings_locked"},
    {utils::exception::ExternalCode::InstallBusy, 409, "install.busy"},
    {utils::exception::ExternalCode::InstallBinaryMissing, 409, "install.binary_missing"},
    {utils::exception::ExternalCode::InstallLaunchRefused, 409, "install.launch_refused"},
    {utils::exception::ExternalCode::InstallAliasTaken, 409, "install.alias_taken"},
    {utils::exception::ExternalCode::InstallIo, 500, "install.io"},
    {utils::exception::ExternalCode::WindowInvalidUrl, 400, "window.invalid_url"},
    {utils::exception::ExternalCode::WindowOpenFailed, 500, "window.open_failed"},
    {utils::exception::ExternalCode::WindowInvalidChoice, 400, "window.invalid_choice"},
    {utils::exception::ExternalCode::WindowNoBackend, 503, "window.no_backend"},
    {utils::exception::ExternalCode::WindowSensitiveRefused, 403, "window.sensitive_refused"},
    {utils::exception::ExternalCode::WindowProfileRefused, 403, "window.profile_refused"},
    {utils::exception::ExternalCode::WindowProfileFailed, 500, "window.profile_failed"},
    {utils::exception::ExternalCode::WindowSpawnFailed, 500, "window.spawn_failed"},
    {utils::exception::ExternalCode::TtyNoTerminal, 503, "tty.no_terminal"},
    {utils::exception::ExternalCode::TtyTerminalFailed, 500, "tty.terminal_failed"},
    {utils::exception::ExternalCode::TtyEditorFailed, 500, "tty.editor_failed"},
    {utils::exception::ExternalCode::ApiBadRequest, 400, "api.bad_request"},
    {utils::exception::ExternalCode::ApiBaseNotFound, 404, "api.base_not_found"},
    {utils::exception::ExternalCode::ApiBaseLocked, 423, "api.base_locked"},
    {utils::exception::ExternalCode::ApiPreconditionRequired, 428, "api.precondition_required"},
    {utils::exception::ExternalCode::ApiTimeout, 504, "api.timeout"},
    {utils::exception::ExternalCode::ServerBadHost, 403, "server.bad_host"},
    {utils::exception::ExternalCode::ServerBadOrigin, 403, "server.bad_origin"},
    {utils::exception::ExternalCode::ServerUnauthorized, 401, "server.unauthorized"},
    {utils::exception::ExternalCode::ServerBadTicket, 403, "server.bad_ticket"},
    {utils::exception::ExternalCode::ServerPayloadTooLarge, 413, "server.payload_too_large"},
    {utils::exception::ExternalCode::ServerUnsupportedMedia, 415, "server.unsupported_media"},
    {utils::exception::ExternalCode::ServerNotFound, 404, "server.not_found"},
    {utils::exception::ExternalCode::ServerMethodNotAllowed, 405, "server.method_not_allowed"},
    {utils::exception::ExternalCode::ServerTooManyStreams, 503, "server.too_many_streams"},
    {utils::exception::ExternalCode::ServerInternal, 500, "server.internal"},
    {utils::exception::ExternalCode::ServerNoAddress, 503, "server.no_address"},
    {utils::exception::ExternalCode::ServerPairingFailed, 403, "server.pairing_failed"},
    {utils::exception::ExternalCode::ServerDeviceLimit, 403, "server.device_limit"},
    {utils::exception::ExternalCode::ServerUnknownDevice, 401, "server.unknown_device"},
    {utils::exception::ExternalCode::ServerBadFrame, 400, "server.bad_frame"},
};

} // namespace

/* ------------------------------- Errors ------------------------------- */

xnote::server::Failure xnote::server::Errors::describe(const utils::exception::IException& e)
{
    xnote::server::Failure failure;

    failure.message = "Internal server error";
    for (const Row& row: ROWS) {
        if (e.getCode() != static_cast<utils::exception::InternalCode>(row.code)) continue;
        failure.status = row.status;
        failure.code = std::string(row.wire);
        if (row.status >= 500) return failure; // nothing internal leaves the process
        failure.message = e.what();
        const std::string info = e.info();

        if (!info.empty() && info != "[None]") failure.info = "{\"detail\":" + xnote::server::Json::escape(info) + "}";
        return failure;
    }
    return failure;
}

xnote::server::Response xnote::server::Errors::response(const int status, const std::string_view code, const std::string_view message, const std::string_view infoJson)
{
    xnote::server::Response response;

    response.status = status;
    response.body = xnote::server::Json::error(code, message, infoJson);
    return response;
}

xnote::server::Response xnote::server::Errors::missingRight(const xnote::server::Right right)
{
    const bool tools = right == xnote::server::Right::Tools;

    return xnote::server::Errors::response(403, tools ? "server.right_tools" : "server.right_route",
        std::string("not allowed for this device: on the computer that runs xnote, allow it to ") + (tools ? "run tools" : "change the network route")
            + " in Settings > Server > paired devices");
}

xnote::server::Response xnote::server::Errors::protectionHostOnly(void)
{
    return xnote::server::Errors::response(403, "server.protection_host_only",
        "not allowed from a paired device: it would lower the protection of a base, do it on the computer that runs xnote");
}

xnote::server::Response xnote::server::Errors::fromCurrent(void)
{
    try {
        throw;
    } catch (const utils::exception::IException& e) {
        return xnote::server::Errors::response(xnote::server::Errors::describe(e));
    } catch (...) { // std::exception included: its text can hold paths or SQL, it is not sent
        return xnote::server::Errors::response(500, "server.internal", "Internal server error");
    }
}
