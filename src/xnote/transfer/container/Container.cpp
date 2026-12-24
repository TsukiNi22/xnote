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
##  @file Container.cpp

File Description:
##  Choice of the container and safe entry names
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/container/Libarchive.hpp" // xnote::transfer::container::archive
#include "xnote/transfer/container/Container.hpp"
#include "xnote/transfer/container/SevenZip.hpp"   // xnote::transfer::container::sevenzip
#include "xnote/transfer/container/Sealed.hpp"     // xnote::transfer::container::seal
#include <algorithm>                               // std::equal
#include <array>                                   // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::container::Type;

namespace {
bool starts(const std::span<const std::uint8_t> bytes, const std::initializer_list<std::uint8_t> magic)
{
    return bytes.size() >= magic.size() && std::equal(magic.begin(), magic.end(), bytes.begin());
}

std::string suffix_of(const Type type)
{
    if (type == Type::Zip) return ".zip";
    if (type == Type::SevenZip) return ".7z";
    if (type == Type::TarGz) return ".tar.gz";
    return ".tar.zst";
}

// Files whose name ends like a zip but are a format of their own (.1pux, .xnote): kept whole
bool own_format(const std::string_view name)
{
    return name.ends_with(".1pux") || name.ends_with(".xnote");
}
} // namespace

Type xnote::transfer::container::typeOf(const std::string_view name)
{
    if (name.empty() || name == "plain") return Type::Plain;
    if (name == "zip") return Type::Zip;
    if (name == "7z") return Type::SevenZip;
    if (name == "tar.gz") return Type::TarGz;
    if (name == "tar.zst") return Type::TarZst;
    throw ErrorException(ExternalCode::TransferUnsupported, "unknown container");
}

bool xnote::transfer::container::safeName(const std::string_view name)
{
    if (name.empty() || name.size() > 1024 || name.front() == '/' || name.find('\\') != std::string_view::npos || name.find('\0') != std::string_view::npos) return false;
    if (name.size() > 1 && name[1] == ':') return false;
    for (std::size_t start = 0; start <= name.size();) {
        const std::size_t end = std::min(name.find('/', start), name.size());

        if (name.substr(start, end - start) == "..") return false;
        start = end + 1;
    }
    return true;
}

xnote::transfer::File xnote::transfer::container::pack(std::vector<xnote::transfer::File> files, const xnote::transfer::container::Options& options)
{
    const xnote::crypto::SecureBuffer* password = options.password != nullptr && !options.password->empty() ? options.password : nullptr;
    const Type type = options.type == Type::Plain && files.size() != 1 ? Type::Zip : options.type;
    xnote::transfer::File out;

    if (type == Type::Plain) out = std::move(files.front());
    else if (type == Type::SevenZip) out = {options.name + suffix_of(type), xnote::transfer::container::sevenzip::write(files, options.level, password)};
    else out = {options.name + suffix_of(type), xnote::transfer::container::archive::write(files, type, options.level, type == Type::Zip ? password : nullptr)};
    if (password != nullptr && (type == Type::Plain || type == Type::TarGz || type == Type::TarZst)) {
        const std::vector<std::uint8_t> sealed = xnote::transfer::container::seal(out.bytes.span(), *password);

        out = {out.name + ".enc", xnote::crypto::SecureBuffer::from(sealed)};
    }
    return out;
}

std::vector<xnote::transfer::File> xnote::transfer::container::unpack(xnote::transfer::File file, const xnote::crypto::SecureBuffer* password)
{
    std::vector<xnote::transfer::File> files;

    if (xnote::transfer::container::isSealed(file.bytes.span())) {
        if (password == nullptr || password->empty()) throw ErrorException(ExternalCode::TransferPasswordRequired);
        file.bytes = xnote::transfer::container::unseal(file.bytes.span(), *password);
        if (file.name.ends_with(".enc")) file.name.resize(file.name.size() - 4);
    }
    if (own_format(file.name)) {
        files.push_back(std::move(file));
        return files;
    }
    const std::span<const std::uint8_t> bytes = file.bytes.span();

    if (starts(bytes, {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C})) return xnote::transfer::container::sevenzip::read(bytes, password);
    if (starts(bytes, {'P', 'K', 3, 4}) || starts(bytes, {0x1F, 0x8B}) || starts(bytes, {0x28, 0xB5, 0x2F, 0xFD})) return xnote::transfer::container::archive::read(bytes, password);
    files.push_back(std::move(file));
    return files;
}
