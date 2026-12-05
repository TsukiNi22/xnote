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
##  @file Sniff.hpp

File Description:
##  Type of an uploaded file from its first bytes, checked against the declared type
\**************************************************************/

#ifndef SNIFF_H
    #define SNIFF_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _cold, _nodiscard
    #include "BlobType.hpp"    // xnote::storage::blobs::BlobType
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint8_t
    #include <string>          // std::string
    #include <span>            // std::span

namespace xnote::storage::blobs { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// What the first SNIFF_SIZE bytes say. Magic numbers: png, jpeg, gif, webp (RIFF), avif / mp4 / m4a / quicktime (ftyp brand),
// webm (EBML), ogg, mp3 (ID3 or frame sync), flac, wav, pdf, glb. Without a magic number (OBJ, STL, glTF as JSON) the declared
// type must be a model type and the shape of the text or of the binary STL must fit. Never accepted: svg, html, xml,
// javascript, archives, executables (active content or not a media): StorageBlobMime
struct Sniffed {
    std::string mime;
    xnote::storage::blobs::BlobType type = xnote::storage::blobs::BlobType::Image;
};

class Sniff {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::storage::blobs::Sniffed detect(const std::span<const std::uint8_t> head, const std::string_view declared); // the sniffed type wins inside a family (declared image/jpeg, content png: image/png); another family, an unknown content or a refused type is StorageBlobMime; "application/octet-stream" and a missing type take the sniffed one
        _cold _nodiscard static std::string_view typeName(const xnote::storage::blobs::BlobType type); // image, gif, video, audio, pdf, model
        _cold _nodiscard static std::optional<xnote::storage::blobs::BlobType> typeOf(const std::string_view mime); // the accepted list (ARCHITECTURE section 4 Blobs): nullopt = refused
        _cold _nodiscard static std::string_view extension(const std::string_view mime); // for Content-Disposition: png, mp4, pdf... ("bin" when unknown)

        // ------------ Operator ---------- //
        Sniff& operator=(const Sniff& other) = delete;
        Sniff& operator=(Sniff&& other) = delete;

        // ---------- Constructor --------- //
        Sniff() = delete;
        Sniff(const Sniff& other) = delete;
        Sniff(Sniff&& other) = delete;

        // ----------- Destructor --------- //
        ~Sniff() = default;
};

} // namespace end
#endif /* SNIFF_H */
