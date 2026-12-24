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
##  @file WebKitGtk.cpp

File Description:
##  Window on WebKitGTK loaded with dlopen: ephemeral context, one origin, GTK loop on the main thread (Linux)
\**************************************************************/

#define _Exception
#define _Attribute
#define _Encapsulation
#include <utils/utils.hpp>
#include "xnote/window/WebKitGtk.hpp"
#include "xnote/window/OpenUrl.hpp"
#include <string_view>
#include <dlfcn.h>
#include <cstdlib>
#include <utility>
#include <memory>
#include <atomic>
#include <string>
#include <vector>
#include <mutex>

namespace {
// Plain C types: the headers of GTK are never included, only the few functions below are taken from the libraries
using GType = unsigned long;
using Callback = void (*)(void);
using SourceFunc = int (*)(void*);

struct Symbols {
    // GLib
    void* (*loopNew)(void*, int) = nullptr;
    void (*loopRun)(void*) = nullptr;
    void (*loopQuit)(void*) = nullptr;
    void (*loopUnref)(void*) = nullptr;
    unsigned (*timeoutAdd)(unsigned, SourceFunc, void*) = nullptr;
    int (*contextInvoke)(void*, SourceFunc, void*) = nullptr;
    // GObject
    unsigned long (*signalConnect)(void*, const char*, Callback, void*, void*, int) = nullptr;
    void* (*objectNew)(GType, const char*, ...) = nullptr;
    void (*objectUnref)(void*) = nullptr;
    // GTK (4 or 3)
    int (*initCheck4)(void) = nullptr;
    int (*initCheck3)(int*, char***) = nullptr;
    void* (*windowNew4)(void) = nullptr;
    void* (*windowNew3)(int) = nullptr;
    void (*windowSetTitle)(void*, const char*) = nullptr;
    void (*windowSetDefaultSize)(void*, int, int) = nullptr;
    void (*windowSetChild)(void*, void*) = nullptr; // GTK 4
    void (*containerAdd)(void*, void*) = nullptr; // GTK 3
    void (*windowPresent)(void*) = nullptr;
    void (*windowDestroy4)(void*) = nullptr;
    void (*widgetDestroy3)(void*) = nullptr;
    void (*widgetShowAll3)(void*) = nullptr;
    // WebKit
    void* (*sessionNewEphemeral)(void) = nullptr; // 6.0
    GType (*webViewGetType)(void) = nullptr; // 6.0
    void* (*contextNewEphemeral)(void) = nullptr; // 4.1
    void* (*webViewNewWithContext)(void*) = nullptr; // 4.1
    void* (*webViewGetSettings)(void*) = nullptr;
    void (*settingsSetDeveloperExtras)(void*, int) = nullptr;
    void (*webViewLoadUri)(void*, const char*) = nullptr;
    void* (*decisionGetAction)(void*) = nullptr;
    void* (*actionGetRequest)(void*) = nullptr;
    const char* (*requestGetUri)(void*) = nullptr;
    void (*decisionIgnore)(void*) = nullptr;
};
} // namespace

struct xnote::window::WebKitGtkState {
    xnote::window::WindowOptions options;
    xnote::window::GtkLibraries libraries;
    Symbols api;
    std::string origin;
    void* window = nullptr; // main thread only
    void* view = nullptr;
    void* backing = nullptr; // the ephemeral network session (6.0) or web context (4.1)
    void* loop = nullptr; // guarded by mutex: close() runs on another thread
    std::vector<std::unique_ptr<utils::encapsulation::SharedObject>> libs; // closed with the window (the libraries stay: pinned)
    std::mutex mutex;
    std::atomic<bool> closed = false;
    std::atomic<bool> running = false;

    // A window that is gone (its destroy signal) or closed by the core: ends the loop, from any thread
    void quit(void) noexcept
    {
        std::lock_guard<std::mutex> lock(this->mutex);

        this->closed = true;
        if (this->loop != nullptr) this->api.loopQuit(this->loop);
    }
};

