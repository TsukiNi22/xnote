# Module ui (xnote::ui): embedded web/ pack, --web-dir in Debug builds
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_UI
    src/xnote/ui/Assets.cpp
    src/xnote/ui/Mime.cpp
)

# Web pack: web/ gzipped and linked by .incbin (docs/dev/ARCHITECTURE.md section 8)
# Generated when CMake configures (a change of web/ configures again), not by a build rule: the unit tests list SRC_SHARED
# from another directory, where the output of a custom command is not visible
enable_language(ASM)
set(XNOTE_WEB_DIR ${CMAKE_SOURCE_DIR}/web CACHE PATH "Web UI embedded in the binary")
set(UI_PACK_DIR ${CMAKE_BINARY_DIR}/generated/ui)
if(WIN32)
    set(UI_PACK_FORMAT pe)
else()
    set(UI_PACK_FORMAT elf)
endif()
file(GLOB_RECURSE UI_WEB_FILES CONFIGURE_DEPENDS ${XNOTE_WEB_DIR}/*)
list(FILTER UI_WEB_FILES EXCLUDE REGEX "^${XNOTE_WEB_DIR}/(tests/|[^/]*\\.md$)") # as the exclusions of the script
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${UI_WEB_FILES} ${CMAKE_SOURCE_DIR}/cmake/scripts/embed_assets.py)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/scripts/embed_assets.py --web ${XNOTE_WEB_DIR} --out ${UI_PACK_DIR} --format ${UI_PACK_FORMAT}
    RESULT_VARIABLE UI_PACK_RESULT
    OUTPUT_VARIABLE UI_PACK_OUTPUT
    ERROR_VARIABLE UI_PACK_ERROR
)
if(NOT UI_PACK_RESULT EQUAL 0)
    message(FATAL_ERROR "embed_assets.py failed (${UI_PACK_RESULT}): ${UI_PACK_ERROR}")
endif()
string(STRIP "${UI_PACK_OUTPUT}" UI_PACK_OUTPUT)
message(STATUS "${UI_PACK_OUTPUT}")

# Relative to the source folder: the unit tests prepend it to every path of SRC_SHARED
file(RELATIVE_PATH UI_PACK_REL ${CMAKE_SOURCE_DIR} ${UI_PACK_DIR})
list(APPEND SRC_UI
    ${UI_PACK_REL}/assets_pack.S
    ${UI_PACK_REL}/assets_index.cpp
)
