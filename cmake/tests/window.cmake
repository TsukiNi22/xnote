# Tests of the module window (xnote::window), from tests/ (no GLOB); its task adds each new test file here
set(TESTS_WINDOW
    xnote/window/Browser.cpp
    xnote/window/OpenUrl.cpp
    xnote/window/Window.cpp
    xnote/window/Chromium.cpp
)

# Linux only: the WebKitGTK loader
if(NOT WIN32)
    list(APPEND TESTS_WINDOW
        xnote/window/WebKitGtk.cpp
    )
endif()

# Windows only (they run under wine in the MinGW build)
if(WIN32)
    list(APPEND TESTS_WINDOW
        xnote/window/platform/windows/Win32.cpp
        xnote/window/platform/windows/ChildProcess.cpp
        xnote/window/platform/windows/Candidates.cpp
    )
endif()
