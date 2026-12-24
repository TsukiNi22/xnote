# Module install (xnote::install): wizard, role detection, binary copy, picker, aliases, settings lock
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_INSTALL
    src/xnote/install/Levels.cpp
    src/xnote/install/Aliases.cpp
    src/xnote/install/Discovery.cpp
    src/xnote/install/BaseCatalog.cpp
    src/xnote/install/wizard/Roles.cpp
    src/xnote/install/wizard/Targets.cpp
    src/xnote/install/wizard/Wizard.cpp
    src/xnote/install/wizard/Launch.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_INSTALL
        src/xnote/install/platform/windows/Drives.cpp
        src/xnote/install/platform/windows/Files.cpp
        src/xnote/install/platform/windows/Launch.cpp
    )
else()
    list(APPEND SRC_INSTALL
        src/xnote/install/platform/linux/Drives.cpp
        src/xnote/install/platform/linux/Files.cpp
        src/xnote/install/platform/linux/Launch.cpp
    )
endif()
