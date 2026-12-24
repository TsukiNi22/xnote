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
##  @file Editor.hpp

File Description:
##  Edit a text in the external editor of the user ($VISUAL, $EDITOR) on a private temporary file (platform file: linux/ or windows/)
\**************************************************************/

#ifndef EDITOR_H
    #define EDITOR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _nodiscard
    #include <string_view>     // std::string_view
    #include <string>          // std::string
    #include <vector>          // std::vector

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The program and its arguments of an editor command ("code -w" gives two words); no shell is involved
_cold _nodiscard std::vector<std::string> split_command(const std::string_view command);

// The editor of the system when the user names none: vi (notepad on Windows)
_cold _nodiscard std::string default_editor(void);

// The command of the user: VISUAL, else EDITOR, else default_editor()
_cold _nodiscard std::string editor_command(void);

// Writes the text to a private file (0600) of the temporary folder, runs the editor on it and waits, reads the file back; the file is
// overwritten with zeros and removed in every case. For an Open base only: the caller never uses it for an encrypted one.
// The terminal must be out of the raw mode while it runs. TtyEditorFailed when the editor cannot start or ends with an error
_cold _nodiscard std::string edit_external(const std::string_view text);

} // namespace end
#endif /* EDITOR_H */
