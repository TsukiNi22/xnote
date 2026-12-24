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
##  @file Export.cpp

File Description:
##  Formats of each mode and the protections of an export
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Libarchive.hpp" // xnote::transfer::container::archive
#include "xnote/transfer/container/Sealed.hpp"     // xnote::transfer::container::seal
#include "xnote/transfer/format/Document.hpp"      // xnote::transfer::format::pdf, graphml, gexf
#include "xnote/transfer/format/Native.hpp"        // xnote::transfer::format::native
#include "xnote/transfer/vault/Formats.hpp"        // xnote::transfer::vault formats
#include "xnote/notebook/content/Media.hpp"        // xnote::notebook::Media
#include "xnote/transfer/format/Text.hpp"          // xnote::transfer::format::text
#include "xnote/transfer/vault/Kdbx.hpp"           // xnote::transfer::vault::kdbx
#include "xnote/transfer/Export.hpp"
#include <algorithm>                               // std::find
#include <ctime>                                   // std::time
#include <map>                                     // std::map

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Dataset;
using xnote::transfer::File;
namespace transfer = xnote::transfer;
namespace container = xnote::transfer::container;
namespace format = xnote::transfer::format;
namespace vault = xnote::transfer::vault;

namespace {
const std::map<std::string, std::vector<std::string>, std::less<>> FORMATS = {
    {"notebook", {"xnote", "json", "xnbak", "markdown", "html", "pdf", "obsidian"}},
    {"vault", {"xnote", "json", "xnbak", "kdbx", "bitwarden", "bitwarden-enc", "1pux", "proton", "csv"}},
    {"profiler", {"xnote", "json", "xnbak", "csv", "pdf", "graphml", "gexf", "markdown", "compact"}}};

bool encrypts(const std::string_view id)
{
    return id == "xnbak" || id == "kdbx" || id == "bitwarden-enc";
}

std::string suffixed(const Dataset& dataset, const char* suffix)
{
    return (dataset.name.empty() ? "xnote" : dataset.name) + suffix;
}

// The attachments as plain files next to the notes
void add_attachments(const Dataset& dataset, std::vector<File>& files)
{
    static const std::map<std::string, std::string, std::less<>> SUFFIXES = {{"image/png", ".png"}, {"image/jpeg", ".jpg"}, {"image/gif", ".gif"},
        {"image/webp", ".webp"}, {"video/mp4", ".mp4"}, {"video/webm", ".webm"}, {"audio/mpeg", ".mp3"}, {"audio/ogg", ".ogg"}, {"application/pdf", ".pdf"}};

    for (const transfer::Attachment& attachment: dataset.attachments) {
        File file;

        file.name = "attachments/" + attachment.id + (SUFFIXES.contains(attachment.mime) ? SUFFIXES.at(attachment.mime) : std::string(".bin"));
        file.bytes.append(attachment.bytes.span());
        files.push_back(std::move(file));
    }
}

File native_archive(const Dataset& dataset, const int level)
{
    File file;

    file.name = suffixed(dataset, ".xnote");
    file.bytes = container::archive::write(format::native::write(dataset), container::Type::Zip, level, nullptr);
    return file;
}

// The data format itself: one file, or several which the container gathers
std::vector<File> render(Dataset& dataset, const transfer::ExportRequest& request)
{
    const std::string& id = request.format;
    std::vector<File> files;

    if (id == "xnote") files.push_back(native_archive(dataset, request.level));
    else if (id == "json") files.push_back(format::native::writeJson(dataset));
    else if (id == "xnbak") {
        const File inner = native_archive(dataset, request.level);

        files.push_back({suffixed(dataset, ".xnbak"), {}});
        files.back().bytes.append(container::seal(inner.bytes.span(), *request.password));
    } else if (id == "markdown" || id == "obsidian") {
        files = id == "markdown" ? format::text::markdown(dataset) : format::text::obsidian(dataset);
        add_attachments(dataset, files);
    } else if (id == "html") files.push_back(format::text::html(dataset));
    else if (id == "compact") files.push_back(format::text::compact(dataset));
    else if (id == "pdf") files.push_back(format::pdf(dataset));
    else if (id == "graphml") files.push_back(format::graphml(dataset));
    else if (id == "gexf") files.push_back(format::gexf(dataset));
    else if (id == "csv" && dataset.mode == "profiler") files = format::text::csv(dataset);
    else if (id == "csv") files.push_back(transfer::makeFile(suffixed(dataset, ".csv"), vault::csv::write(vault::itemsOf(dataset))));
    else if (id == "kdbx") files.push_back({suffixed(dataset, ".kdbx"), vault::kdbx::write(vault::itemsOf(dataset), *request.password)});
    else if (id == "bitwarden" || id == "bitwarden-enc")
        files.push_back(transfer::makeFile(suffixed(dataset, ".json"), vault::bitwarden::write(vault::itemsOf(dataset), id == "bitwarden" ? nullptr : request.password)));
    else if (id == "proton") files.push_back(transfer::makeFile(suffixed(dataset, ".json"), vault::proton::write(vault::itemsOf(dataset))));
    else if (id == "1pux") {
        std::vector<File> members;

        members.push_back(transfer::makeFile("export.attributes", "{\"version\":3,\"description\":\"1Password Unencrypted Export\",\"createdAt\":" + std::to_string(std::time(nullptr)) + "}"));
        members.push_back(transfer::makeFile("export.data", vault::onepux::write(vault::itemsOf(dataset))));
        files.push_back({suffixed(dataset, ".1pux"), container::archive::write(members, container::Type::Zip, request.level, nullptr)});
    }
    return files;
}

std::optional<xnote::storage::blobs::Blob> blob_info(const xnote::storage::blobs::BlobService& blobs, const std::string& id)
{
    try {
        return blobs.info(id);
    } catch (const utils::exception::IException&) {
        return std::nullopt;
    }
}
} // namespace

