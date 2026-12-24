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
##  @file WebView2.cpp

File Description:
##  WebView2 window: COM API called directly, InPrivate, temp data folder wiped on close, navigation limited to the core's origin
\**************************************************************/

#include <wrl/client.h>
#include <windows.h> // before libutils (its _unused macro breaks winioctl.h)
#include <objbase.h>

// The SDK header of third_party/webview2, by a relative path: the module and the unit tests both compile this file
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#include "../../../../../third_party/webview2/WebView2.h"
#pragma GCC diagnostic pop

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/WebView2.hpp"
#include "xnote/window/OpenUrl.hpp"
#include "xnote/window/Win32.hpp"
#include <system_error>
#include <type_traits>
#include <filesystem>
#include <functional>
#include <fstream>
#include <atomic>
#include <string>
#include <vector>

namespace {
constexpr const wchar_t* CLASS_NAME = L"XnoteWebView2Window";
constexpr const wchar_t* FOLDER_PREFIX = L"xnote-wv2-";
constexpr DWORD ENVIRONMENT_TIMEOUT_MS = 30000; // runtime start (first launch after an update can be slow)

// A COM callback built from a function: the handlers of WebView2 are all "Invoke(args)"
template <class Handler, class... Args>
class Callback final: public Handler {
    private:
        std::atomic<ULONG> _references{1};
        std::function<HRESULT(Args...)> _function;
        const IID& _iid; // the header gives IID_<name>: MinGW has no usable __uuidof here

    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** object) override
        {
            if (object == nullptr) return E_POINTER;
            if (IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, this->_iid)) {
                *object = static_cast<Handler*>(this);
                this->AddRef();
                return S_OK;
            }
            *object = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef(void) override {return ++this->_references;};
        ULONG STDMETHODCALLTYPE Release(void) override
        {
            const ULONG count = --this->_references;

            if (count == 0) delete this;
            return count;
        }
        HRESULT STDMETHODCALLTYPE Invoke(Args... args) override {return this->_function(args...);};
        Callback(std::function<HRESULT(Args...)> function, const IID& iid): _function{std::move(function)}, _iid{iid} {}
};

template <class Handler, class... Args>
Microsoft::WRL::ComPtr<Handler> callback(const IID& iid, std::function<HRESULT(Args...)> function)
{
    Microsoft::WRL::ComPtr<Handler> result;

    result.Attach(new Callback<Handler, Args...>(std::move(function), iid));
    return result;
}

_nodiscard std::string hresult_text(const HRESULT code)
{
    char text[16] = {};

    snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(code));
    return text;
}

// Pumps the messages of this thread until the flag is set (or the time ends, or the window asks to quit)
_nodiscard bool pump_until(const std::atomic<bool>& done, const DWORD timeout)
{
    const ULONGLONG limit = GetTickCount64() + timeout;
    MSG message;

    while (!done.load()) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(message.wParam)); // leave it for wait()
                return false;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (done.load()) break;
        if (GetTickCount64() >= limit) return false;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
    }
    return true;
}

// Zeros then removes: the data of an InPrivate session is small, but its cache files may hold pages
void wipe_folder(const std::filesystem::path& folder) noexcept
{
    std::error_code error;

    if (folder.empty() || !std::filesystem::exists(folder, error)) return;
    for (int attempt = 0; attempt < 30; attempt++) { // the browser process lets go of its files a moment after the controller closed
        for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
            if (!it->is_regular_file(error)) continue;

            const std::uintmax_t size = it->file_size(error);
            std::ofstream file(it->path(), std::ios::binary | std::ios::in | std::ios::out);

            if (error || !file) continue;

            const std::string zeros(4096, '\0');

            for (std::uintmax_t done = 0; done < size && file; done += zeros.size())
                file.write(zeros.data(), static_cast<std::streamsize>(std::min<std::uintmax_t>(zeros.size(), size - done)));
        }
        error.clear();
        std::filesystem::remove_all(folder, error);
        if (!std::filesystem::exists(folder, error)) return;
        Sleep(100);
    }
}

