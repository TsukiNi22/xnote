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
##  @file Base.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#endif
#define _Attribute
#define _Exception
#define _Platform
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedFile.hpp"
#include "xnote/storage/sealed/Allocator.hpp"
#include "xnote/storage/sealed/Image.hpp"
#include "xnote/storage/sealed/File.hpp"
#include "xnote/storage/Schema.hpp"
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <system_error>
#include <string_view>
#include <filesystem>
#include <sqlite3.h>
#include <fstream>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <array>
#include <span>
#ifndef _WIN32
    #include <sys/file.h>
    #include <sys/stat.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <cerrno>
#endif

#define XNOTE_FORMAT "xnote" // meta.format of every base
#define XNOTE_BUSY_MS 5000 // wait for a reader before a write fails

/* ------------------------------- helpers ------------------------------- */

namespace {

constexpr std::string_view MAGIC_OPEN = std::string_view("SQLite format 3\0", 16);
constexpr std::string_view MAGIC_SEALED = std::string_view("XNOTE\0", 6);

// The first 16 bytes of the base file ("" when it cannot be read)
std::string magic_of(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    std::array<char, 16> bytes = {};

    if (!stream) return {};
    stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return std::string(bytes.data(), static_cast<std::size_t>(stream.gcount()));
}

// 16 random bytes in hex: the token of the lock file
std::string random_token(void)
{
    static constexpr std::string_view digits = "0123456789abcdef";
    std::random_device device;
    std::string token;

    for (std::size_t i = 0; i < 16; ++i) {
        const unsigned int byte = device() & 0xff;

        token += digits[byte >> 4];
        token += digits[byte & 0xf];
    }
    return token;
}

// sqlite3_open_v2 that throws (the handle is closed on failure)
sqlite3* open_file(const std::filesystem::path& file, const int flags)
{
    sqlite3* db = nullptr;
    const int rc = sqlite3_open_v2(xnote::storage::sql::utf8(file).c_str(), &db, flags | SQLITE_OPEN_NOFOLLOW | SQLITE_OPEN_EXRESCODE, nullptr);

    if (rc != SQLITE_OK) _unlikely {
        const std::string info = std::string(sqlite3_errstr(rc)) + (db ? std::string(": ") + sqlite3_errmsg(db) : std::string());

        sqlite3_close_v2(db);
        if ((rc & 0xff) == SQLITE_CANTOPEN)
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, info);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, info);
    }
    return db;
}

// One value of the meta table ("" when missing)
std::string meta_of(sqlite3* db, const std::string_view key)
{
    xnote::storage::Statement statement(db, "SELECT value FROM meta WHERE key = ?1");

    statement.bind(1, key);
    return statement.step() ? statement.text(0) : std::string();
}

// Inverse of Base::modeName (StorageBaseInvalid when unknown)
xnote::storage::Mode mode_of(const std::string& name)
{
    if (name == "notebook") return xnote::storage::Mode::Notebook;
    if (name == "profiler") return xnote::storage::Mode::Profiler;
    if (name == "vault") return xnote::storage::Mode::Vault;
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "unknown mode");
}

// Schema and meta of a new sealed image (duress: none, decoy or wipe)
void fill_sealed(sqlite3* db, const xnote::storage::sealed::CreateSpec& spec, const std::string& created, const std::string_view duress)
{
    (void)xnote::storage::Schema::migrate(db);

    xnote::storage::Transaction transaction(db);
    xnote::storage::Statement statement(db, "INSERT INTO meta (key, value) VALUES (?1, ?2)");
    const std::array<std::pair<std::string_view, std::string>, 7> meta = {{
        {"format", XNOTE_FORMAT},
        {"mode", xnote::storage::Base::modeName(spec.mode)},
        {"name", spec.name},
        {"created", created},
        {"level", std::to_string(spec.level)},
        {"owner", spec.owner},
        {"duress", std::string(duress)},
    }};

    for (const auto &[key, value]: meta) {
        statement.reset();
        statement.bind(1, key);
        statement.bind(2, value);
        (void)statement.step();
    }
    transaction.commit();
}

