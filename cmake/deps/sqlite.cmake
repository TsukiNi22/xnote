# SQLite 3.54.1 (third_party/sqlite, public domain): storage engine of the bases, FTS5 for the search
add_library(xnote_sqlite STATIC
    ${CMAKE_SOURCE_DIR}/third_party/sqlite/sqlite3.c
)
add_library(xnote::sqlite ALIAS xnote_sqlite)
target_include_directories(xnote_sqlite SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/sqlite)
target_compile_definitions(xnote_sqlite PRIVATE
    SQLITE_DQS=0 # string literals in single quotes only
    SQLITE_ENABLE_FTS5
    SQLITE_THREADSAFE=1
    SQLITE_DEFAULT_FOREIGN_KEYS=1
    SQLITE_DEFAULT_MEMSTATUS=0
    SQLITE_DEFAULT_WAL_SYNCHRONOUS=1 # NORMAL in WAL mode
    SQLITE_SECURE_DELETE # deleted content overwritten with zeros
    SQLITE_TEMP_STORE=3 # temporary tables and indexes in memory only
    SQLITE_OMIT_LOAD_EXTENSION # no code loaded from a file
    SQLITE_OMIT_DEPRECATED
    SQLITE_OMIT_SHARED_CACHE
    SQLITE_USE_URI=0
    SQLITE_LIKE_DOESNT_MATCH_BLOBS
)
target_compile_options(xnote_sqlite PRIVATE
    -w # third-party code: no warning
    -g0
    $<IF:$<CONFIG:Optimized>,-O2,-O1> # little debug value, faster tests
)
if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(xnote_sqlite PUBLIC Threads::Threads m)
endif()
