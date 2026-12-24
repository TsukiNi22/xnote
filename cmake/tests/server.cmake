# Tests of the module server (xnote::server), from tests/ (no GLOB); its task adds each new test file here
set(TESTS_SERVER
    xnote/server/Router.cpp
    xnote/server/Access.cpp
    xnote/server/EventHub.cpp
    xnote/server/Server.cpp
    xnote/server/wire/Errors.cpp
    xnote/server/wire/Json.cpp
    xnote/server/Pake.cpp
    xnote/server/Tunnel.cpp
    xnote/server/InputFuzz.cpp
)
