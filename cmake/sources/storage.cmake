# Module storage (xnote::storage): base folder, schema and migrations, records, revisions, blobs, sealed bases
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_STORAGE
    src/xnote/storage/Sql.cpp
    src/xnote/storage/Schema.cpp
    src/xnote/storage/Base.cpp
    src/xnote/storage/Repository.cpp
    src/xnote/storage/BaseWorker.cpp
    src/xnote/storage/History.cpp
    # Sealed base
    src/xnote/storage/sealed/File.cpp
    src/xnote/storage/sealed/Format.cpp
    src/xnote/storage/sealed/Allocator.cpp
    src/xnote/storage/sealed/Image.cpp
    src/xnote/storage/sealed/SealedFile.cpp
    # Blobs
    src/xnote/storage/blobs/Sniff.cpp
    src/xnote/storage/blobs/BlobShred.cpp
    src/xnote/storage/blobs/Digest.cpp
    src/xnote/storage/blobs/BlobFile.cpp
    src/xnote/storage/blobs/BlobUpload.cpp
    src/xnote/storage/blobs/BlobStore.cpp
    src/xnote/storage/blobs/BlobTable.cpp
    src/xnote/storage/blobs/BlobService.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_STORAGE
        src/xnote/storage/platform/windows/SealedFileIo.cpp
        src/xnote/storage/platform/windows/BaseLock.cpp
    )
else()
    list(APPEND SRC_STORAGE
        src/xnote/storage/platform/linux/SealedFileIo.cpp
        src/xnote/storage/platform/linux/BaseLock.cpp
    )
endif()
