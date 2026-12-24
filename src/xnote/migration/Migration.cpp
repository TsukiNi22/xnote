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
##  @file Migration.cpp

File Description:
##  Plan, backup and run of a migration
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/migration/Migration.hpp"
#include <fstream> // std::ofstream
#include <ctime>   // std::time

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
namespace migration = xnote::migration;
namespace transfer = xnote::transfer;

namespace {
std::filesystem::path save_backup(const transfer::Base& source, const migration::Request& request)
{
    transfer::ExportRequest wanted;

    wanted.format = "xnbak";
    wanted.password = request.password;
    const transfer::Exported backup = transfer::exportBase(source, {}, wanted);
    std::error_code error;

    std::filesystem::create_directories(request.backups, error);
    const std::filesystem::path path = request.backups / (source.mode + "-" + std::to_string(std::time(nullptr)) + ".xnbak");
    std::ofstream out(path, std::ios::binary);

    out.write(reinterpret_cast<const char*>(backup.file.bytes.data()), static_cast<std::streamsize>(backup.file.bytes.size()));
    out.close();
    if (!out) throw ErrorException(ExternalCode::TransferFailure, "the backup cannot be written: nothing is migrated");
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, error);
    return path;
}
} // namespace

migration::Plan migration::planOf(const std::string_view from, const std::string_view to)
{
    migration::Plan plan;

    if (from == to) return plan;
    plan.change = migration::Change::Possible;
    if (from == "profiler" && to == "notebook") {
        plan.warnings = {"flatten", "relations_links", "reliability_lost", "history_dropped"};
        plan.lossy = true;
    } else if (from == "notebook" && to == "profiler") plan.warnings = {"pages_documents", "links_relations"};
    else if (from == "vault" && to == "notebook") {
        plan.warnings = {"decrypt", "secrets_clear", "history_dropped"};
        plan.lossy = true;
        plan.decrypt = true;
        plan.confirmations = 2;
    } else {
        plan.change = migration::Change::Impossible;
        plan.reason = std::string(from) + "_" + std::string(to);
    }
    return plan;
}

migration::Result migration::run(const transfer::Base& source, const transfer::Base& target, const migration::Request& request, const xnote::storage::Author& author)
{
    const migration::Plan plan = migration::planOf(source.mode, target.mode);

    if (plan.change != migration::Change::Possible || source.sensitive) throw ErrorException(ExternalCode::MigrationImpossible, source.sensitive ? "a sensitive base is not migrated" : plan.reason);
    if (request.password == nullptr || request.password->empty()) throw ErrorException(ExternalCode::TransferPasswordRequired, "the backup taken first is encrypted");
    if (!request.confirm || (plan.confirmations > 1 && !request.confirmAgain)) throw ErrorException(ExternalCode::TransferConfirmationRequired);
    migration::Result result;

    result.backup = save_backup(source, request);
    const transfer::Dataset converted = migration::convert(transfer::collect(source, {}), target.mode);

    result.report = transfer::apply(converted, target, {}, transfer::Conflict::Rename, author);
    result.report.warnings.insert(result.report.warnings.end(), converted.warnings.begin(), converted.warnings.end());
    return result;
}
