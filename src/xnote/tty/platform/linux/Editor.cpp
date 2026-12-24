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
##  Edit a text in the external editor on a private temporary file (Linux: mkstemp 0600, posix_spawnp, no shell)
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/tty/editor/Editor.hpp"
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <string>

extern char** environ;

std::string xnote::tty::default_editor(void) // xstyle: ignore CPP-SINGLE-STATEMENT (platform implementation)
{
    return "vi";
}

namespace {

// The file is zeroed (the same size) and removed when the object ends, whatever happens
class TempFile {
    private:
        std::string _path;
        int _fd = -1;

    public:
        const std::string& path(void) const {return this->_path;};

        void create(void)
        {
            const char* dir = std::getenv("TMPDIR");

            this->_path = std::string(dir != nullptr && dir[0] != '\0' ? dir : "/tmp") + "/xnote-edit-XXXXXX";
            this->_fd = ::mkstemp(this->_path.data()); // 0600, O_EXCL
            if (this->_fd < 0) _unlikely
                throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, std::string("temporary file: ") + std::strerror(errno));
        }

        void write(const std::string_view text) const
        {
            std::size_t done = 0;

            while (done < text.size()) {
                const ssize_t n = ::write(this->_fd, text.data() + done, text.size() - done);

                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, "temporary file: write failed");
                done += static_cast<std::size_t>(n);
            }
            ::fsync(this->_fd);
        }

        std::string read(void) const // by the path: an editor may replace the file
        {
            std::string out;
            const int fd = ::open(this->_path.c_str(), O_RDONLY);
            char buffer[4096];

            if (fd < 0) return out;
            for (;;) {
                const ssize_t n = ::read(fd, buffer, sizeof(buffer));

                if (n <= 0) break;
                out.append(buffer, static_cast<std::size_t>(n));
                if (out.size() > (16U << 20)) break; // a page is far smaller
            }
            xnote::crypto::memory::wipe(buffer, sizeof(buffer));
            ::close(fd);
            return out;
        }

        ~TempFile()
        {
            if (this->_path.empty()) return;
            struct stat info{};
            const int fd = ::open(this->_path.c_str(), O_WRONLY); // what the editor left: zeroed in place

            if (fd >= 0 && ::fstat(fd, &info) == 0 && S_ISREG(info.st_mode)) {
                const std::string zeros(static_cast<std::size_t>(info.st_size), '\0');

                (void)!::write(fd, zeros.data(), zeros.size());
                ::fsync(fd);
            }
            if (fd >= 0) ::close(fd);
            if (this->_fd >= 0) ::close(this->_fd);
            (void)::unlink(this->_path.c_str());
        }
};

} // namespace

std::string xnote::tty::edit_external(const std::string_view text)
{
    std::vector<std::string> words = xnote::tty::split_command(xnote::tty::editor_command());
    TempFile file;

    if (words.empty()) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, "EDITOR is empty");
    file.create();
    file.write(text);
    words.push_back(file.path());
    std::vector<char*> argv;

    for (std::string& word: words) argv.push_back(word.data());
    argv.push_back(nullptr);
    pid_t pid = -1;
    const int status = ::posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);

    if (status != 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, words[0] + ": " + std::strerror(status));
    int wait = 0;

    while (::waitpid(pid, &wait, 0) < 0 && errno == EINTR) {}
    if (!WIFEXITED(wait) || WEXITSTATUS(wait) != 0) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::TtyEditorFailed, words[0] + " ended with an error");
    return file.read();
}
