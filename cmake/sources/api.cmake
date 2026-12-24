# Module api (xnote::api): JSON handlers per resource, validation, error mapping
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_API
    src/xnote/api/routes/RecordRoutes.cpp
    src/xnote/api/routes/NotebookRoutes.cpp
    src/xnote/api/routes/Bases.cpp
    src/xnote/api/routes/BasesBody.cpp
    src/xnote/api/routes/Install.cpp
    src/xnote/api/routes/Settings.cpp
    src/xnote/api/WorkerStore.cpp
    src/xnote/api/wire/Errors.cpp
    src/xnote/api/wire/Wire.cpp
    src/xnote/api/routes/Blobs.cpp
    src/xnote/api/wire/Json.cpp
    src/xnote/api/Api.cpp
    src/xnote/api/routes/HistoryTools.cpp
    src/xnote/api/routes/GraphRoutes.cpp
    src/xnote/api/routes/TransferRoutes.cpp
    src/xnote/api/routes/VaultRoutes.cpp
    src/xnote/api/routes/NetworkRoutes.cpp
    src/xnote/api/routes/ProfilerRoutes.cpp
    src/xnote/api/routes/McpRoutes.cpp
    src/xnote/api/routes/HistoryRoutes.cpp
    src/xnote/api/BackgroundJob.cpp
    src/xnote/api/routes/TablesRoutes.cpp
    src/xnote/api/routes/SearchRoutes.cpp
    src/xnote/api/routes/CompleteRoutes.cpp
)
