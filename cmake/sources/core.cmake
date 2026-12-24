# Module core (xnote::core): App (role, run, stop), service registry, CLI, event bus
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_CORE
    # Entry
    src/xnote/core/app/App-init.cpp

    # Main
    src/xnote/core/app/App.cpp
    src/xnote/core/app/App-run.cpp
    src/xnote/core/app/App-tty.cpp
    src/xnote/core/Licenses.cpp
    src/xnote/core/base/BaseStore.cpp
    src/xnote/core/base/OpenBase.cpp
    src/xnote/core/base/BaseOpener.cpp
    src/xnote/core/base/Roots.cpp
    src/xnote/core/json/Doc.cpp

    # Second launch, front-end, one wiring for the window, the terminal and the address
    src/xnote/core/app/Handoff.cpp
    src/xnote/core/app/Front.cpp
    src/xnote/core/app/Wiring.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_CORE
        src/xnote/core/platform/windows/HandoffLock.cpp
        src/xnote/core/platform/windows/Signals.cpp
        src/xnote/core/platform/windows/Console.cpp
    )
else()
    list(APPEND SRC_CORE
        src/xnote/core/platform/linux/HandoffLock.cpp
        src/xnote/core/platform/linux/Signals.cpp
        src/xnote/core/platform/linux/Console.cpp
    )
endif()
