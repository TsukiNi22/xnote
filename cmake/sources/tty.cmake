# Module tty (xnote::tty): terminal screens, keys, mouse, styles
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_TTY
    # Text and drawing
    src/xnote/tty/term/Text.cpp
    src/xnote/tty/term/Grid.cpp
    src/xnote/tty/term/Painter.cpp
    src/xnote/tty/Strings.cpp

    # Keys
    src/xnote/tty/term/KeyParser.cpp
    src/xnote/tty/Panic.cpp

    # Screens
    src/xnote/tty/editor/TextEditor.cpp
    src/xnote/tty/Tty.cpp
    src/xnote/tty/Tty-draw.cpp
    src/xnote/tty/Tty-install.cpp

    # Terminal and editor
    src/xnote/tty/term/Terminal.cpp
    src/xnote/tty/editor/Editor.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_TTY
        src/xnote/tty/platform/windows/Terminal.cpp
        src/xnote/tty/platform/windows/Editor.cpp
    )
else()
    list(APPEND SRC_TTY
        src/xnote/tty/platform/linux/Terminal.cpp
        src/xnote/tty/platform/linux/Editor.cpp
    )
endif()