bool transfer::hasFormat(const std::string_view mode, const std::string_view id)
{
    const auto found = FORMATS.find(mode);

    return found != FORMATS.end() && std::find(found->second.begin(), found->second.end(), id) != found->second.end();
}

Dataset transfer::collect(const transfer::Base& base, const transfer::Selection& selection)
{
    Dataset dataset;
    std::vector<std::string> ids;

    dataset.mode = base.mode;
    dataset.name = base.name;
    for (const std::string& kind: transfer::kindsOf(base.mode)) {
        if (!selection.kinds.empty() && std::find(selection.kinds.begin(), selection.kinds.end(), kind) == selection.kinds.end()) continue;
        xnote::storage::Query query;

        query.kind = kind;
        query.limit = 500;
        do {
            xnote::storage::Page page = base.store->list(query);

            for (xnote::storage::Record& record: page.records) {
                if (record.deleted) continue;
                if (kind == "media") {
                    for (const std::optional<std::string>& id: {xnote::notebook::Media::blobOf(record.data), xnote::notebook::Media::posterOf(record.data)})
                        if (id && std::find(ids.begin(), ids.end(), *id) == ids.end()) ids.push_back(*id);
                }
                dataset.records.push_back(std::move(record));
            }
            query.cursor = page.next;
        } while (!query.cursor.empty());
    }
    if (!selection.attachments || base.blobs == nullptr) return dataset;
    for (const std::string& id: ids) {
        const std::optional<xnote::storage::blobs::Blob> blob = blob_info(*base.blobs, id);

        if (!blob || blob->size == 0) {
            dataset.warnings.push_back("an attachment of the base is missing");
            continue;
        }
        transfer::Attachment attachment;

        attachment.id = blob->id;
        attachment.mime = blob->mime;
        base.blobs->read(*blob, {0, blob->size - 1}, [&attachment](const std::span<const std::uint8_t> bytes) -> void {attachment.bytes.append(bytes);});
        dataset.attachments.push_back(std::move(attachment));
    }
    return dataset;
}

transfer::Exported transfer::exportBase(const transfer::Base& base, const transfer::Selection& selection, const transfer::ExportRequest& request)
{
    const bool password = request.password != nullptr && !request.password->empty();

    if (!transfer::hasFormat(base.mode, request.format)) throw ErrorException(ExternalCode::TransferUnsupported, request.format);
    if (!password && (encrypts(request.format) || base.sensitive)) throw ErrorException(ExternalCode::TransferPasswordRequired);
    if (!password && !encrypts(request.format) && !(request.confirmClear && request.confirmClearAgain)) throw ErrorException(ExternalCode::TransferConfirmationRequired);
    Dataset dataset = transfer::collect(base, selection);
    std::vector<File> files = render(dataset, request);
    container::Options options;

    options.type = request.container;
    options.level = std::clamp(request.level, 0, 9);
    // A format that encrypts itself is not encrypted a second time
    options.password = password && !encrypts(request.format) ? request.password : nullptr;
    options.name = dataset.name.empty() ? "xnote-export" : dataset.name;
    return {container::pack(std::move(files), options), std::move(dataset.warnings)};
}