// Folders left by a crash (the core killed): the owner process is gone, nothing is running in them
void sweep_old_folders(const std::filesystem::path& root) noexcept
{
    std::error_code error;

    for (std::filesystem::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
        const std::wstring name = it->path().filename().wstring();

        if (!it->is_directory(error) || name.rfind(FOLDER_PREFIX, 0) != 0) continue;

        const DWORD pid = static_cast<DWORD>(std::wcstoul(name.c_str() + std::wcslen(FOLDER_PREFIX), nullptr, 10));
        HANDLE owner = pid == 0 ? nullptr : OpenProcess(SYNCHRONIZE, FALSE, pid);

        if (owner != nullptr) { // still running (or the number was reused: left alone, a later start takes it)
            const bool alive = WaitForSingleObject(owner, 0) == WAIT_TIMEOUT;

            CloseHandle(owner);
            if (alive) continue;
        }
        wipe_folder(it->path());
    }
}

LRESULT CALLBACK window_procedure(HWND window, UINT message, WPARAM wide, LPARAM low)
{
    switch (message) {
        case WM_SIZE: {
            ICoreWebView2Controller* controller = reinterpret_cast<ICoreWebView2Controller*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            RECT bounds;

            if (controller != nullptr && GetClientRect(window, &bounds)) controller->put_Bounds(bounds);
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wide, low);
    }
}

_nodiscard bool register_class(void)
{
    static const bool done = []() {
        WNDCLASSEXW info = {};

        info.cbSize = sizeof(info);
        info.lpfnWndProc = window_procedure;
        info.hInstance = GetModuleHandleW(nullptr);
        info.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        info.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        info.lpszClassName = CLASS_NAME;
        return RegisterClassExW(&info) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    }();

    return done;
}

using CreateEnvironment = std::add_pointer_t<HRESULT STDAPICALLTYPE(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*)>;
using Fail = std::function<void(const std::string&)>; // cleans up the window, then throws

// The user data folder: a new one in the temp folder, wiped on close. `folder` is set before it is created, so the cleanup sees it
void create_data_folder(std::filesystem::path& folder, const Fail& fail)
{
    std::error_code error;
    const std::filesystem::path root = std::filesystem::temp_directory_path(error);

    if (error) _unlikely
        fail("no temp folder");
    sweep_old_folders(root);
    folder = root / (std::wstring(FOLDER_PREFIX) + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    std::filesystem::create_directories(folder, error);
    if (error) _unlikely
        fail("the data folder cannot be created");
}

_nodiscard HWND create_window(const xnote::window::WindowOptions& options, const Fail& fail)
{
    if (!register_class()) _unlikely
        fail("the window class cannot be registered");

    HWND window = CreateWindowExW(0, CLASS_NAME, xnote::window::widen(options.title).c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, options.width, options.height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);

    if (window == nullptr) _unlikely
        fail("the window cannot be created (error " + std::to_string(GetLastError()) + ")");
    return window;
}

// Asynchronous, as the controller: the messages are pumped meanwhile
_nodiscard Microsoft::WRL::ComPtr<ICoreWebView2Environment> create_environment(const CreateEnvironment create, const std::filesystem::path& folder, const Fail& fail)
{
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment;
    std::atomic<bool> environment_done{false};
    HRESULT environment_result = E_FAIL;
    const Microsoft::WRL::ComPtr<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler> environment_handler = callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, std::function<HRESULT(HRESULT, ICoreWebView2Environment*)>([&](HRESULT result, ICoreWebView2Environment* created) {
        environment_result = result;
        environment = created;
        environment_done = true;
        return S_OK;
    }));

    const HRESULT started = create(nullptr, folder.c_str(), nullptr, environment_handler.Get());

    if (FAILED(started)) _unlikely
        fail("the WebView2 environment failed to start " + hresult_text(started));
    if (!pump_until(environment_done, ENVIRONMENT_TIMEOUT_MS)) _unlikely
        fail("the WebView2 environment did not start");
    if (FAILED(environment_result) || !environment) _unlikely
        fail("the WebView2 environment failed " + hresult_text(environment_result));
    return environment;
}

