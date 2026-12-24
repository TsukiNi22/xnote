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
##  @file Import.cpp

File Description:
##  Preview, conflicts and writing of an import
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/notebook/content/Page.hpp" // xnote::notebook::Page
#include "xnote/transfer/format/Text.hpp" // xnote::transfer::format::text::title
#include "xnote/transfer/Import.hpp"
#include "xnote/core/json/Doc.hpp"         // xnote::json::Doc
#include "xnote/crypto/Random.hpp"         // xnote::crypto::random
#define _Exception
#include <functional>
#include <algorithm>                       // std::stable_sort
#include <yyjson.h>                        // yyjson_mut_obj_foreach
#include <utility>                         // std::pair

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Dataset;
using xnote::storage::Record;
using xnote::json::Doc;
namespace transfer = xnote::transfer;

namespace {
constexpr std::size_t LISTED = 50; // conflicts named in a preview
constexpr std::string_view MARK = " (imported)";

struct Existing {
    std::map<std::string, std::uint64_t> ids; // kind/id -> rev
    std::map<std::string, std::string> names; // identity -> id
};

// How a record without id is recognised: its kind, its title and, for a Vault entry, its user
std::string identity(const Record& record)
{
    std::string name = xnote::transfer::format::text::title(record);

    if (name == record.id) return "";
    if (record.kind == "entries") {
        const std::optional<Doc> doc = Doc::parse(record.data);
        yyjson_mut_val* list = doc ? Doc::member(doc->root(), "fields") : nullptr;
        yyjson_mut_val* field = nullptr;
        std::size_t index = 0;
        std::size_t count = 0;

        yyjson_mut_arr_foreach(list, index, count, field) {
            if (Doc::text(field, "key").value_or("") == "user") name += "\n" + std::string(Doc::text(field, "value").value_or(""));
        }
    }
    std::transform(name.begin(), name.end(), name.begin(), [](const unsigned char c) -> char {return static_cast<char>(std::tolower(c));});
    return record.kind + "/" + name;
}

Existing existing_of(const transfer::Base& target)
{
    Existing out;

    for (const std::string& kind: transfer::kindsOf(target.mode)) {
        xnote::storage::Query query;

        query.kind = kind;
        query.limit = 500;
        do {
            const xnote::storage::Page page = target.store->list(query);

            for (const Record& record: page.records) {
                if (record.deleted) continue;
                out.ids[kind + "/" + record.id] = record.rev;
                const std::string name = identity(record);

                if (!name.empty()) out.names.emplace(name, record.id);
            }
            query.cursor = page.next;
        } while (!query.cursor.empty());
    }
    return out;
}

// The id of the record of the base which this one collides with, empty for none
std::string collision(const Existing& existing, const Record& record)
{
    if (!record.id.empty()) return existing.ids.contains(record.kind + "/" + record.id) ? record.id : "";
    const std::string name = identity(record);
    const std::map<std::string, std::string>::const_iterator found = name.empty() ? existing.names.end() : existing.names.find(name);

    return found == existing.names.end() ? "" : found->second;
}

std::string fresh_id(void)
{
    static constexpr std::string_view HEX = "0123456789abcdef";
    std::string out;

    for (const std::uint8_t byte: xnote::crypto::random::bytes(16)) {
        out.push_back(HEX[byte >> 4]);
        out.push_back(HEX[byte & 15]);
    }
    return out;
}

// The references of a record (from, to, table, blob, poster, lists of ids) follow the new ids; a renamed one is marked
std::string rewritten(const std::string& data, const std::map<std::string, std::string>& remap, const bool mark)
{
    const std::optional<Doc> doc = Doc::parse(data);
    yyjson_mut_val* key = nullptr;
    yyjson_mut_val* value = nullptr;
    std::size_t index = 0;
    std::size_t count = 0;
    std::vector<std::pair<yyjson_mut_val*, std::string>> changes;

    if (!doc || (remap.empty() && !mark)) return data;
    const std::function<void(yyjson_mut_val*, const std::string_view)> remapText = [&](yyjson_mut_val* text, const std::string_view name) -> void {
        if (!yyjson_mut_is_str(text)) return;
        const std::string now(yyjson_mut_get_str(text), yyjson_mut_get_len(text));
        const std::map<std::string, std::string>::const_iterator found = remap.find(now);

        if (found != remap.end()) changes.emplace_back(text, found->second);
        else if (mark && (name == "title" || name == "name")) changes.emplace_back(text, now + std::string(MARK));
    };

    yyjson_mut_obj_foreach(doc->root(), index, count, key, value) {
        yyjson_mut_val* item = nullptr;
        std::size_t at = 0;
        std::size_t size = 0;

        remapText(value, yyjson_mut_get_str(key));
        yyjson_mut_arr_foreach(value, at, size, item)
            remapText(item, "");
    }
    for (const auto &[text, now]: changes) {
        const yyjson_mut_val* copy = yyjson_mut_strncpy(doc->get(), now.data(), now.size());

        yyjson_mut_set_strn(text, yyjson_mut_get_str(const_cast<yyjson_mut_val*>(copy)), now.size());
    }
    return doc->write();
}

using Planned = std::pair<const Record*, std::string>; // record, id of the record it meets

// The records to write, in the order of the kinds; a renamed one gets its new id in remap
std::vector<Planned> plan_of(const Dataset& dataset, const std::vector<std::string>& kinds, const Existing& existing, const transfer::Selection& selection, const transfer::Conflict conflict,
    std::map<std::string, std::string>& remap, transfer::Report& report)
{
    std::vector<Planned> plan;

    for (const Record& record: dataset.records) {
        if (record.deleted) continue;
        if (!selection.kinds.empty() && std::find(selection.kinds.begin(), selection.kinds.end(), record.kind) == selection.kinds.end()) continue;
        const std::string met = collision(existing, record);

        if (!met.empty() && conflict == transfer::Conflict::Keep) {
            report.skipped++;
            continue;
        }
        if (!met.empty() && conflict == transfer::Conflict::Rename) {
            // A journal entry is its date: it cannot exist twice
            if (record.kind == "journal") {
                report.skipped++;
                continue;
            }
            if (!record.id.empty() && record.kind != "rows") remap[record.id] = fresh_id();
        }
        plan.emplace_back(&record, met);
    }
    std::stable_sort(plan.begin(), plan.end(), [&kinds](const Planned& a, const Planned& b) -> bool {
        return std::find(kinds.begin(), kinds.end(), a.first->kind) < std::find(kinds.begin(), kinds.end(), b.first->kind);
    });
    return plan;
}

// The blobs first: the records which cite them follow their new ids
void upload_attachments(const Dataset& dataset, const transfer::Base& target, std::map<std::string, std::string>& remap, transfer::Report& report)
{
    for (const transfer::Attachment& attachment: dataset.attachments) {
        try {
            const xnote::storage::blobs::UploadResult result = target.blobs->upload(attachment.mime, attachment.bytes.size(),
                [&attachment](const xnote::storage::blobs::ByteConsumer& consumer) -> void {consumer(attachment.bytes.span());});

            if (result.blob.id != attachment.id) remap[attachment.id] = result.blob.id;
            report.attachments++;
        } catch (const utils::exception::IException&) {
            report.warnings.push_back("an attachment is refused by the base");
        }
    }
}

// The id a record is written under; a row id starts with the id of its table
std::string written_id(const Record& record, const std::map<std::string, std::string>& remap, const bool rename)
{
    std::string id = remap.contains(record.id) ? remap.at(record.id) : record.id;
    const std::size_t dot = record.kind == "rows" ? id.find('.') : std::string::npos;

    if (dot != std::string::npos) {
        const std::string table = id.substr(0, dot);

        if (remap.contains(table)) id = remap.at(table) + id.substr(dot);
        else if (rename) id = table + "." + fresh_id();
    }
    return id;
}
} // namespace