std::string_view duress_name(const xnote::storage::sealed::DuressAction action)
{
    switch (action) {
        case xnote::storage::sealed::DuressAction::None:  return "none";
        case xnote::storage::sealed::DuressAction::Decoy: return "decoy";
        case xnote::storage::sealed::DuressAction::Wipe:  return "wipe";
    }
    return "none";
}

}

/* ------------------------------- static ------------------------------- */

std::string xnote::storage::Base::modeName(const xnote::storage::Mode mode)
{
    switch (mode) {
        case xnote::storage::Mode::Notebook: return "notebook";
        case xnote::storage::Mode::Profiler: return "profiler";
        case xnote::storage::Mode::Vault:    return "vault";
    }
    return "notebook";
}

bool xnote::storage::Base::isBase(const std::filesystem::path& folder)
{
    const std::string magic = magic_of(folder / "base.xnote");

    return magic == MAGIC_OPEN || magic.starts_with(MAGIC_SEALED);
}

std::optional<xnote::storage::Peek> xnote::storage::Base::peek(const std::filesystem::path& folder)
{
    const std::filesystem::path file = folder / "base.xnote";
    xnote::storage::Peek peek;
    std::error_code error;
    std::string magic;

    if (!std::filesystem::is_regular_file(file, error)) return std::nullopt;
    magic = magic_of(file);
    if (magic.starts_with(MAGIC_SEALED)) {
        const xnote::storage::sealed::Header header = xnote::storage::sealed::SealedFile::probe(folder);

        peek.kind = xnote::storage::BaseKind::Sealed;
        peek.mode = header.mode;
        peek.level = header.level;
        peek.alias = header.alias;
        peek.displayName = header.displayName;
        peek.maxFailures = header.maxFailures;
        return peek;
    }
    if (magic != MAGIC_OPEN) return std::nullopt;
    sqlite3* db = open_file(file, SQLITE_OPEN_READONLY);

    try {
        std::string level;

        sqlite3_busy_timeout(db, XNOTE_BUSY_MS);
        if (meta_of(db, "format") != XNOTE_FORMAT) {
            sqlite3_close_v2(db);
            return std::nullopt;
        }
        peek.mode = mode_of(meta_of(db, "mode"));
        peek.name = meta_of(db, "name");
        peek.owner = meta_of(db, "owner");
        peek.created = meta_of(db, "created");
        level = meta_of(db, "level");
        peek.level = level.size() == 1 && level[0] >= '0' && level[0] <= '3' ? level[0] - '0' : 0;
    } catch (...) {
        sqlite3_close_v2(db);
        throw;
    }
    sqlite3_close_v2(db);
    return peek;
}

void xnote::storage::Base::create(const std::filesystem::path& folder, const xnote::storage::Mode mode, const std::string& name, const int level, const std::string& owner)
{
    const std::filesystem::path file = folder / "base.xnote";
    std::error_code error;
    sqlite3* db = nullptr;

    if (std::filesystem::exists(file, error) || std::filesystem::is_symlink(file, error)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseExists, xnote::storage::sql::utf8(folder));
    std::filesystem::create_directories(folder / "blobs", error);
    if (error) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, error.message());
    db = open_file(file, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    try {
        xnote::storage::sql::exec(db, "PRAGMA journal_mode = WAL");
        (void)xnote::storage::Schema::migrate(db);

        xnote::storage::Transaction transaction(db);
        xnote::storage::Statement statement(db, "INSERT INTO meta (key, value) VALUES (?1, ?2)");
        const std::array<std::pair<std::string_view, std::string>, 6> meta = {{
            {"format", XNOTE_FORMAT},
            {"mode", xnote::storage::Base::modeName(mode)},
            {"name", name},
            {"created", std::to_string(xnote::storage::sql::now())},
            {"level", std::to_string(level)},
            {"owner", owner},
        }};

        for (const auto &[key, value]: meta) {
            statement.reset();
            statement.bind(1, key);
            statement.bind(2, value);
            (void)statement.step();
        }
        transaction.commit();
    } catch (...) {
        sqlite3_close_v2(db);
        for (const char* suffix: {"", "-wal", "-shm"})
            (void)std::filesystem::remove(xnote::storage::sql::utf8(file) + suffix, error);
        throw;
    }
    sqlite3_close_v2(db);
}