_nodiscard Microsoft::WRL::ComPtr<ICoreWebView2Controller> create_controller(ICoreWebView2Environment* environment, HWND window, const Fail& fail)
{
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
    std::atomic<bool> controller_done{false};
    HRESULT controller_result = E_FAIL;
    const Microsoft::WRL::ComPtr<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler> controller_handler = callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, std::function<HRESULT(HRESULT, ICoreWebView2Controller*)>([&](HRESULT result, ICoreWebView2Controller* created) {
        controller_result = result;
        controller = created;
        controller_done = true;
        return S_OK;
    }));

    // InPrivate when the runtime is recent enough (Environment10); older: the plain controller, in the temp folder wiped on close
    Microsoft::WRL::ComPtr<ICoreWebView2Environment10> environment10;
    HRESULT started = E_FAIL;

    if (SUCCEEDED(environment->QueryInterface(IID_ICoreWebView2Environment10, reinterpret_cast<void**>(environment10.GetAddressOf())))) {
        Microsoft::WRL::ComPtr<ICoreWebView2ControllerOptions> controller_options;

        started = environment10->CreateCoreWebView2ControllerOptions(&controller_options);
        if (SUCCEEDED(started)) started = controller_options->put_IsInPrivateModeEnabled(TRUE);
        if (SUCCEEDED(started)) started = environment10->CreateCoreWebView2ControllerWithOptions(window, controller_options.Get(), controller_handler.Get());
    } else {
        started = environment->CreateCoreWebView2Controller(window, controller_handler.Get());
    }
    if (FAILED(started)) _unlikely
        fail("the WebView2 controller failed to start " + hresult_text(started));
    if (!pump_until(controller_done, ENVIRONMENT_TIMEOUT_MS)) _unlikely
        fail("the WebView2 controller did not start");
    if (FAILED(controller_result) || !controller) _unlikely
        fail("the WebView2 controller failed " + hresult_text(controller_result));
    return controller;
}

// Settings: no autofill, no saved password, no devtools or menu outside Debug, nothing that leaves the page
void apply_settings(ICoreWebView2* webview, const bool debug)
{
    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;

    if (FAILED(webview->get_Settings(&settings))) return;
    settings->put_AreDevToolsEnabled(debug ? TRUE : FALSE);
    settings->put_AreDefaultContextMenusEnabled(debug ? TRUE : FALSE);
    settings->put_IsStatusBarEnabled(FALSE);
    settings->put_IsZoomControlEnabled(FALSE);
    settings->put_IsBuiltInErrorPageEnabled(FALSE);
    settings->put_AreDefaultScriptDialogsEnabled(TRUE);

    Microsoft::WRL::ComPtr<ICoreWebView2Settings3> settings3;
    Microsoft::WRL::ComPtr<ICoreWebView2Settings4> settings4;

    if (SUCCEEDED(settings->QueryInterface(IID_ICoreWebView2Settings3, reinterpret_cast<void**>(settings3.GetAddressOf())))) settings3->put_AreBrowserAcceleratorKeysEnabled(debug ? TRUE : FALSE);
    if (SUCCEEDED(settings->QueryInterface(IID_ICoreWebView2Settings4, reinterpret_cast<void**>(settings4.GetAddressOf())))) {
        settings4->put_IsPasswordAutosaveEnabled(FALSE);
        settings4->put_IsGeneralAutofillEnabled(FALSE);
    }
}

// Navigation stays on the origin of the core; a new window (target=_blank, window.open) is refused; no permission (camera, location...) is granted
void restrict_page(ICoreWebView2* webview, const std::string& origin, HWND window)
{
    EventRegistrationToken token;

    webview->add_NavigationStarting(callback<ICoreWebView2NavigationStartingEventHandler, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(IID_ICoreWebView2NavigationStartingEventHandler, std::function<HRESULT(ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*)>([origin](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* arguments) {
        LPWSTR uri = nullptr;
        bool allowed = false;

        if (SUCCEEDED(arguments->get_Uri(&uri)) && uri != nullptr) {
            const int size = WideCharToMultiByte(CP_UTF8, 0, uri, -1, nullptr, 0, nullptr, nullptr);
            std::string text(size > 1 ? static_cast<std::size_t>(size - 1) : 0, '\0');

            if (size > 1) WideCharToMultiByte(CP_UTF8, 0, uri, -1, text.data(), size, nullptr, nullptr);
            allowed = xnote::window::same_origin(origin, text);
            CoTaskMemFree(uri);
        }
        if (!allowed) arguments->put_Cancel(TRUE);
        return S_OK;
    })).Get(), &token);
    webview->add_NewWindowRequested(callback<ICoreWebView2NewWindowRequestedEventHandler, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*>(IID_ICoreWebView2NewWindowRequestedEventHandler, std::function<HRESULT(ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*)>([](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* arguments) {
        arguments->put_Handled(TRUE);
        return S_OK;
    })).Get(), &token);
    webview->add_PermissionRequested(callback<ICoreWebView2PermissionRequestedEventHandler, ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs*>(IID_ICoreWebView2PermissionRequestedEventHandler, std::function<HRESULT(ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs*)>([](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* arguments) {
        arguments->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
        return S_OK;
    })).Get(), &token);
    webview->add_WindowCloseRequested(callback<ICoreWebView2WindowCloseRequestedEventHandler, ICoreWebView2*, IUnknown*>(IID_ICoreWebView2WindowCloseRequestedEventHandler, std::function<HRESULT(ICoreWebView2*, IUnknown*)>([window](ICoreWebView2*, IUnknown*) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        return S_OK;
    })).Get(), &token);
}
}

