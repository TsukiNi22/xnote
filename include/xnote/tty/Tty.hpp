/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Tty.hpp

File Description:
##  The terminal UI: screens (picker, unlock, pages, reader, editor, settings, help), keys, panic, on the services of the web UI
\**************************************************************/

#ifndef TTY_H
    #define TTY_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>                    // _cold, _hot, _nodiscard
    #include "../install/BaseCatalog.hpp"         // xnote::install::BaseCatalog
    #include "../crypto/SecureBuffer.hpp"         // xnote::crypto::SecureBuffer
    #include "../api/IRecordStore.hpp"            // xnote::api::IRecordStore
    #include "../api/ApiType.hpp"                 // xnote::api::BaseInfo
    #include "TextEditor.hpp"                     // xnote::tty::TextEditor
    #include "KeyParser.hpp"                      // xnote::tty::KeyParser
    #include "ITerminal.hpp"                      // xnote::tty::ITerminal
    #include "Painter.hpp"                        // xnote::tty::Painter
    #include "TtyType.hpp"                        // Style, Lang, Key
    #include "Panic.hpp"                          // xnote::tty::PanicKeys
    #include "Grid.hpp"                           // xnote::tty::Grid
    #include <functional>                         // std::function
    #include <optional>                           // std::optional
    #include <cstddef>                            // std::size_t
    #include <chrono>                             // std::chrono::steady_clock
    #include <string>                             // std::string
    #include <vector>                             // std::vector
    #include <map>                                // std::map

namespace xnote::tty { // namespace start
//----------------------------------------------------------------//
/* ENUM */

enum class Screen: std::uint8_t {
    Picker,
    Unlock,
    Pages,
    Reader,
    Editor,
    Settings,
    Help,
};

//----------------------------------------------------------------//
/* STRUCT */

// A base the app holds open from the start (the one of the command line, the demo): its store is already there
struct Held {
    xnote::api::BaseInfo info;
    xnote::api::IRecordStore* store = nullptr;
};

// What the terminal UI calls: the same services as the web routes. Every function but the catalog is optional
struct Services {
    xnote::install::BaseCatalog* catalog = nullptr;
    std::vector<xnote::tty::Held> held;
    std::function<void(const xnote::install::OpenedBase&)> opened; // a base of the catalog was opened or unlocked here: the API and the guard take it
    std::function<void(const std::string&)> lock; // lock one of them (the API: registry, opener, event, guard)
    std::function<bool(void)> armed; // a sealed or sensitive base is unlocked: the panic key works
    std::function<void(void)> panic; // the guard's panic (the wipe of every base)
    std::function<void(void)> touch; // a key was pressed: the idle deadline of the guard moves
    std::function<void(void)> beat; // the UI is alive (each pass of the loop): the heartbeat of the guard, the role of the page's POST /heartbeat
    std::function<bool(void)> wiped; // a wipe ran, from any trigger: the screen is erased and the UI ends
    std::function<bool(void)> stopped; // the app was asked to stop (a signal): the UI ends
    std::function<std::string(const std::string&)> external; // edit a text in $EDITOR (Open bases only); empty function: the in-terminal editor
    std::function<std::chrono::steady_clock::time_point(void)> now; // the clock of the panic key; empty: steady_clock
    std::string launchBase; // id of the encrypted base of the command line: its unlock opens at once
    std::string address; // the address of the web UI, empty when no server runs
};

struct Config {
    xnote::tty::Style style = xnote::tty::Style::Rounded;
    xnote::tty::Lang lang = xnote::tty::Lang::En;
    bool dark = true;
    bool mouse = true;
};

//----------------------------------------------------------------//
/* CLASS */

// One screen at a time, drawn on a grid, shown row by row when it changed. run() blocks until quit, a wipe or a stop;
// handle() and draw() let the tests drive it with a fake terminal and no loop
class Tty {
    private:
        struct Row { // one line of the picker
            std::string id;
            std::string name;
            std::string mode;
            int level = 0;
            int state = 0; // 0 open, 1 locked, 2 unlocked, 3 refused
            bool held = false;
        };
        struct PageRow {
            std::string id;
            std::string title;
            std::string folder;
        };
        struct Session { // a base opened here
            xnote::api::BaseInfo info;
            xnote::api::IRecordStore* store = nullptr;
            bool catalog = false; // opened through the catalog: locked through it
        };
        struct Message {
            std::string text;
            xnote::tty::Tone tone = xnote::tty::Tone::Info;
        };

        xnote::tty::ITerminal& _terminal;
        xnote::tty::Services _services;
        xnote::tty::Config _config;
        xnote::tty::KeyParser _parser;
        xnote::tty::PanicKeys _panic;
        xnote::tty::Grid _grid;
        std::vector<std::string> _shown; // the rows on the terminal now
        xnote::tty::Size _size;
        xnote::tty::Depth _depth = xnote::tty::Depth::TrueColor;

        xnote::tty::Screen _screen = xnote::tty::Screen::Picker;
        xnote::tty::Screen _before = xnote::tty::Screen::Picker; // where Help and Settings return
        bool _quit = false;
        bool _quitAsked = false;
        bool _wiped = false;
        std::optional<xnote::tty::Tty::Message> _message;