std::vector<xnote::window::GtkLibraries> xnote::window::default_gtk_libraries(void)
{
    return {
        {true, "libwebkitgtk-6.0.so.4", "libgtk-4.so.1", "libgobject-2.0.so.0", "libglib-2.0.so.0"},
        {false, "libwebkit2gtk-4.1.so.0", "libgtk-3.so.0", "libgobject-2.0.so.0", "libglib-2.0.so.0"},
    };
}

std::string xnote::window::origin_of(const std::string_view url)
{
    const std::size_t scheme = url.find("://");

    if (scheme == std::string_view::npos) return {};

    const std::size_t end = url.find_first_of("/?#", scheme + 3);
    const std::string_view origin = url.substr(0, end);

    return origin.size() > scheme + 3 ? std::string(origin) : std::string();
}

bool xnote::window::same_origin(const std::string_view origin, const std::string_view uri)
{
    if (uri == "about:blank") return true;
    if (origin.empty() || !uri.starts_with(origin)) return false;
    return uri.size() == origin.size() || uri[origin.size()] == '/' || uri[origin.size()] == '?' || uri[origin.size()] == '#';
}

// ---------------------------------------- callbacks (main thread, GTK loop) ----------------------------------------

// The window is gone (the user closed it): the loop ends
static void on_destroy(void*, void* data)
{
    xnote::window::WebKitGtkState* state = static_cast<xnote::window::WebKitGtkState*>(data);

    state->window = nullptr;
    state->view = nullptr;
    state->quit();
}

// decide-policy: only the origin of the core is shown (other links wait for the link handler), no new window
static int on_decide_policy(void*, void* decision, int type, void* data)
{
    xnote::window::WebKitGtkState* state = static_cast<xnote::window::WebKitGtkState*>(data);

    if (type == 1) { // WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION
        state->api.decisionIgnore(decision);
        return 1;
    }
    if (type == 0) { // WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION
        const char* uri = state->api.requestGetUri(state->api.actionGetRequest(state->api.decisionGetAction(decision)));

        if (uri == nullptr || !xnote::window::same_origin(state->origin, uri)) {
            state->api.decisionIgnore(decision);
            return 1;
        }
    }
    return 0;
}

// context-menu (the arguments differ between 4.1 and 6.0, none is used): no menu
static int on_context_menu(void*, void*, void*, void*)
{
    return 1;
}

// A timer of the loop: a close() that came before the loop ran
static int on_poll(void* data)
{
    xnote::window::WebKitGtkState* state = static_cast<xnote::window::WebKitGtkState*>(data);

    if (state->closed.load()) state->quit();
    return 1; // keep polling
}

// Raised on the main thread by focus()
static int on_present(void* data)
{
    xnote::window::WebKitGtkState* state = static_cast<xnote::window::WebKitGtkState*>(data);

    if (state->window != nullptr) state->api.windowPresent(state->window);
    return 0;
}

// ---------------------------------------- class ----------------------------------------

