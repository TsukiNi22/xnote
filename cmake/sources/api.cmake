# Module api (xnote::api): JSON handlers per resource, validation, error mapping
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_API
    src/xnote/api/RecordRoutes.cpp
    src/xnote/api/NotebookRoutes.cpp
    src/xnote/api/Bases.cpp
    src/xnote/api/BasesBody.cpp
    src/xnote/api/Install.cpp
    src/xnote/api/Settings.cpp
    src/xnote/api/WorkerStore.cpp
    src/xnote/api/Errors.cpp
    src/xnote/api/Wire.cpp
    src/xnote/api/Blobs.cpp
    src/xnote/api/Json.cpp
    src/xnote/api/Api.cpp
    src/xnote/api/HistoryTools.cpp
    src/xnote/api/GraphRoutes.cpp
    src/xnote/api/HistoryRoutes.cpp
    src/xnote/api/BackgroundJob.cpp
    src/xnote/api/TablesRoutes.cpp
    src/xnote/api/SearchRoutes.cpp
    src/xnote/api/CompleteRoutes.cpp
)