/* ------------------------------- open / close ------------------------------- */

void xnote::storage::Base::open(const bool read_only)
{
    const std::filesystem::path file = this->_folder / "base.xnote";
    std::error_code error;
    std::string magic;

    if (this->_db) return;
    if (!std::filesystem::is_regular_file(file, error)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, xnote::storage::sql::utf8(this->_folder));
    magic = magic_of(file);
    if (magic.starts_with(MAGIC_SEALED)) _unlikely {
        this->_kind = xnote::storage::BaseKind::Sealed;
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, "sealed base: unseal it with its passphrase");
    }
    if (magic != MAGIC_OPEN) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "not a SQLite file");
    this->_kind = xnote::storage::BaseKind::Open;
    this->lock_();
    try {
        this->_db = open_file(file, read_only ? SQLITE_OPEN_READONLY : SQLITE_OPEN_READWRITE);
        this->_readOnly = read_only;
        sqlite3_busy_timeout(this->_db, XNOTE_BUSY_MS);
        xnote::storage::sql::exec(this->_db, "PRAGMA foreign_keys = ON; PRAGMA secure_delete = ON; PRAGMA trusted_schema = OFF");
        if (!read_only) xnote::storage::sql::exec(this->_db, "PRAGMA journal_mode = WAL");
        (void)this->load_();
    } catch (...) {
        this->close();
        throw;
    }
}

void xnote::storage::Base::close(void) noexcept
{
    if (this->_db) {
        sqlite3_close_v2(this->_db); // a sealed image: freed through the zeroing allocator
        this->_db = nullptr;
    }
    this->_sealed.reset(); // the data key wiped
    this->_saved = 0;
    this->_readOnly = false;
    this->unlock_();
}

xnote::storage::Base::~Base() noexcept
{
    this->close();
}

/* ------------------------------- sealed base ------------------------------- */

void xnote::storage::Base::createSealed(const xnote::storage::sealed::CreateSpec& spec, const xnote::crypto::SecureBuffer& passphrase, const xnote::crypto::SecureBuffer* duress)
{
    const std::filesystem::path file = this->_folder / "base.xnote";
    const bool has_duress = spec.duress != xnote::storage::sealed::DuressAction::None;
    std::error_code error;
    sqlite3* other = nullptr;

    if (this->_db) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseExists, "this base is open");
    xnote::storage::sealed::allocator::install();
    if (std::filesystem::exists(file, error) || std::filesystem::is_symlink(file, error)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseExists, xnote::storage::sql::utf8(this->_folder));
    std::filesystem::create_directories(this->_folder, error);
    if (error) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, error.message());
    this->lock_();
    try {
        const std::string created = std::to_string(xnote::storage::sql::now());

        this->_kind = xnote::storage::BaseKind::Sealed;
        this->_db = xnote::storage::sealed::image::create();
        fill_sealed(this->_db, spec, created, duress_name(spec.duress));
        if (has_duress) {
            other = xnote::storage::sealed::image::create();
            fill_sealed(other, spec, created, "none"); // the decoy never knows it is one
        }
        this->_sealed = std::make_unique<xnote::storage::sealed::SealedFile>(this->_folder);
        this->_sealed->create(spec, passphrase, duress, xnote::storage::sealed::image::view(this->_db), other ? xnote::storage::sealed::image::view(other) : std::span<const std::uint8_t>());
        sqlite3_close_v2(other);
        other = nullptr;
        this->_mode = spec.mode;
        this->_name = spec.name;
        this->_owner = spec.owner;
        this->_created = created;
        this->_level = spec.level;
        this->_saved = xnote::storage::sealed::image::changes(this->_db);
    } catch (...) {
        sqlite3_close_v2(other);
        this->close();
        throw;
    }
}