xnote::window::WebKitGtk::WebKitGtk(const xnote::window::WindowOptions& options, const std::vector<xnote::window::GtkLibraries>& libraries)
: _state{std::make_unique<xnote::window::WebKitGtkState>()}
{
    WebKitGtkState& state = *this->_state;
    bool loaded = false;

    state.options = options;
    #ifdef NDEBUG
        state.options.devtools = false; // Release: no inspector, whatever is asked
    #endif
    for (const xnote::window::GtkLibraries& set: libraries) {
        try {
            utils::encapsulation::SharedObject* glib = state.libs.emplace_back(std::make_unique<utils::encapsulation::SharedObject>(set.glib)).get();
            utils::encapsulation::SharedObject* gobject = state.libs.emplace_back(std::make_unique<utils::encapsulation::SharedObject>(set.gobject)).get();
            utils::encapsulation::SharedObject* gtk = state.libs.emplace_back(std::make_unique<utils::encapsulation::SharedObject>(set.gtk)).get();
            utils::encapsulation::SharedObject* webkit = state.libs.emplace_back(std::make_unique<utils::encapsulation::SharedObject>(set.webkit)).get();
            Symbols& api = state.api;

            api = Symbols{};
            api.loopNew = glib->loadFunction<void* (*)(void*, int)>("g_main_loop_new");
            api.loopRun = glib->loadFunction<void (*)(void*)>("g_main_loop_run");
            api.loopQuit = glib->loadFunction<void (*)(void*)>("g_main_loop_quit");
            api.loopUnref = glib->loadFunction<void (*)(void*)>("g_main_loop_unref");
            api.timeoutAdd = glib->loadFunction<unsigned (*)(unsigned, SourceFunc, void*)>("g_timeout_add");
            api.contextInvoke = glib->loadFunction<int (*)(void*, SourceFunc, void*)>("g_main_context_invoke");
            api.signalConnect = gobject->loadFunction<unsigned long (*)(void*, const char*, Callback, void*, void*, int)>("g_signal_connect_data");
            api.objectNew = gobject->loadFunction<void* (*)(GType, const char*, ...)>("g_object_new");
            api.objectUnref = gobject->loadFunction<void (*)(void*)>("g_object_unref");
            api.windowSetTitle = gtk->loadFunction<void (*)(void*, const char*)>("gtk_window_set_title");
            api.windowSetDefaultSize = gtk->loadFunction<void (*)(void*, int, int)>("gtk_window_set_default_size");
            api.windowPresent = gtk->loadFunction<void (*)(void*)>("gtk_window_present");
            if (set.gtk4) {
                api.initCheck4 = gtk->loadFunction<int (*)(void)>("gtk_init_check");
                api.windowNew4 = gtk->loadFunction<void* (*)(void)>("gtk_window_new");
                api.windowSetChild = gtk->loadFunction<void (*)(void*, void*)>("gtk_window_set_child");
                api.windowDestroy4 = gtk->loadFunction<void (*)(void*)>("gtk_window_destroy");
                api.sessionNewEphemeral = webkit->loadFunction<void* (*)(void)>("webkit_network_session_new_ephemeral");
                api.webViewGetType = webkit->loadFunction<GType (*)(void)>("webkit_web_view_get_type");
            } else {
                api.initCheck3 = gtk->loadFunction<int (*)(int*, char***)>("gtk_init_check");
                api.windowNew3 = gtk->loadFunction<void* (*)(int)>("gtk_window_new");
                api.containerAdd = gtk->loadFunction<void (*)(void*, void*)>("gtk_container_add");
                api.widgetDestroy3 = gtk->loadFunction<void (*)(void*)>("gtk_widget_destroy");
                api.widgetShowAll3 = gtk->loadFunction<void (*)(void*)>("gtk_widget_show_all");
                api.contextNewEphemeral = webkit->loadFunction<void* (*)(void)>("webkit_web_context_new_ephemeral");
                api.webViewNewWithContext = webkit->loadFunction<void* (*)(void*)>("webkit_web_view_new_with_context");
            }
            api.webViewGetSettings = webkit->loadFunction<void* (*)(void*)>("webkit_web_view_get_settings");
            api.settingsSetDeveloperExtras = webkit->loadFunction<void (*)(void*, int)>("webkit_settings_set_enable_developer_extras");
            api.webViewLoadUri = webkit->loadFunction<void (*)(void*, const char*)>("webkit_web_view_load_uri");
            api.decisionGetAction = webkit->loadFunction<void* (*)(void*)>("webkit_navigation_policy_decision_get_navigation_action");
            api.actionGetRequest = webkit->loadFunction<void* (*)(void*)>("webkit_navigation_action_get_request");
            api.requestGetUri = webkit->loadFunction<const char* (*)(void*)>("webkit_uri_request_get_uri");
            api.decisionIgnore = webkit->loadFunction<void (*)(void*)>("webkit_policy_decision_ignore");
            state.libraries = set;
            loaded = true;
            break;
        } catch (const utils::exception::IException&) { // this generation is not (fully) here: the next one
            state.libs.clear();
            continue;
        }
    }
    if (!loaded) throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowNoBackend, "WebKitGTK 6.0 or 4.1 is not installed");

    // No screen, no window: the chain goes on (GTK would abort)
    if (std::getenv("WAYLAND_DISPLAY") == nullptr && std::getenv("DISPLAY") == nullptr)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowNoBackend, "no display (WAYLAND_DISPLAY and DISPLAY are not set)");
    if (state.libraries.gtk4 ? state.api.initCheck4() == 0 : state.api.initCheck3(nullptr, nullptr) == 0)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowNoBackend, "GTK could not open the display");
}

