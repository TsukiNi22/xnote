# Module server (xnote::server): HTTP, launch ticket, router, SSE, assets, E2E transport
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_SERVER
    src/xnote/server/EventStream.cpp
    src/xnote/server/EventHub.cpp
    src/xnote/server/Access.cpp
    src/xnote/server/Router.cpp
    src/xnote/server/Server.cpp
)
