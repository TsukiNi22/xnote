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
##  @file Sql.hpp

File Description:
##  SQLite helpers of the storage: prepared statement, transaction, error codes
\**************************************************************/

#ifndef SQL_H
    #define SQL_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard, _noreturn
    #include <string_view>     // std::string_view
    #include <filesystem>      // std::filesystem::path
    #include <cstdint>         // std::int64_t
    #include <chrono>          // std::chrono::system_clock
    #include <string>          // std::string

//----------------------------------------------------------------//
/* STRUCT */

struct sqlite3;
struct sqlite3_stmt;

namespace xnote::storage { // namespace start

class Base;

//----------------------------------------------------------------//
/* FUNCTION */

namespace sql { // namespace start

_hot _nodiscard sqlite3* readable(const xnote::storage::Base& base); // its handle (StorageBaseClosed)
_hot _nodiscard sqlite3* writable(const xnote::storage::Base& base); // its handle (StorageBaseClosed, StorageReadOnly)
_cold void exec(sqlite3* db, const std::string_view sql); // statements without result (StorageSql)
_cold _noreturn void raise(sqlite3* db, const int rc); // throw the code of rc: StorageBaseInvalid, StorageReadOnly, StorageSql
_cold _nodiscard std::string utf8(const std::filesystem::path& path); // the path for SQLite (UTF-8 on every platform)
_hot _nodiscard inline std::int64_t now(void) {return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();}; // unix time (ms)

} // namespace end

//----------------------------------------------------------------//
/* CLASS */

// One prepared statement, finalized on destruction; the indexes of bind() start at 1, the columns at 0
class Statement {
    private:
        sqlite3* _db = nullptr;
        sqlite3_stmt* _stmt = nullptr;

    public:
        // ---------- Pre-Function -------- //
        _hot bool step(void); // true = a row is ready, false = done
        _hot void reset(void); // run it again (the bindings stay)
        _hot void bind(const int index, const std::string_view text);
        _hot void bind(const int index, const std::int64_t value);
        _hot _nodiscard std::string text(const int column) const;
        _hot _nodiscard std::int64_t integer(const int column) const;

        // ------------ Operator ---------- //
        Statement& operator=(const Statement& other) = delete;
        Statement& operator=(Statement&& other) = delete;

        // ---------- Constructor --------- //
        Statement(sqlite3* db, const std::string_view sql); // StorageSql

        Statement(const Statement& other) = delete;
        Statement(Statement&& other) = delete;

        // ----------- Destructor --------- //
        ~Statement() noexcept;
};

// BEGIN IMMEDIATE (the write lock at once), rolled back on destruction unless committed
class Transaction {
    private:
        sqlite3* _db = nullptr;
        bool _done = false;
        bool _nested = false; // opened inside another transaction (a batch): nothing to begin, commit or roll back here

    public:
        // ---------- Pre-Function -------- //
        _hot void commit(void);

        // ------------ Operator ---------- //
        Transaction& operator=(const Transaction& other) = delete;
        Transaction& operator=(Transaction&& other) = delete;

        // ---------- Constructor --------- //
        Transaction(sqlite3* db);

        Transaction(const Transaction& other) = delete;
        Transaction(Transaction&& other) = delete;

        // ----------- Destructor --------- //
        ~Transaction() noexcept;
};

} // namespace end
#endif /* SQL_H */
