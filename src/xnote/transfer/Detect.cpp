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
##  @file Detect.cpp

File Description:
##  Recognition of the format of an imported file
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Libarchive.hpp" // xnote::transfer::container::archive
#include "xnote/transfer/format/Native.hpp"        // xnote::transfer::format::native
#include "xnote/transfer/vault/Formats.hpp"        // xnote::transfer::vault formats
#include "xnote/transfer/format/Text.hpp"          // xnote::transfer::format::text::readMarkdown
#include "xnote/transfer/vault/Kdbx.hpp"           // xnote::transfer::vault::kdbx
#include "xnote/transfer/Import.hpp"
#include "xnote/core/json/Doc.hpp"                 // xnote::json::Doc
#include <algorithm>                               // std::transform

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::crypto::SecureBuffer;
using xnote::transfer::Dataset;
using xnote::transfer::Parsed;
using xnote::transfer::File;
using xnote::json::Doc;
namespace transfer = xnote::transfer;
namespace container = xnote::transfer::container;
namespace format = xnote::transfer::format;
namespace vault = xnote::transfer::vault;

namespace {
std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](const unsigned char c) -> char {return static_cast<char>(std::tolower(c));});
    return text;
}

bool zipped(const File& file)
{
    return xnote::transfer::textOf(file.bytes).starts_with("PK\x03\x04");
}

Parsed of_vault(const char* id, const std::vector<vault::Item>& items, std::vector<std::string> warnings = {})
{
    Parsed out = {id, {}};

    out.dataset.mode = "vault";
    out.dataset.warnings = std::move(warnings);
    vault::append(out.dataset, items);
    return out;
}

// What a JSON text is: an xnote export, Proton Pass, 1Password or Bitwarden
std::string json_kind(const std::string_view text)
{
    const std::optional<Doc> doc = Doc::parse(text);

    if (!doc) return "";
    if (Doc::text(doc->root(), "format").value_or("") == "xnote") return "json";
    if (Doc::member(doc->root(), "vaults") != nullptr) return "proton";
    if (Doc::member(doc->root(), "accounts") != nullptr) return "1pux";
    if (Doc::member(doc->root(), "items") != nullptr || Doc::member(doc->root(), "encrypted") != nullptr) return "bitwarden";
    return "";
}

Parsed one_file(const File& file, const SecureBuffer* password, std::string hint)
{
    const std::string_view text = xnote::transfer::textOf(file.bytes);
    const std::string name = lower(file.name);

    if (hint == "kdbx" || (hint.empty() && vault::kdbx::isKdbx(file.bytes.span()))) {
        std::vector<std::string> warnings;
        const std::vector<vault::Item> items = vault::kdbx::read(file.bytes.span(), password, warnings);

        return of_vault("kdbx", items, std::move(warnings));
    }
    if (hint.empty() && (name.ends_with(".md") || name.ends_with(".markdown"))) hint = "markdown";
    if (hint == "markdown" || hint == "obsidian") {
        std::vector<File> notes;

        notes.push_back(xnote::transfer::makeFile(file.name, text));
        return {"markdown", format::text::readMarkdown(notes)};
    }
    if (hint.empty() && name.ends_with(".csv")) hint = "csv";
    if (hint.empty()) hint = json_kind(text);
    if (hint == "json" || hint == "xnote" || hint == "xnbak") return {"json", format::native::readJson(text)};
    if (hint == "csv") return of_vault("csv", vault::csv::read(text));
    if (hint == "bitwarden" || hint == "bitwarden-enc") return of_vault("bitwarden", vault::bitwarden::read(text, password));
    if (hint == "proton") return of_vault("proton", vault::proton::read(text));
    if (hint == "1pux") return of_vault("1pux", vault::onepux::read(text));
    throw ErrorException(ExternalCode::TransferUnsupported, "the format of the file is not recognised");
}

// The members of an archive
Parsed many_files(const std::vector<File>& files, const SecureBuffer* password, const std::string& hint)
{
    const File* json = nullptr;
    bool manifest = false;
    bool markdown = false;

    for (const File& file: files) {
        const std::string name = lower(file.name);

        if (name == "manifest.json") manifest = true;
        if (name.ends_with(".md")) markdown = true;
        if (name == "export.data") return of_vault("1pux", vault::onepux::read(xnote::transfer::textOf(file.bytes)));
        if (name.ends_with("data.json") || (name.ends_with(".json") && json == nullptr)) json = &file;
    }
    if (manifest) return {"xnote", format::native::read(files)};
    for (const File& file: files) { // an xnote or 1pux file inside a container
        const std::string name = lower(file.name);

        if ((name.ends_with(".xnote") || name.ends_with(".1pux")) && zipped(file)) return many_files(container::archive::read(file.bytes.span(), nullptr), password, hint);
    }
    if (markdown) return {"markdown", format::text::readMarkdown(files)};
    if (json != nullptr) return one_file(*json, password, hint);
    throw ErrorException(ExternalCode::TransferUnsupported, "the archive holds no known format");
}
} // namespace

Parsed transfer::readImport(File file, const SecureBuffer* password, const std::string_view hint)
{
    std::vector<File> files = container::unpack(std::move(file), password);

    if (files.size() == 1 && zipped(files.front())) files = container::archive::read(files.front().bytes.span(), password);
    if (files.size() == 1 && files.front().name != "manifest.json") return one_file(files.front(), password, std::string(hint));
    return many_files(files, password, std::string(hint));
}