xnote::storage::sealed::UnlockResult xnote::storage::Base::unseal(const xnote::crypto::SecureBuffer& passphrase, const bool read_only)
{
    const std::filesystem::path file = this->_folder / "base.xnote";
    xnote::storage::sealed::UnlockResult result;
    xnote::crypto::SecureBuffer image;
    std::error_code error;
    std::string magic;

    if (this->_db) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, "this base is open");
    xnote::storage::sealed::allocator::install();
    if (!std::filesystem::is_regular_file(file, error)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseNotFound, xnote::storage::sql::utf8(this->_folder));
    magic = magic_of(file);
    if (magic == MAGIC_OPEN) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotSealed, xnote::storage::sql::utf8(this->_folder));
    if (!magic.starts_with(MAGIC_SEALED)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "not an xnote base");
    this->_kind = xnote::storage::BaseKind::Sealed;
    this->lock_();
    try {
        this->_sealed = std::make_unique<xnote::storage::sealed::SealedFile>(this->_folder);
        result = this->_sealed->unlock(passphrase, image);
        if (result.status != xnote::storage::sealed::UnlockStatus::Opened) {
            this->close();
            if (result.status == xnote::storage::sealed::UnlockStatus::Destroyed) {
                (void)std::filesystem::remove(this->_folder, error); // empty by now (an unknown file keeps it)
                xnote::storage::sealed::File::syncFolder(this->_folder.parent_path());
            }
            return result;
        }
        this->_db = xnote::storage::sealed::image::open(std::move(image), read_only);
        this->_readOnly = read_only;
        if (this->load_())
            this->_sealed->save(xnote::storage::sealed::image::view(this->_db)); // the migrated image at once (base.prev holds the old one)
        this->_saved = xnote::storage::sealed::image::changes(this->_db);
    } catch (...) {
        this->close();
        throw;
    }
    return result;
}

xnote::crypto::SecureBuffer xnote::storage::Base::subKey(const std::string_view info) const
{
    if (!this->_db) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed, "the base is closed");
    if (!this->_sealed) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotSealed, xnote::storage::sql::utf8(this->_folder));
    return this->_sealed->subKey(info);
}

void xnote::storage::Base::save(void)
{
    std::int64_t changes = 0;

    if (!this->isDirty()) return;
    changes = xnote::storage::sealed::image::changes(this->_db);
    this->_sealed->save(xnote::storage::sealed::image::view(this->_db));
    this->_saved = changes;
}

bool xnote::storage::Base::isDirty(void) const
{
    if (!this->_db || !this->_sealed || this->_readOnly) return false;
    return xnote::storage::sealed::image::changes(this->_db) != this->_saved || this->_sealed->hasPending();
}

void xnote::storage::Base::setListing(const std::string& alias, const std::string& display_name, const int max_failures)
{
    if (!this->_db || !this->_sealed) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageNotSealed, xnote::storage::sql::utf8(this->_folder));
    if (this->_readOnly) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, "the base is open read-only");
    this->_sealed->setListing(alias, display_name, max_failures);
}

/* ------------------------------- private ------------------------------- */