void xnote::window::WebView2Window::open(const std::string& url)
{
    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");

    const Fail fail = [this](const std::string& reason) {
        this->cleanup();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, reason);
    };
    const CreateEnvironment create = reinterpret_cast<CreateEnvironment>(xnote::window::webview2_loader_symbol("CreateCoreWebView2EnvironmentWithOptions"));

    if (create == nullptr) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowOpenFailed, "WebView2Loader.dll is not next to xnote.exe");
    if (this->_window != nullptr) this->cleanup();
    this->_closing = false;
    this->_origin = url;

    // COM, apartment threaded: the one the WebView2 loop needs, on this thread
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (com == RPC_E_CHANGED_MODE) _unlikely
        fail("COM is already started in another mode on this thread");
    this->_com = SUCCEEDED(com);
    create_data_folder(this->_folder, fail);

    HWND window = create_window(this->_options, fail);

    this->_window = window;

    // The environment, then the controller
    const Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment = create_environment(create, this->_folder, fail);
    const Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller = create_controller(environment.Get(), window, fail);
    Microsoft::WRL::ComPtr<ICoreWebView2> webview;

    if (FAILED(controller->get_CoreWebView2(&webview)) || !webview) _unlikely
        fail("the WebView2 page is not available");
    controller->AddRef(); // the object keeps them until cleanup()
    webview->AddRef();
    this->_controller = controller.Get();
    this->_webview = webview.Get();
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(controller.Get()));

    #ifdef NDEBUG
        const bool debug = false;
    #else
        const bool debug = this->_options.devtools;
    #endif

    apply_settings(webview.Get(), debug);
    restrict_page(webview.Get(), this->_origin, window);

    RECT bounds;

    if (GetClientRect(window, &bounds)) controller->put_Bounds(bounds);
    controller->put_IsVisible(TRUE);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetForegroundWindow(window);

    const HRESULT started = webview->Navigate(xnote::window::widen(url).c_str());

    if (FAILED(started)) _unlikely
        fail("the first navigation failed " + hresult_text(started));
}

void xnote::window::WebView2Window::wait(void)
{
    MSG message;

    if (this->_window == nullptr) return;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    this->cleanup();
}

void xnote::window::WebView2Window::close(void) noexcept
{
    HWND window = static_cast<HWND>(this->_window);

    if (window == nullptr || this->_closing.exchange(true)) return;
    PostMessageW(window, WM_CLOSE, 0, 0); // thread safe: the window procedure destroys it on its own thread
}

bool xnote::window::WebView2Window::focus(void) noexcept
{
    HWND window = static_cast<HWND>(this->_window);

    if (window == nullptr || this->_closing.load()) return false;
    if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
    return SetForegroundWindow(window) != FALSE;
}

void xnote::window::WebView2Window::cleanup(void) noexcept
{
    HWND window = static_cast<HWND>(this->_window);
    ICoreWebView2Controller* controller = static_cast<ICoreWebView2Controller*>(this->_controller);
    ICoreWebView2* webview = static_cast<ICoreWebView2*>(this->_webview);

    this->_closing = true;
    this->_controller = nullptr;
    this->_webview = nullptr;
    if (window != nullptr) SetWindowLongPtrW(window, GWLP_USERDATA, 0);
    if (controller != nullptr) {
        controller->Close(); // the page and its browser processes end
        controller->Release();
    }
    if (webview != nullptr) webview->Release();
    if (window != nullptr && IsWindow(window)) DestroyWindow(window);
    this->_window = nullptr;
    wipe_folder(this->_folder);
    this->_folder.clear();
    if (this->_com) CoUninitialize();
    this->_com = false;
}

xnote::window::WebView2Window::WebView2Window(xnote::window::WindowOptions options)
: _options{std::move(options)}
{
    /* Nothing */
}

xnote::window::WebView2Window::~WebView2Window()
{
    this->cleanup();
}
