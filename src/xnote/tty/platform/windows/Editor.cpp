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
##  @file Editor.cpp

File Description:
##  Edit a text in the external editor on a private temporary file (Windows: GetTempFileNameW, CreateProcessW)
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/tty/editor/Editor.hpp"
#include <filesystem>
#include <fstream>
#include <string>

std::string xnote::tty::default_editor(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return "notepad";
}

namespace {

std::wstring widen(const std::string& text)
{
    if (text.empty()) return L"";
    const int need = ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(need), L'\0');

    ::MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), need);
    return out;
}

class TempFile {
    private:
        std::wstring _path;

    public:
        const std::wstring& path(void) const {return this->_path;};

        void create(void)
        {
            wchar_t dir[MAX_PATH + 1];
            wchar_t name[MAX_PATH + 1];

            if (::GetTempPathW(MAX_PATH, dir) == 0 || ::GetTempFileNameW(dir, L"xne", 0, name) == 0) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, "temporary file could not be created");
            this->_path = name;
        }

        ~TempFile()
        {
            if (this->_path.empty()) return;
            const HANDLE file = ::CreateFileW(this->_path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

            if (file != INVALID_HANDLE_VALUE) { // zeroed in place
                LARGE_INTEGER size{};

                if (::GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < (16LL << 20)) {
                    const std::string zeros(static_cast<std::size_t>(size.QuadPart), '\0');
                    DWORD written = 0;

                    ::WriteFile(file, zeros.data(), static_cast<DWORD>(zeros.size()), &written, nullptr);
                    ::FlushFileBuffers(file);
                }
                ::CloseHandle(file);
            }
            ::DeleteFileW(this->_path.c_str());
        }
};

} // namespace

std::string xnote::tty::edit_external(const std::string_view text)
{
    const std::string command = xnote::tty::editor_command();
    TempFile file;

    file.create();
    {
        std::ofstream out(std::filesystem::path(file.path()), std::ios::binary | std::ios::trunc);

        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, "temporary file: write failed");
    }
    std::wstring line = widen(command) + L" \"" + file.path() + L"\"";
    STARTUPINFOW startup{};
    PROCESS_INFORMATION process{};

    startup.cb = sizeof(startup);
    if (!::CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, command + " could not be started");
    ::WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;

    ::GetExitCodeProcess(process.hProcess, &code);
    ::CloseHandle(process.hThread);
    ::CloseHandle(process.hProcess);
    if (code != 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, command + " ended with an error");
    std::ifstream in(std::filesystem::path(file.path()), std::ios::binary);

    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
