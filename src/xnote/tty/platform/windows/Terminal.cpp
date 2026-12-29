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
##  @file Terminal.cpp

File Description:
##  The terminal of a Windows process: console modes (virtual terminal processing and input), UTF-8 code page, console events
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (before libutils, its _unused macro breaks winioctl.h)
#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/ITerminal.hpp"
#include <functional>
#include <algorithm>
#include <cstdlib>
#include <string>

namespace {

class WindowsTerminal final: public xnote::tty::ITerminal {
    private:
        HANDLE _in = INVALID_HANDLE_VALUE;
        HANDLE _out = INVALID_HANDLE_VALUE;
        DWORD _inMode = 0;
        DWORD _outMode = 0;
        UINT _inCp = 0;
        UINT _outCp = 0;
        bool _entered = false;
        std::string _carry; // bytes of the last event that did not fit the caller's buffer
        wchar_t _high = 0; // the first half of a surrogate pair, its second half not read yet

        void put_(const std::string_view bytes) const
        {
            std::size_t done = 0;

            while (done < bytes.size()) {
                DWORD written = 0;

                if (!::WriteFile(this->_out, bytes.data() + done, static_cast<DWORD>(bytes.size() - done), &written, nullptr) || written == 0) return;
                done += written;
            }
        }

    public:
        WindowsTerminal(): _in(::GetStdHandle(STD_INPUT_HANDLE)), _out(::GetStdHandle(STD_OUTPUT_HANDLE)) {}

        void enter(void) override
        {
            if (this->_entered) return;
            if (!::GetConsoleMode(this->_in, &this->_inMode) || !::GetConsoleMode(this->_out, &this->_outMode)) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyNoTerminal, "standard input and output are not a console");
            this->_inCp = ::GetConsoleCP();
            this->_outCp = ::GetConsoleOutputCP();
            // Raw input (no echo, no line, no Ctrl+C signal) giving the escape sequences; output with them understood
            DWORD in = this->_inMode;

            in &= ~static_cast<DWORD>(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
            in |= ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_MOUSE_INPUT | ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS;
            in &= ~static_cast<DWORD>(ENABLE_QUICK_EDIT_MODE);
            if (!::SetConsoleMode(this->_out, this->_outMode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) || !::SetConsoleMode(this->_in, in)) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyTerminalFailed, "the console modes could not be set (virtual terminal processing needs Windows 10 or later)");
            (void)::SetConsoleCP(CP_UTF8);
            (void)::SetConsoleOutputCP(CP_UTF8);
            this->_entered = true;
            this->put_("\x1b[?1049h\x1b[?25l\x1b[?1000h\x1b[?1006h\x1b[2J");
        }

        void leave(void) noexcept override
        {
            if (!this->_entered) return;
            this->put_("\x1b[0m\x1b[?1000l\x1b[?1006l\x1b[?25h\x1b[?1049l");
            (void)::SetConsoleMode(this->_in, this->_inMode);
            (void)::SetConsoleMode(this->_out, this->_outMode);
            (void)::SetConsoleCP(this->_inCp);
            (void)::SetConsoleOutputCP(this->_outCp);
            this->_entered = false;
        }

        xnote::tty::Size size(void) const override
        {
            CONSOLE_SCREEN_BUFFER_INFO info{};

            if (!::GetConsoleScreenBufferInfo(this->_out, &info)) return {};
            return {info.srWindow.Right - info.srWindow.Left + 1, info.srWindow.Bottom - info.srWindow.Top + 1};
        }

        xnote::tty::Depth depth(void) const override
        {
            return xnote::tty::detect_depth([](const char* name) {return std::getenv(name);}, true);
        }

        std::size_t read(const std::span<std::uint8_t> out, const int timeoutMs) override
        {
            std::size_t size = 0;

            // The characters of the key events (with the virtual terminal input they are the escape sequences, one unit at a time)
            const std::function<void(void)> flush = [&]() {
                const std::size_t n = std::min(this->_carry.size(), out.size() - size);

                for (std::size_t i = 0; i < n; i++) out[size + i] = static_cast<std::uint8_t>(this->_carry[i]);
                size += n;
                this->_carry.erase(0, n);
            };

            (void)flush();
            if (size > 0) return size;
            if (::WaitForSingleObject(this->_in, static_cast<DWORD>(timeoutMs)) != WAIT_OBJECT_0) return 0;
            INPUT_RECORD records[64];
            DWORD count = 0;

            if (!::ReadConsoleInputW(this->_in, records, 64, &count)) return xnote::tty::ITerminal::END;
            std::wstring wide;

            if (this->_high != 0) wide.push_back(this->_high);
            this->_high = 0;
            for (DWORD i = 0; i < count; i++) {
                if (records[i].EventType != KEY_EVENT || records[i].Event.KeyEvent.bKeyDown == 0) continue;
                const wchar_t unit = records[i].Event.KeyEvent.uChar.UnicodeChar;

                if (unit != 0) wide.append(std::max<WORD>(records[i].Event.KeyEvent.wRepeatCount, 1), unit);
            }
            if (!wide.empty() && wide.back() >= 0xD800 && wide.back() <= 0xDBFF) {
                this->_high = wide.back();
                wide.pop_back();
            }
            if (!wide.empty()) {
                const int need = ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);

                this->_carry.assign(static_cast<std::size_t>(need > 0 ? need : 0), '\0');
                if (need > 0) ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), this->_carry.data(), need, nullptr, nullptr);
                std::fill(wide.begin(), wide.end(), L'\0'); // a typed passphrase passes here
            }
            (void)flush();
            return size;
        }

        void write(const std::string_view bytes) override {this->put_(bytes);};

        ~WindowsTerminal() override {this->leave();};
};

} // namespace

bool xnote::tty::is_terminal(void)
{
    DWORD mode = 0;

    return ::GetConsoleMode(::GetStdHandle(STD_INPUT_HANDLE), &mode) != 0 && ::GetConsoleMode(::GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
}

std::unique_ptr<xnote::tty::ITerminal> xnote::tty::make_terminal(void)
{
    if (!xnote::tty::is_terminal()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyNoTerminal, "--tty needs a console on standard input and output");
    return std::make_unique<WindowsTerminal>();
}
