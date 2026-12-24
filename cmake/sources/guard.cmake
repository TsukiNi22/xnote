# Module guard (xnote::guard): wipe triggers: panic, idle, unplug, sleep, heartbeat, failures, duress
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_GUARD
    # Wipe
    src/xnote/guard/Wipe.cpp
    src/xnote/guard/Destruct.cpp
    # Triggers
    src/xnote/guard/Unplug.cpp
    src/xnote/guard/System.cpp
    src/xnote/guard/Guard.cpp
)

# Platform files: one per system, same functions (suspended time, screen lock, device of a folder)
if(WIN32)
    list(APPEND SRC_GUARD
        src/xnote/guard/platform/windows/System.cpp
    )
else()
    list(APPEND SRC_GUARD
        src/xnote/guard/platform/linux/System.cpp
    )
endif()
