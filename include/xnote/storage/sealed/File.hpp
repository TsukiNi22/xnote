/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file File.hpp

File Description:
##  File of a sealed base: positioned I/O, flush to the device, atomic replace
\**************************************************************/

#ifndef FILE_H
    #define FILE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include <filesystem>      // std::filesystem::path
    #include <cstddef>         // std::size_t
    #include <cstdint>         // std::intptr_t, std::uint8_t, std::uint64_t
    #include <string>          // std::string
    #include <span>            // std::span

namespace xnote::storage::sealed { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Access: std::uint8_t {
    Read, // existing file, shared (Windows: renames over it allowed)
    Update, // existing file, read and written in place (counter, slots)
    Create, // new file 0600, truncated, written in order (Windows: no write sharing)
};

//----------------------------------------------------------------//
/* CLASS */

// One file of a sealed base, closed on destruction; every error is StorageIo (a short read: StorageBaseInvalid)
class File {
    private:
        std::filesystem::path _path;
        std::uint64_t _end = 0; // next offset of append()
        std::intptr_t _handle = -1; // file descriptor, HANDLE on Windows; -1: closed

        // ---------- Pre-Function -------- //
        _cold void open_(const xnote::storage::sealed::Access access);
        _hot _nodiscard std::size_t readSome_(const std::uint64_t offset, const std::span<std::uint8_t> out); // one system call, 0: end of the file
        _hot _nodiscard std::size_t writeSome_(const std::uint64_t offset, const std::span<const std::uint8_t> bytes); // one system call, never 0
        _cold _nodiscard static std::string reason_(void); // message of the last refused system call
        [[noreturn]] _cold static void fail_(const std::filesystem::path& path, const char* what); // StorageIo

    public:
        // ---------- Pre-Function -------- //
        _hot void read(const std::uint64_t offset, const std::span<std::uint8_t> out); // exactly out.size() bytes
        _hot void write(const std::uint64_t offset, const std::span<const std::uint8_t> bytes);
        _hot void append(const std::span<const std::uint8_t> bytes); // after the last append (from 0)
        _cold void sync(void); // fsync / FlushFileBuffers
        _cold void close(void) noexcept;
        _cold _nodiscard std::uint64_t size(void) const;
        _cold static void replace(const std::filesystem::path& from, const std::filesystem::path& to); // atomic: rename / MoveFileExW (REPLACE_EXISTING, WRITE_THROUGH)
        _cold static void syncFolder(const std::filesystem::path& folder) noexcept; // fsync of the folder entry (Linux), nothing on Windows

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const std::filesystem::path& getPath(void) const {return this->_path;};

        // ------------ Operator ---------- //
        File& operator=(const File& other) = delete;
        File& operator=(File&& other) = delete;

        // ---------- Constructor --------- //
        File(const std::filesystem::path& path, const xnote::storage::sealed::Access access); // StorageBaseNotFound when a Read / Update file is missing
        File(const File& other) = delete;
        File(File&& other) = delete;

        // ----------- Destructor --------- //
        ~File() noexcept; // close
};

} // namespace end

#endif /* FILE_H */