bool xnote::storage::Base::load_(void)
{
    const int version = xnote::storage::Schema::getVersion(this->_db);
    const int latest = xnote::storage::Schema::getLatest();
    xnote::storage::Statement table(this->_db, "SELECT count(*) FROM sqlite_schema WHERE type = 'table' AND name = 'meta'");
    std::string level;

    if (version > latest) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSchemaTooNew, "schema " + std::to_string(version) + ", this xnote knows " + std::to_string(latest));
    if (version <= 0 || !table.step() || table.integer(0) != 1 || meta_of(this->_db, "format") != XNOTE_FORMAT) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "not an xnote base");
    if (version < latest && this->_kind == xnote::storage::BaseKind::Sealed) {
        std::error_code error;

        if (this->_readOnly) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, "the base needs a migration: open it once in write mode");
        (void)std::filesystem::copy_file(this->_folder / "base.xnote", this->_folder / "base.prev", std::filesystem::copy_options::overwrite_existing, error); // encrypted bytes as they are
        if (error) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "backup before the migration failed");
        (void)xnote::storage::Schema::migrate(this->_db);
    } else if (version < latest) {
        const std::filesystem::path previous = this->_folder / "base.prev";
        sqlite3* copy = nullptr;
        sqlite3_backup* backup = nullptr;
        std::error_code error;
        int rc = SQLITE_OK;

        if (this->_readOnly) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, "the base needs a migration: open it once in write mode");
        (void)std::filesystem::remove(previous, error);
        copy = open_file(previous, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        backup = sqlite3_backup_init(copy, "main", this->_db, "main");
        if (backup) {
            (void)sqlite3_backup_step(backup, -1);
            (void)sqlite3_backup_finish(backup);
        }
        rc = sqlite3_errcode(copy);
        sqlite3_close_v2(copy);
        if (rc != SQLITE_OK) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "backup before the migration failed");
        (void)xnote::storage::Schema::migrate(this->_db);
    }
    this->_mode = mode_of(meta_of(this->_db, "mode"));
    this->_name = meta_of(this->_db, "name");
    this->_owner = meta_of(this->_db, "owner");
    this->_created = meta_of(this->_db, "created");
    level = meta_of(this->_db, "level");
    this->_level = level.size() == 1 && level[0] >= '0' && level[0] <= '3' ? level[0] - '0' : 0; // M1 bases have none: Open
    return version < latest;
}

void xnote::storage::Base::lock_(void)
{
    const std::filesystem::path file = this->_folder / ".lock";
    const std::string content = std::to_string(utils::platform::getpid()) + " " + random_token() + "\n";

    #ifdef _WIN32
        // No write sharing: a second opener gets a sharing violation; deleted when the handle closes (crash included)
        HANDLE handle = CreateFileW(file.wstring().c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        DWORD written = 0;

        if (handle == INVALID_HANDLE_VALUE) _unlikely {
            const DWORD code = GetLastError();

            if (code == ERROR_SHARING_VIOLATION || code == ERROR_ACCESS_DENIED || code == ERROR_LOCK_VIOLATION)
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, xnote::storage::sql::utf8(this->_folder));
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot create the lock file");
        }
        (void)SetEndOfFile(handle);
        (void)WriteFile(handle, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
        this->_lock = handle;
    #else
        // flock is released by the kernel when the process dies; the inode check skips a file deleted by its last owner
        const std::string name = xnote::storage::sql::utf8(file);
        int fd = -1;

        while (true) {
            struct stat opened = {};
            struct stat current = {};

            fd = ::open(name.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
            if (fd < 0) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot create the lock file");
            if (::flock(fd, LOCK_EX | LOCK_NB) != 0) _unlikely {
                const int code = errno;

                (void)utils::platform::close(fd);
                if (code == EWOULDBLOCK)
                    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, xnote::storage::sql::utf8(this->_folder));
                throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot lock the lock file");
            }
            if (::fstat(fd, &opened) == 0 && ::stat(name.c_str(), &current) == 0 && opened.st_ino == current.st_ino && opened.st_dev == current.st_dev)
                break; // the file at the path is the locked one
            (void)utils::platform::close(fd); // deleted by its owner in between: take the new one
        }
        if (::ftruncate(fd, 0) == 0)
            (void)utils::platform::write(fd, content.data(), content.size());
        this->_lock = fd;
    #endif
}

void xnote::storage::Base::unlock_(void) noexcept
{
    #ifdef _WIN32
        if (!this->_lock) return;
        (void)CloseHandle(static_cast<HANDLE>(this->_lock));
        this->_lock = nullptr;
    #else
        std::error_code error;

        if (this->_lock < 0) return;
        (void)std::filesystem::remove(this->_folder / ".lock", error); // still locked: nobody takes it before the close
        (void)utils::platform::close(this->_lock);
        this->_lock = -1;
    #endif
}
