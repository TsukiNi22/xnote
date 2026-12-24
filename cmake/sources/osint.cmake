# Module osint (xnote::osint): tool catalogue, PATH detection, runner, findings
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_OSINT
    src/xnote/osint/Answer.cpp
    src/xnote/osint/Lookups.cpp
    src/xnote/osint/Parsers.cpp
    src/xnote/osint/Tools.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_OSINT src/xnote/osint/platform/windows/Folder.cpp)
else()
    list(APPEND SRC_OSINT src/xnote/osint/platform/linux/Folder.cpp)
endif()
