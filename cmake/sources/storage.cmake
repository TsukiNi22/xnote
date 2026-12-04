# Module storage (xnote::storage): base folder, schema and migrations, records, revisions, blobs, sealed bases
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_STORAGE
    src/xnote/storage/Sql.cpp
    src/xnote/storage/Schema.cpp
    src/xnote/storage/Base.cpp
    src/xnote/storage/Repository.cpp
    src/xnote/storage/BaseWorker.cpp
)
