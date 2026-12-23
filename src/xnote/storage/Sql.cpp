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
##  @file Sql.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <string_view>
#include <filesystem>
#include <sqlite3.h>
#include <cstdint>
#include <climits>
#include <string>

/* ------------------------------- helpers ------------------------------- */

sqlite3* xnote::storage::sql::readable(const xnote::storage::Base& base)
{
    if (!base.isOpen()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseClosed);
    return base.getHandle();
}

sqlite3* xnote::storage::sql::writable(const xnote::storage::Base& base)
{
    sqlite3* db = xnote::storage::sql::readable(base);

    if (base.isReadOnly()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly);
    return db;
}

void xnote::storage::sql::exec(sqlite3* db, const std::string_view sql)
{
    const std::string text(sql);
    const int rc = sqlite3_exec(db, text.c_str(), nullptr, nullptr, nullptr);

    if (rc != SQLITE_OK) _unlikely
        xnote::storage::sql::raise(db, rc);
}

void xnote::storage::sql::raise(sqlite3* db, const int rc)
{
    const int primary = rc & 0xff;
    const std::string info = std::string(sqlite3_errstr(rc)) + (db ? std::string(": ") + sqlite3_errmsg(db) : std::string());

    if (primary == SQLITE_CORRUPT || primary == SQLITE_NOTADB)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseInvalid, info);
    if (primary == SQLITE_READONLY)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageReadOnly, info);
    throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, info);
}

std::string xnote::storage::sql::utf8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();

    return std::string(text.begin(), text.end());
}

/* ------------------------------- Statement ------------------------------- */

xnote::storage::Statement::Statement(sqlite3* db, const std::string_view sql)
: _db{db}
{
    if (sql.size() > static_cast<std::size_t>(INT_MAX)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "statement too long");

    const int rc = sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &this->_stmt, nullptr);

    if (rc != SQLITE_OK) _unlikely
        xnote::storage::sql::raise(db, rc);
}

xnote::storage::Statement::~Statement() noexcept
{
    sqlite3_finalize(this->_stmt);
}

bool xnote::storage::Statement::step(void)
{
    const int rc = sqlite3_step(this->_stmt);

    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    xnote::storage::sql::raise(this->_db, rc);
}

void xnote::storage::Statement::reset(void) // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3.h stays out of the header)
{
    (void)sqlite3_reset(this->_stmt);
}

void xnote::storage::Statement::bind(const int index, const std::string_view text)
{
    if (text.size() > static_cast<std::size_t>(INT_MAX)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageSql, "value too long");

    const int rc = sqlite3_bind_text(this->_stmt, index, text.data(), static_cast<int>(text.size()), SQLITE_TRANSIENT);

    if (rc != SQLITE_OK) _unlikely
        xnote::storage::sql::raise(this->_db, rc);
}

void xnote::storage::Statement::bind(const int index, const std::int64_t value)
{
    const int rc = sqlite3_bind_int64(this->_stmt, index, static_cast<sqlite3_int64>(value));

    if (rc != SQLITE_OK) _unlikely
        xnote::storage::sql::raise(this->_db, rc);
}

std::string xnote::storage::Statement::text(const int column) const
{
    const unsigned char* text = sqlite3_column_text(this->_stmt, column);
    const int size = sqlite3_column_bytes(this->_stmt, column);

    if (!text) return {};
    return std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(size));
}

std::int64_t xnote::storage::Statement::integer(const int column) const // xstyle: ignore CPP-SINGLE-STATEMENT (sqlite3.h stays out of the header)
{
    return static_cast<std::int64_t>(sqlite3_column_int64(this->_stmt, column));
}

/* ------------------------------- Transaction ------------------------------- */

xnote::storage::Transaction::Transaction(sqlite3* db)
: _db{db}, _nested{sqlite3_get_autocommit(db) == 0}
{
    if (!this->_nested) xnote::storage::sql::exec(db, "BEGIN IMMEDIATE");
}

xnote::storage::Transaction::~Transaction() noexcept
{
    if (!this->_done && !this->_nested)
        (void)sqlite3_exec(this->_db, "ROLLBACK", nullptr, nullptr, nullptr);
}

void xnote::storage::Transaction::commit(void)
{
    if (!this->_nested) xnote::storage::sql::exec(this->_db, "COMMIT");
    this->_done = true;
}
