# Module tty (xnote::tty): terminal screens, keys, mouse, styles
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_TTY
    # Text and drawing
    src/xnote/tty/Text.cpp
    src/xnote/tty/Grid.cpp
    src/xnote/tty/Painter.cpp
    src/xnote/tty/Strings.cpp

    # Keys
    src/xnote/tty/KeyParser.cpp
    src/xnote/tty/Panic.cpp

    # Screens
    src/xnote/tty/TextEditor.cpp
    src/xnote/tty/Tty.cpp
    src/xnote/tty/Tty-draw.cpp
    src/xnote/tty/Tty-install.cpp

    # Terminal and editor
    src/xnote/tty/Terminal.cpp
    src/xnote/tty/Editor.cpp
)

# Platform files: one per system, same functions
if(WIN32)
    list(APPEND SRC_TTY
        src/xnote/tty/windows/Terminal.cpp
        src/xnote/tty/windows/Editor.cpp
    )
else()
    list(APPEND SRC_TTY
        src/xnote/tty/linux/Terminal.cpp
        src/xnote/tty/linux/Editor.cpp
    )
endif()