xnote::window::WebKitGtk::WebKitGtk(const xnote::window::WindowOptions& options)
: WebKitGtk(options, xnote::window::default_gtk_libraries())
{
    /* Nothing */
}

void xnote::window::WebKitGtk::open(const std::string& url)
{
    WebKitGtkState& state = *this->_state;
    const Symbols& api = state.api;

    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");
    if (state.window != nullptr) return; // already open
    state.origin = xnote::window::origin_of(url);

    // The ephemeral part first: nothing is written on disk by this session
    if (state.libraries.gtk4) {
        state.backing = api.sessionNewEphemeral();
        state.view = api.objectNew(api.webViewGetType(), "network-session", state.backing, nullptr);
        state.window = api.windowNew4();
    } else {
        state.backing = api.contextNewEphemeral();
        state.view = api.webViewNewWithContext(state.backing);
        state.window = api.windowNew3(0);
    }
    if (state.backing == nullptr || state.view == nullptr || state.window == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "the WebKitGTK view could not be created");

    api.settingsSetDeveloperExtras(api.webViewGetSettings(state.view), state.options.devtools ? 1 : 0);
    api.windowSetTitle(state.window, state.options.title.c_str());
    api.windowSetDefaultSize(state.window, state.options.width, state.options.height);
    api.signalConnect(state.window, "destroy", reinterpret_cast<Callback>(on_destroy), &state, nullptr, 0);
    api.signalConnect(state.view, "decide-policy", reinterpret_cast<Callback>(on_decide_policy), &state, nullptr, 0);
    api.signalConnect(state.view, "context-menu", reinterpret_cast<Callback>(on_context_menu), &state, nullptr, 0);
    if (state.libraries.gtk4) {
        api.windowSetChild(state.window, state.view);
        api.windowPresent(state.window);
    } else {
        api.containerAdd(state.window, state.view);
        api.widgetShowAll3(state.window);
        api.windowPresent(state.window);
    }
    api.webViewLoadUri(state.view, url.c_str());
}

void xnote::window::WebKitGtk::wait(void)
{
    WebKitGtkState& state = *this->_state;
    const Symbols& api = state.api;

    if (state.window == nullptr) return; // not opened, or the user already closed it
    {
        std::lock_guard<std::mutex> lock(state.mutex);

        if (state.closed.load()) return;
        state.loop = api.loopNew(nullptr, 0);
    }
    state.running = true;
    api.timeoutAdd(250, on_poll, &state);
    api.loopRun(state.loop);
    state.running = false;
    {
        std::lock_guard<std::mutex> lock(state.mutex);

        api.loopUnref(state.loop);
        state.loop = nullptr;
    }
}

void xnote::window::WebKitGtk::close(void) noexcept // xstyle: ignore CPP-SINGLE-STATEMENT (the state is only complete in the .cpp)
{
    this->_state->quit(); // the window itself is destroyed by wait() (or the destructor), on the main thread
}

bool xnote::window::WebKitGtk::focus(void) noexcept
{
    WebKitGtkState& state = *this->_state;

    if (!state.running.load()) return false;
    state.api.contextInvoke(nullptr, on_present, &state);
    return true;
}

std::string xnote::window::WebKitGtk::name(void) const // xstyle: ignore CPP-SINGLE-STATEMENT (the state is only complete in the .cpp)
{
    return this->_state->libraries.gtk4 ? "webkitgtk-6.0" : "webkitgtk-4.1";
}

xnote::window::WebKitGtk::~WebKitGtk()
{
    WebKitGtkState& state = *this->_state;

    this->close();
    if (state.window != nullptr) { // main thread: the window and its view (a child) go; the signal clears the pointers
        void* window = state.window;

        if (state.libraries.gtk4) state.api.windowDestroy4(window);
        else state.api.widgetDestroy3(window);
    }
    if (state.backing != nullptr) state.api.objectUnref(state.backing);
}
