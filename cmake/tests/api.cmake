# Tests of the module api (xnote::api), from tests/ (no GLOB); its task adds each new test file here
set(TESTS_API
    xnote/api/wire/Json.cpp
    xnote/api/wire/Errors.cpp
    xnote/api/wire/Wire.cpp
    xnote/api/Api.cpp
    xnote/api/routes/BasesBody.cpp
    xnote/api/routes/Bases.cpp
    xnote/api/routes/Install.cpp
    xnote/api/routes/NetworkRoutes.cpp
    xnote/api/routes/RemoteRoutes.cpp
    xnote/api/routes/NotebookRoutes.cpp
    xnote/api/routes/Blobs.cpp
    xnote/api/routes/TablesRoutes.cpp
)
