# Tests of the module storage (xnote::storage), from tests/ (no GLOB); its task adds each new test file here
set(TESTS_STORAGE
    xnote/storage/Schema.cpp
    xnote/storage/Base.cpp
    xnote/storage/Repository.cpp
    xnote/storage/BaseWorker.cpp
    # Sealed base
    xnote/storage/sealed/Format.cpp
    xnote/storage/sealed/Allocator.cpp
    xnote/storage/sealed/SealedFile.cpp
    xnote/storage/sealed/SealedBase.cpp
    # Blobs
    xnote/storage/blobs/Digest.cpp
    xnote/storage/blobs/Sniff.cpp
    xnote/storage/blobs/BlobService.cpp
    xnote/storage/blobs/BlobShred.cpp
)
