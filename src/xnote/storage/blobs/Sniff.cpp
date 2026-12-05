/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Sniff.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Sniff.hpp"
#include <string_view>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <string>
#include <array>
#include <span>

namespace {

using xnote::storage::blobs::BlobType;

struct Known {
    std::string_view mime;
    BlobType type;
    std::string_view ext;
};

constexpr std::array<Known, 21> KNOWN = {{
    {"image/png", BlobType::Image, "png"},
    {"image/jpeg", BlobType::Image, "jpg"},
    {"image/webp", BlobType::Image, "webp"},
    {"image/avif", BlobType::Image, "avif"},
    {"image/gif", BlobType::Gif, "gif"},
    {"video/mp4", BlobType::Video, "mp4"},
    {"video/webm", BlobType::Video, "webm"},
    {"video/ogg", BlobType::Video, "ogv"},
    {"video/quicktime", BlobType::Video, "mov"},
    {"audio/mpeg", BlobType::Audio, "mp3"},
    {"audio/ogg", BlobType::Audio, "ogg"},
    {"audio/flac", BlobType::Audio, "flac"},
    {"audio/wav", BlobType::Audio, "wav"},
    {"audio/mp4", BlobType::Audio, "m4a"},
    {"audio/webm", BlobType::Audio, "weba"},
    {"audio/opus", BlobType::Audio, "opus"},
    {"application/pdf", BlobType::Pdf, "pdf"},
    {"model/gltf+json", BlobType::Model, "gltf"},
    {"model/gltf-binary", BlobType::Model, "glb"},
    {"model/obj", BlobType::Model, "obj"},
    {"model/stl", BlobType::Model, "stl"},
}};

bool starts(const std::span<const std::uint8_t> head, const std::size_t at, const std::string_view text)
{
    return head.size() >= at + text.size() && std::memcmp(head.data() + at, text.data(), text.size()) == 0;
}

std::string base_type(const std::string_view declared)
{
    std::string out(declared.substr(0, declared.find(';')));

    out.erase(std::remove_if(out.begin(), out.end(), [](const unsigned char c) {return std::isspace(c) != 0;}), out.end());
    std::transform(out.begin(), out.end(), out.begin(), [](const unsigned char c) {return static_cast<char>(std::tolower(c));});
    return out;
}

// image, av (video and audio share containers), pdf, model: the family of a media type
std::string family(const std::string_view mime)
{
    if (mime.starts_with("image/")) return "image";
    if (mime.starts_with("video/") || mime.starts_with("audio/")) return "av";
    if (mime == "application/pdf") return "pdf";
    if (mime.starts_with("model/")) return "model";
    return "";
}

std::string_view text_of(const std::span<const std::uint8_t> head)
{
    return {reinterpret_cast<const char*>(head.data()), head.size()};
}

bool printable(const std::span<const std::uint8_t> head)
{
    return std::all_of(head.begin(), head.end(), [](const std::uint8_t c) {return c == '\n' || c == '\r' || c == '\t' || (c >= 0x20 && c != 0x7f);}); // UTF-8 bytes are above 0x7f: allowed
}

bool has_line(const std::string_view text, const std::string_view prefix)
{
    std::size_t at = 0;

    while (at < text.size()) {
        const std::size_t end = text.find('\n', at);
        const std::string_view line = text.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);

        if (line.starts_with(prefix)) return true;
        if (end == std::string_view::npos) break;
        at = end + 1;
    }
    return false;
}

