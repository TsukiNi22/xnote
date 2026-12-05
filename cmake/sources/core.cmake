# Module core (xnote::core): App (role, run, stop), service registry, CLI, event bus
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_CORE
    # Entry
    src/xnote/core/App-init.cpp

    # Main
    src/xnote/core/App.cpp
    src/xnote/core/App-run.cpp
    src/xnote/core/App-tty.cpp
    src/xnote/core/Signals.cpp
    src/xnote/core/Licenses.cpp
    src/xnote/core/BaseStore.cpp
    src/xnote/core/OpenBase.cpp
    src/xnote/core/BaseOpener.cpp
    src/xnote/core/Roots.cpp

    # Second launch, front-end, one wiring for the window, the terminal and the address
    src/xnote/core/Handoff.cpp
    src/xnote/core/Front.cpp
    src/xnote/core/Wiring.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_CORE src/xnote/core/windows/HandoffLock.cpp)
else()
    list(APPEND SRC_CORE src/xnote/core/linux/HandoffLock.cpp)
endif()