transfer::Conflict transfer::conflictOf(const std::string_view name)
{
    if (name.empty() || name == "keep") return transfer::Conflict::Keep;
    if (name == "replace") return transfer::Conflict::Replace;
    if (name == "rename") return transfer::Conflict::Rename;
    throw ErrorException(ExternalCode::TransferUnsupported, "conflict policy");
}

transfer::Preview transfer::preview(const Dataset& dataset, const transfer::Base& target)
{
    transfer::Preview out;

    if (dataset.mode != target.mode) throw ErrorException(ExternalCode::TransferUnsupported, "a " + dataset.mode + " export does not go in a " + target.mode + " base (see migration)");
    const Existing existing = existing_of(target);

    for (const Record& record: dataset.records) {
        out.counts[record.kind]++;
        if (collision(existing, record).empty()) continue;
        out.conflictCount++;
        if (out.conflicts.size() < LISTED) out.conflicts.push_back(xnote::transfer::format::text::title(record));
    }
    return out;
}

transfer::Report transfer::apply(const Dataset& dataset, const transfer::Base& target, const transfer::Selection& selection, const transfer::Conflict conflict, const xnote::storage::Author& author)
{
    const std::vector<std::string>& kinds = transfer::kindsOf(target.mode);
    transfer::Report report;
    std::map<std::string, std::string> remap; // ids of the file -> ids written

    if (dataset.mode != target.mode) throw ErrorException(ExternalCode::TransferUnsupported, "a " + dataset.mode + " export does not go in a " + target.mode + " base (see migration)");
    const Existing existing = existing_of(target);
    const std::vector<Planned> plan = plan_of(dataset, kinds, existing, selection, conflict, remap, report);

    if (target.blobs != nullptr && selection.attachments) upload_attachments(dataset, target, remap, report);
    for (const auto &[record, met]: plan) {
        const bool rename = !met.empty() && conflict == transfer::Conflict::Rename;
        const std::string data = rewritten(record->data, remap, rename);
        const std::string id = written_id(*record, remap, rename);

        try {
            if (!met.empty() && conflict == transfer::Conflict::Replace) {
                (void)target.store->update(record->kind, met, data, existing.ids.at(record->kind + "/" + met), author);
                report.replaced++;
                continue;
            }
            try {
                (void)target.store->create(record->kind, id, data, author);
            } catch (const utils::exception::IException&) {
                if (id.empty()) throw;
                (void)target.store->create(record->kind, "", data, author); // the id belongs to a deleted record
            }
            report.created++;
        } catch (const utils::exception::IException&) {
            report.refused++;
        }
    }
    return report;
}
