# Module window (xnote::window): WebKitGTK, WebView2, Chromium --app and browser backends
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_WINDOW
    # Browser (the default browser, whichever the system)
    src/xnote/window/Browser.cpp
    # Choice of the backend, Chromium-like --app
    src/xnote/window/Window.cpp
    src/xnote/window/Chromium.cpp
    # Web address given to the system
    src/xnote/window/OpenUrl.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_WINDOW
        src/xnote/window/platform/windows/ChildProcess.cpp
        src/xnote/window/platform/windows/ProfileRoot.cpp
        src/xnote/window/platform/windows/Candidates.cpp
        src/xnote/window/platform/windows/Win32.cpp
        src/xnote/window/platform/windows/WebView2.cpp
    )
else()
    list(APPEND SRC_WINDOW
        src/xnote/window/platform/linux/ChildProcess.cpp
        src/xnote/window/platform/linux/ProfileRoot.cpp
        src/xnote/window/platform/linux/Candidates.cpp
        src/xnote/window/platform/linux/WebKitGtk.cpp
    )
endif()