        std::vector<xnote::tty::Tty::Row> _rows;
        std::size_t _pick = 0;
        std::size_t _top = 0;
        xnote::tty::Rect _list; // where the list was drawn: the mouse maps its clicks
        std::size_t _clickedRow = static_cast<std::size_t>(-1);

        std::map<std::string, xnote::tty::Tty::Session> _sessions;
        std::string _current; // id of the base on show
        std::vector<xnote::tty::Tty::PageRow> _pages;
        std::string _filter;
        bool _filtering = false;
        std::size_t _pageTop = 0;
        std::string _pageId;
        std::string _body; // the page being read
        std::size_t _scroll = 0;
        std::vector<std::string> _wrapped;
        int _wrappedWidth = 0;

        xnote::tty::TextEditor _editor;
        std::string _editId; // empty: a new page
        std::uint64_t _editRev = 0;
        bool _editReturn = false; // back to the reader (true) or the list

        std::string _target; // the base being unlocked
        xnote::crypto::SecureBuffer _pass; // the passphrase being typed: the only place it exists
        std::size_t _passChars = 0;
        bool _unlocking = false;
        std::size_t _setting = 0;

        // ---------- Pre-Function -------- //
        /* tools */
        _hot _nodiscard std::string tr_(const std::string_view key) const;
        _hot _nodiscard std::string tr_(const std::string_view key, const std::vector<std::pair<std::string, std::string>>& values) const;
        _cold void say_(const std::string& text, const xnote::tty::Tone tone);
        _cold void go_(const xnote::tty::Screen screen);
        _hot _nodiscard std::chrono::steady_clock::time_point now_(void) const;
        _cold _nodiscard bool mono_(void) const;
        _cold _nodiscard xnote::tty::Tty::Session* session_(void); // the base on show, none if lost
        _cold void present_(const bool full); // the grid to the terminal: the rows that changed

        /* picker */
        _cold void refresh_(void); // the rows: held bases, then the catalog
        _cold void enter_(const xnote::tty::Tty::Row& row);
        _cold void startUnlock_(const std::string& id);
        _cold void submitUnlock_(void);
        _cold void adopt_(const xnote::install::OpenedBase& opened, const bool catalog);
        _cold void openSession_(const std::string& id);

        /* pages */
        _cold void reload_(void);
        _cold _nodiscard std::vector<std::size_t> visible_(void) const; // indexes of _pages that match the filter
        _cold void read_(const std::string& id);
        _cold void beginEdit_(const bool fresh);
        _cold void finishEdit_(const std::string& text);
        _cold void lock_(void);
        _cold void lost_(const std::string& why);

        /* keys */
        _hot void key_(const xnote::tty::Key& key);
        _hot void mouse_(const xnote::tty::Key& key);
        _hot void move_(const int delta, const std::size_t count, std::size_t& pick);
        _hot void picker_(const xnote::tty::Key& key);
        _hot void unlock_(const xnote::tty::Key& key);
        _hot void pages_(const xnote::tty::Key& key);
        _hot void reader_(const xnote::tty::Key& key);
        _hot void editor_(const xnote::tty::Key& key);
        _hot void settings_(const xnote::tty::Key& key);
        _cold void wipeScreen_(void); // the panic sequence: screen and scrollback erased, the terminal reset

        /* drawing */
        _cold void body_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawPicker_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawUnlock_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawPages_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawReader_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawEditor_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawSettings_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold void drawHelp_(const xnote::tty::Painter& painter, const xnote::tty::Rect& rect);
        _cold _nodiscard std::vector<xnote::tty::Hint> hints_(void) const;
        _cold _nodiscard std::string label_(void) const;

    public:
        // ---------- Pre-Function -------- //
        _cold void run(void); // enter the terminal, loop, leave it; an unexpected exception leaves the terminal first
        _hot void handle(const xnote::tty::Key& key); // one key (the tests; the loop calls it)
        _hot void feed(const std::string_view bytes); // bytes as read from a terminal
        _cold void draw(void); // build the grid of the current screen (no output)
        _cold void tick(void); // look at wipe, stop, resize; draws when needed

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline const xnote::tty::Grid& grid(void) const     {return this->_grid;};
        _cold _nodiscard inline xnote::tty::Screen screen(void) const        {return this->_screen;};
        _cold _nodiscard inline bool done(void) const                        {return this->_quit;};
        _cold _nodiscard inline bool wiped(void) const                       {return this->_wiped;};
        _cold _nodiscard inline const xnote::tty::Config& config(void) const {return this->_config;};
        _cold _nodiscard inline std::string current(void) const              {return this->_current;};

        // ------------ Operator ---------- //
        Tty& operator=(const Tty& other) = delete;
        Tty& operator=(Tty&& other) = delete;

        // ---------- Constructor --------- //
        Tty(xnote::tty::ITerminal& terminal, xnote::tty::Services services, const xnote::tty::Config& config);
        Tty(const Tty& other) = delete;
        Tty(Tty&& other) = delete;

        // ----------- Destructor --------- //
        ~Tty();
};

} // namespace end
#endif /* TTY_H */
