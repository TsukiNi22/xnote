# Module server (xnote::server): HTTP, launch ticket, router, SSE, assets, E2E transport
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_SERVER
    src/xnote/server/EventStream.cpp
    src/xnote/server/EventHub.cpp
    src/xnote/server/Access.cpp
    src/xnote/server/Router.cpp
    src/xnote/server/Server.cpp
    # Errors to responses, JSON
    src/xnote/server/wire/Errors.cpp
    src/xnote/server/wire/Json.cpp
    # Server mode: CPace pairing, sealed tunnel, the second listener
    src/xnote/server/e2e/Pake.cpp
    src/xnote/server/e2e/Envelope.cpp
    src/xnote/server/e2e/Pairing.cpp
    src/xnote/server/e2e/Tunnel.cpp
    src/xnote/server/e2e/Remote.cpp
    src/xnote/server/e2e/Invite.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_SERVER
        src/xnote/server/platform/windows/Interfaces.cpp
        src/xnote/server/platform/windows/Listen.cpp
    )
else()
    list(APPEND SRC_SERVER
        src/xnote/server/platform/linux/Interfaces.cpp
        src/xnote/server/platform/linux/Listen.cpp
    )
endif()
