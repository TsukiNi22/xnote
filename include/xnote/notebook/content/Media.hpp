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
##  @file Media.hpp

File Description:
##  Validation of the media kind: a blob, a title, a type, tags, a poster
\**************************************************************/

#ifndef MEDIA_H
    #define MEDIA_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot, _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <optional>        // std::optional
    #include <string>          // std::string

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Shape of a `media` record (docs/dev/api/M4-4B.md): {blob, type, title, caption?, tags?, poster?, width?, height?, duration?, pages?}.
// Check::normalize sends the kind `media` here (hook of phase 2, told to 4.A). Pure JSON rules: that the blob exists and that its
// type fits `type` is checked by the Api handler with the blobs table. NotebookInvalid / NotebookLimit like the other kinds
class Media {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static std::string check(const std::string_view json); // the normalized JSON text to store
        _cold _nodiscard static bool isLang(const std::string_view lang); // 2 or 3 lower case letters (en, fr, fil)
        _hot _nodiscard static std::optional<std::string> blobOf(const std::string_view json); // the `blob` id of a stored record (validity not checked)
        _hot _nodiscard static std::optional<std::string> posterOf(const std::string_view json); // the `poster` id, nullopt when none

        // ------------ Function ---------- //
        _cold _nodiscard static inline bool isType(const std::string_view type) {return type == "image" || type == "video" || type == "audio" || type == "gif" || type == "pdf" || type == "model";}; // image, video, audio, gif, pdf, model

        // ------------ Operator ---------- //
        Media& operator=(const Media& other) = delete;
        Media& operator=(Media&& other) = delete;

        // ---------- Constructor --------- //
        Media() = delete;
        Media(const Media& other) = delete;
        Media(Media&& other) = delete;

        // ----------- Destructor --------- //
        ~Media() = default;
};

} // namespace end
#endif /* MEDIA_H */
