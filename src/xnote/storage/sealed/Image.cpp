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
##  @file Image.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/sealed/SealedType.hpp"
#include "xnote/storage/sealed/Image.hpp"
#include "xnote/storage/sealed/Image.hpp"
#include "xnote/storage/Sql.hpp"
#include <sqlite3.h>
#include <cstring>
#include <cstdint>
#include <string>
#include <span>

namespace {

// A memdb name without a leading slash: private to its connection, and sqlite3_serialize works without a copy
constexpr const char* MEMDB_URI = "file:xnote-sealed?vfs=memdb";

sqlite3* open_memdb(void)
{
    sqlite3* db = nullptr;
    const int rc = sqlite3_open_v2(MEMDB_URI, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_URI | SQLITE_OPEN_EXRESCODE, nullptr);

    if (rc != SQLITE_OK) _unlikely {
        sqlite3_close_v2(db);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, std::string("in-memory base: ") + sqlite3_errstr(rc));
    }
    return db;
}

}

/* ------------------------------ connection ----------------------------- */

sqlite3* xnote::storage::sealed::image::create(void)
{
    sqlite3* db = open_memdb();

    try {
        xnote::storage::sealed::image::configure(db);
    } catch (...) {
        sqlite3_close_v2(db);
        throw;
    }
    return db;
}

sqlite3* xnote::storage::sealed::image::open(xnote::crypto::SecureBuffer&& image, const bool read_only)
{
    const std::uint64_t size = image.size();
    unsigned char* block = nullptr;
    sqlite3* db = nullptr;
    unsigned int flags = SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE;
    int rc = SQLITE_OK;

    if (size == 0) _unlikely {
        image.clear();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "empty image");
    }
    if (size > xnote::storage::sealed::IMAGE_MAX) _unlikely {
        image.clear();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageTooLarge, "image over 1 GiB");
    }
    db = open_memdb();
    block = static_cast<unsigned char*>(sqlite3_malloc64(size));
    if (!block) _unlikely {
        image.clear();
        sqlite3_close_v2(db);
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "out of memory for the image");
    }
    std::memcpy(block, image.data(), size);
    image.clear();
    if (read_only) flags |= SQLITE_DESERIALIZE_READONLY;
    rc = sqlite3_deserialize(db, "main", block, static_cast<sqlite3_int64>(size), static_cast<sqlite3_int64>(size), flags); // frees block on failure
    try {
        if (rc != SQLITE_OK) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, std::string("deserialize: ") + sqlite3_errstr(rc));
        xnote::storage::sealed::image::configure(db);
        if (sqlite3_exec(db, "SELECT count(*) FROM sqlite_schema", nullptr, nullptr, nullptr) != SQLITE_OK) _unlikely
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, "the image is not a SQLite database");
    } catch (...) {
        sqlite3_close_v2(db);
        throw;
    }
    return db;
}

void xnote::storage::sealed::image::configure(sqlite3* db) // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3.h stays out of the header)
{
    xnote::storage::sql::exec(db, "PRAGMA secure_delete = ON; PRAGMA temp_store = MEMORY; PRAGMA journal_mode = MEMORY; PRAGMA mmap_size = 0; PRAGMA foreign_keys = ON; PRAGMA trusted_schema = OFF");
}

std::span<const std::uint8_t> xnote::storage::sealed::image::view(sqlite3* db)
{
    sqlite3_int64 size = 0;
    const unsigned char* data = sqlite3_serialize(db, "main", &size, SQLITE_SERIALIZE_NOCOPY);

    if (!data || size <= 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "the image cannot be read in place");
    if (static_cast<std::uint64_t>(size) > xnote::storage::sealed::IMAGE_MAX) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageTooLarge, "image over 1 GiB");
    return {data, static_cast<std::size_t>(size)};
}

std::int64_t xnote::storage::sealed::image::changes(sqlite3* db) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3.h stays out of the header)
{
    return sqlite3_total_changes64(db);
}