// the type of the content by its magic number; empty = no magic number
std::string magic(const std::span<const std::uint8_t> head, const std::string_view declared)
{
    if (starts(head, 0, "\x89PNG\r\n\x1a\n")) return "image/png";
    if (head.size() >= 3 && head[0] == 0xFF && head[1] == 0xD8 && head[2] == 0xFF) return "image/jpeg";
    if (starts(head, 0, "GIF87a") || starts(head, 0, "GIF89a")) return "image/gif";
    if ((starts(head, 0, "RIFF") && starts(head, 8, "WEBP"))) return "image/webp";
    if ((starts(head, 0, "RIFF") && starts(head, 8, "WAVE"))) return "audio/wav";
    if (starts(head, 4, "ftyp") && head.size() >= 12) {
        const std::string brand(text_of(head.subspan(8, 4)));

        if (brand == "avif" || brand == "avis") return "image/avif";
        if (brand == "heic" || brand == "heix" || brand == "hevc" || brand == "mif1" || brand == "msf1") return "";
        if (brand == "M4A " || brand == "M4B ") return declared == "video/mp4" ? "video/mp4" : "audio/mp4";
        if (brand == "qt  ") return "video/quicktime";
        return declared == "audio/mp4" ? "audio/mp4" : "video/mp4";
    }
    if (head.size() >= 4 && head[0] == 0x1A && head[1] == 0x45 && head[2] == 0xDF && head[3] == 0xA3) return declared == "audio/webm" ? "audio/webm" : "video/webm";
    if (starts(head, 0, "OggS")) return declared == "video/ogg" ? "video/ogg" : (declared == "audio/opus" ? "audio/opus" : "audio/ogg");
    if (starts(head, 0, "fLaC")) return "audio/flac";
    if (starts(head, 0, "ID3") || (head.size() >= 2 && head[0] == 0xFF && (head[1] & 0xE0) == 0xE0)) return "audio/mpeg";
    if (starts(head, 0, "glTF")) return "model/gltf-binary";
    if (text_of(head.first(std::min<std::size_t>(head.size(), 1024))).find("%PDF-") != std::string_view::npos && starts(head, 0, "%PDF-")) return "application/pdf";
    return "";
}

// the text and binary models have no magic number: the declared type and the shape of the start
std::string shape(const std::span<const std::uint8_t> head, const std::string& declared)
{
    const std::string_view text = text_of(head);

    if (declared == "model/gltf+json") {
        const std::size_t first = text.find_first_not_of(" \t\r\n");

        if (first != std::string_view::npos && text[first] == '{' && printable(head) && text.find("\"asset\"") != std::string_view::npos) return declared;
    } else if (declared == "model/obj") {
        if (printable(head) && (has_line(text, "v ") || has_line(text, "f "))) return declared;
    } else if (declared == "model/stl") {
        if (printable(head) && starts(head, 0, "solid") && text.find("facet") != std::string_view::npos) return declared;
        if (head.size() >= 84) {
            const std::uint32_t count = static_cast<std::uint32_t>(head[80]) | static_cast<std::uint32_t>(head[81]) << 8 | static_cast<std::uint32_t>(head[82]) << 16 | static_cast<std::uint32_t>(head[83]) << 24;

            if (count > 0 && !starts(head, 0, "solid")) return declared;
        }
    }
    return "";
}

[[noreturn]] void refuse(const std::string& why)
{
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBlobMime, why);
}

}

xnote::storage::blobs::Sniffed xnote::storage::blobs::Sniff::detect(const std::span<const std::uint8_t> head, const std::string_view declared)
{
    const std::string type = base_type(declared);
    const bool open = type.empty() || type == "application/octet-stream";
    std::string found = magic(head.first(std::min<std::size_t>(head.size(), xnote::storage::blobs::SNIFF_SIZE)), type);

    if (found.empty()) found = shape(head.first(std::min<std::size_t>(head.size(), xnote::storage::blobs::SNIFF_SIZE)), type);
    if (found.empty()) refuse("the content is not a supported media file");
    if (!open && family(type) != family(found)) refuse("the content is " + found + ", not " + type);
    const std::optional<BlobType> kind = xnote::storage::blobs::Sniff::typeOf(found);

    if (!kind.has_value()) refuse("not a supported type");
    return {found, *kind};
}

std::string_view xnote::storage::blobs::Sniff::typeName(const xnote::storage::blobs::BlobType type)
{
    switch (type) {
        case BlobType::Image: return "image";
        case BlobType::Gif: return "gif";
        case BlobType::Video: return "video";
        case BlobType::Audio: return "audio";
        case BlobType::Pdf: return "pdf";
        case BlobType::Model: return "model";
    }
    return "image";
}

std::optional<xnote::storage::blobs::BlobType> xnote::storage::blobs::Sniff::typeOf(const std::string_view mime)
{
    for (const Known& known: KNOWN)
        if (known.mime == mime) return known.type;
    return std::nullopt;
}

std::string_view xnote::storage::blobs::Sniff::extension(const std::string_view mime)
{
    for (const Known& known: KNOWN)
        if (known.mime == mime) return known.ext;
    return "bin";
}
