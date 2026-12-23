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
##  @file Handoff.hpp

File Description:
##  Second launch of the same install: one running copy, the next one raises its window and ends
\**************************************************************/

#ifndef HANDOFF_H
    #define HANDOFF_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>               // _cold, _nodiscard
    #include "../../crypto/SecureMemory.hpp" // xnote::crypto::memory::equal
    #include <string_view>                   // std::string_view
    #include <filesystem>                    // std::filesystem::path
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint16_t, std::intptr_t
    #include <chrono>                        // std::chrono::milliseconds
    #include <string>                        // std::string

namespace xnote::core { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Claim: std::uint8_t {
    Owner,       // this process is the running copy of the install
    Taken,       // another copy runs: contact() it
    Unavailable, // no safe per-user folder: the handoff is off, the app starts as before
};

//----------------------------------------------------------------//
/* STRUCT */

// What a running copy publishes for the next launch
struct HandoffRecord {
    std::uint16_t port = 0;
    std::string token; // 64 hex characters
    long pid = 0;
};

// What the second launch learned
struct HandoffAnswer {
    bool reached = false; // the running copy answered with a valid proof
    bool focused = false; // its window was raised
    long pid = 0;
};

//----------------------------------------------------------------//
/* CLASS */

// Design (ARCHITECTURE section 1, "Second launch"). Everything lives in a per-user folder, never in the install (a removable
// drive or a shared folder is not private): $XDG_RUNTIME_DIR/xnote, else /tmp/xnote-<uid> on Linux, %LOCALAPPDATA%\xnote\run on
// Windows, created 0700 and refused when it is a link or owned by someone else.
//   <key>.lock  held for the life of the process (flock, an exclusive open on Windows): the kernel frees it when the process dies,
//               so a crash never leaves a stale copy behind and two launches at the same time cannot both own it.
//   <key>.run   port, token and pid of the running copy, 0600, replaced atomically once its server listens.
// The second launch POSTs /handoff to 127.0.0.1:<port> with the token. The running copy answers 204 and X-Xnote-Proof (a
// digest of the token) only for the right token; the caller trusts nobody that cannot give the proof. The route can do one
// thing, raise the window: it opens nothing and returns no data.
class Handoff {
    private:
        std::filesystem::path _folder;
        std::string _key;
        std::intptr_t _lock = -1; // the handle of the .lock file while owned
        std::string _token;

        // ------------ Function ---------- //
        _cold _nodiscard inline std::filesystem::path record_(void) const {return this->_folder / (this->_key + ".run");};

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard static std::filesystem::path runtimeFolder(void); // the per-user folder (empty: none that is safe)
        _cold _nodiscard static std::string keyOf(const std::filesystem::path& place); // 16 hex characters naming the install (its folder, or the base given)
        _cold _nodiscard static std::string proof(const std::string_view token); // what the running copy answers with
        _cold _nodiscard static std::optional<xnote::core::HandoffRecord> parse(const std::string_view text); // the .run file; none when malformed
        _cold _nodiscard xnote::core::Claim claim(void); // take the lock (the folder is created if needed)
        _cold bool publish(const std::uint16_t port); // new token, the .run file; false when it could not be written
        _cold _nodiscard xnote::core::HandoffAnswer contact(const std::chrono::milliseconds wait) const; // read the record (waiting for a copy that is starting) and ask it to raise its window
        _cold void release(void) noexcept; // remove the record, free the lock; idempotent

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::string& token(void) const                          {return this->_token;};
        _cold _nodiscard inline bool owns(void) const                                         {return this->_lock != -1;};
        _cold _nodiscard inline bool accepts(const std::string_view presented) const noexcept {return !this->_token.empty() && presented.size() == this->_token.size() && xnote::crypto::memory::equal(presented.data(), this->_token.data(), presented.size());}; // constant time compare with the token

        // ------------ Operator ---------- //
        Handoff& operator=(const Handoff& other) = delete;
        Handoff& operator=(Handoff&& other) = delete;

        // ---------- Constructor --------- //
        Handoff(const std::filesystem::path& folder, const std::string& key); // folder: runtimeFolder(), or a test folder
        Handoff(const Handoff& other) = delete;
        Handoff(Handoff&& other) = delete;

        // ----------- Destructor --------- //
        ~Handoff();
};

//----------------------------------------------------------------//
/* FUNCTION */

// Defined by core/linux/HandoffLock.cpp or core/windows/HandoffLock.cpp
// The folder exists, is a real folder, belongs to the user and is closed to the others (created 0700 when missing)
_cold _nodiscard bool private_folder(const std::filesystem::path& folder);
// Exclusive lock on a file, created 0600: 0 taken (handle set), 1 held by another process, -1 error
_cold _nodiscard int lock_file(const std::filesystem::path& path, std::intptr_t& handle);
_cold void unlock_file(const std::intptr_t handle) noexcept;
// A file written by this user and closed to the others (the .run file is read only then)
_cold _nodiscard bool private_file(const std::filesystem::path& path);
// The file is closed to the others (0600): no-op where the folder already is
_cold void restrict_file(const std::filesystem::path& path);
_cold _nodiscard long current_pid(void);
_cold _nodiscard std::string user_tag(void); // the uid on Linux (names the /tmp folder), empty on Windows

} // namespace end

#endif /* HANDOFF_H */
