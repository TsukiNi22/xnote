# Module window (xnote::window): WebKitGTK, WebView2, Chromium --app and browser backends
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_WINDOW
    # Browser (the default browser, whichever the system)
    src/xnote/window/Browser.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_WINDOW
        src/xnote/window/windows/OpenUrl.cpp
    )
else()
    list(APPEND SRC_WINDOW
        src/xnote/window/linux/OpenUrl.cpp
    )
endif()
