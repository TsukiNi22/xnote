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
##  The terminal of a Linux process: termios raw mode on the controlling terminal, poll and read
\**************************************************************/

// xstyle: ignore-file LU-ANSI (the terminal escapes are the subject of this file)

#define _Exception
#define _Platform
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/ITerminal.hpp"
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <cstdlib>
#include <poll.h>
#include <cerrno>
#include <string>

namespace {

class PosixTerminal final: public xnote::tty::ITerminal {
    private:
        struct termios _saved{};
        bool _entered = false;

        void put_(const std::string_view bytes) const
        {
            std::size_t done = 0;

            while (done < bytes.size()) {
                const ssize_t n = ::write(STDOUT_FILENO, bytes.data() + done, bytes.size() - done);

                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) return; // a closed terminal: nothing more to say
                done += static_cast<std::size_t>(n);
            }
        }

    public:
        void enter(void) override
        {
            if (this->_entered) return;
            struct termios raw{};

            if (utils::platform::tcgetattr(STDIN_FILENO, &this->_saved) != 0) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyNoTerminal, "standard input is not a terminal");
            raw = this->_saved;
            raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
            raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
            raw.c_cflag |= CS8;
            raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
            raw.c_cc[VMIN] = 0;
            raw.c_cc[VTIME] = 0;
            if (utils::platform::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyTerminalFailed, "the raw mode could not be set");
            this->_entered = true;
            // Alternate screen (nothing of ours stays in the scrollback), no cursor, SGR mouse, bracketed paste off
            this->put_("\x1b[?1049h\x1b[?25l\x1b[?1000h\x1b[?1006h\x1b[2J");
        }

        void leave(void) noexcept override
        {
            if (!this->_entered) return;
            this->put_("\x1b[0m\x1b[?1000l\x1b[?1006l\x1b[?25h\x1b[?1049l");
            (void)utils::platform::tcsetattr(STDIN_FILENO, TCSAFLUSH, &this->_saved);
            this->_entered = false;
        }

        xnote::tty::Size size(void) const override
        {
            struct winsize ws{};

            if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) return {};
            return {ws.ws_col, ws.ws_row};
        }

        xnote::tty::Depth depth(void) const override
        {
            return xnote::tty::detect_depth([](const char* name) {return std::getenv(name);});
        }

        std::size_t read(const std::span<std::uint8_t> out, const int timeoutMs) override
        {
            struct pollfd fd = {STDIN_FILENO, POLLIN, 0};
            const int ready = ::poll(&fd, 1, timeoutMs);

            if (ready < 0) return errno == EINTR ? 0 : xnote::tty::ITerminal::END;
            if (ready == 0) return 0;
            const ssize_t n = ::read(STDIN_FILENO, out.data(), out.size());

            if (n < 0) return errno == EINTR || errno == EAGAIN ? 0 : xnote::tty::ITerminal::END;
            return n == 0 ? xnote::tty::ITerminal::END : static_cast<std::size_t>(n);
        }

        void write(const std::string_view bytes) override {this->put_(bytes);};

        ~PosixTerminal() override {this->leave();};
};

} // namespace

bool xnote::tty::is_terminal(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return ::isatty(STDIN_FILENO) == 1 && ::isatty(STDOUT_FILENO) == 1;
}

std::unique_ptr<xnote::tty::ITerminal> xnote::tty::make_terminal(void)
{
    if (!xnote::tty::is_terminal()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyNoTerminal, "--tty needs a terminal on standard input and output");
    return std::make_unique<PosixTerminal>();
}
