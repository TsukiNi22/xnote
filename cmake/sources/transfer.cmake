# Module transfer (xnote::transfer): containers and data formats, import detection
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_TRANSFER
    src/xnote/transfer/container/Container.cpp
    src/xnote/transfer/container/Libarchive.cpp
    src/xnote/transfer/container/Sealed.cpp
    src/xnote/transfer/container/SevenZip.cpp
    src/xnote/transfer/format/Graph.cpp
    src/xnote/transfer/format/Native.cpp
    src/xnote/transfer/format/Pdf.cpp
    src/xnote/transfer/format/Text.cpp
    src/xnote/transfer/vault/Bitwarden.cpp
    src/xnote/transfer/vault/Csv.cpp
    src/xnote/transfer/vault/Item.cpp
    src/xnote/transfer/vault/Kdbx.cpp
    src/xnote/transfer/vault/Managers.cpp
    src/xnote/transfer/Detect.cpp
    src/xnote/transfer/Export.cpp
    src/xnote/transfer/Import.cpp
    src/xnote/transfer/TransferType.cpp
)
