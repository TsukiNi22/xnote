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
##  @file Wire.cpp

File Description:
##  End to end tests of the integration: the terminal start and fallback on a pty, the second launch, the session window
\**************************************************************/

#define _Manip
#include <utils/utils.hpp>
#include "E2e.hpp"
#include "Pty.hpp"
#include <gtest/gtest.h>
#include <sys/stat.h>
#include <filesystem>
#include <cstdlib>
#include <string>

using tests::e2e::PtyProcess;

namespace fs = std::filesystem;

namespace {

// Sets some variables of the environment for the children started below (restored at the end)
class Env {
    private:
        std::vector<std::pair<std::string, std::string>> _saved;
        std::vector<std::string> _unset;

    public:
        void set(const std::string& name, const std::string& value)
        {
            const char* old = std::getenv(name.c_str());

            if (old != nullptr) this->_saved.push_back({name, old}); else this->_unset.push_back(name);
            (void)::setenv(name.c_str(), value.c_str(), 1);
        }

        ~Env()
        {
            for (const auto& [name, value]: this->_saved) (void)::setenv(name.c_str(), value.c_str(), 1);
            for (const std::string& name: this->_unset) (void)::unsetenv(name.c_str());
        }
};

class WireE2e: public tests::e2e::E2eTest {
    protected:
        Env _env;
        fs::path _runtime; // XDG_RUNTIME_DIR of the children: their handoff folder

        void SetUp(void) override
        {
            this->_runtime = this->_dir / "runtime";
            fs::create_directories(this->_runtime);
            (void)::chmod(this->_runtime.c_str(), 0700);
            this->_env.set("XDG_RUNTIME_DIR", this->_runtime.string());
            this->_env.set("TERM", "xterm-256color");
            this->_env.set("NO_COLOR", "1");
            this->_env.set("LANG", "en_US.UTF-8");
            this->_env.set("LC_ALL", "en_US.UTF-8");
            // No display and no browser to find: the window chain has nothing, whatever the machine of the test has
            this->_env.set("DISPLAY", "");
            this->_env.set("WAYLAND_DISPLAY", "");
            this->_env.set("PATH", "/nonexistent");
            fs::create_directories(this->_dir / "bases");
        }

        std::string bases(void) const {return (this->_dir / "bases").string();};
};

} // namespace

TEST_F(WireE2e, TheTerminalStartsWithTtyAndLeavesWithQ) {
    PtyProcess tty;
    int status = -1;

    ASSERT_TRUE(tty.start(XNOTE_E2E_BIN, {"--tty", "--bases-dir", this->bases()}));
    ASSERT_TRUE(tty.waitFor("xnote --tty", std::chrono::seconds(20))) << tty.screen();
    tty.send("q");
    ASSERT_TRUE(tty.waitEnd(std::chrono::seconds(10), status));
    EXPECT_EQ(status, 0);
}

TEST_F(WireE2e, WithoutAnyWindowBackendTheTerminalTakesOverWhenThereIsOne) {
    PtyProcess tty;
    int status = -1;

    // An empty install is a launcher (a sealed base may be created): the browser, which leaves traces, is refused, nothing else exists
    ASSERT_TRUE(tty.start(XNOTE_E2E_BIN, {"--bases-dir", this->bases()}));
    ASSERT_TRUE(tty.waitFor("xnote --tty", std::chrono::seconds(20))) << tty.screen();
    tty.send("q");
    ASSERT_TRUE(tty.waitEnd(std::chrono::seconds(10), status));
    EXPECT_EQ(status, 0);
}

TEST_F(WireE2e, WithoutABackendNorATerminalTheAddressIsPrinted) {
    ASSERT_TRUE(this->_process.start({"--bases-dir", this->bases()}));

    const std::optional<std::string> line = this->_process.readLine(std::chrono::seconds(30));

    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->rfind("http://127.0.0.1:", 0), 0U) << *line;
}

TEST_F(WireE2e, TheSessionSaysWhichFrontEndRuns) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--bases-dir", this->bases()}));
    ASSERT_NO_FATAL_FAILURE(this->login());
    EXPECT_TRUE(tests::e2e::has(this->send("GET", "/api/v1/session"), "\"window\":{\"kind\":\"none\",\"name\":\"\"}"));
}

TEST_F(WireE2e, ASecondLaunchOfTheSameInstallHandsOverAndEnds) {
    PtyProcess first;
    int status = -1;

    ASSERT_TRUE(first.start(XNOTE_E2E_BIN, {"--tty", "--bases-dir", this->bases()}));
    ASSERT_TRUE(first.waitFor("xnote --tty", std::chrono::seconds(20))) << first.screen();

    // The private folder and the record: closed to the others
    struct stat folder{};
    bool recorded = false;

    ASSERT_EQ(::stat((this->_runtime / "xnote").c_str(), &folder), 0);
    EXPECT_EQ(folder.st_mode & 077, 0u);
    for (const fs::directory_entry& entry: fs::directory_iterator(this->_runtime / "xnote")) {
        if (entry.path().extension() != ".run") continue;

        struct stat file{};

        ASSERT_EQ(::stat(entry.path().c_str(), &file), 0);
        EXPECT_EQ(file.st_mode & 0777, 0600u);
        recorded = true;
    }
    EXPECT_TRUE(recorded);

    // The second launch (a window, which it never opens: it hands over first) ends at once with a message
    ASSERT_TRUE(this->_process.start({"--window", "browser", "--bases-dir", this->bases()}));

    const std::optional<std::string> line = this->_process.readLine(std::chrono::seconds(15));

    ASSERT_TRUE(line.has_value());
    EXPECT_NE(line->find("already runs"), std::string::npos) << *line;
    ASSERT_TRUE(this->_process.waitEnd(std::chrono::seconds(10), status));
    EXPECT_EQ(status, 0);

    // The first one is still there and answers
    first.send("?");
    EXPECT_TRUE(first.waitFor("Help", std::chrono::seconds(10))) << first.screen();
    first.send("q"); // leaves the help
    first.send("q"); // leaves the app
    ASSERT_TRUE(first.waitEnd(std::chrono::seconds(10), status));
    EXPECT_EQ(status, 0);
}

TEST_F(WireE2e, TheLockEndsWithTheRunningCopyAndTheNextLaunchStarts) {
    {
        PtyProcess first;
        int status = -1;

        ASSERT_TRUE(first.start(XNOTE_E2E_BIN, {"--tty", "--bases-dir", this->bases()}));
        ASSERT_TRUE(first.waitFor("xnote --tty", std::chrono::seconds(20)));
        first.send("q");
        ASSERT_TRUE(first.waitEnd(std::chrono::seconds(10), status));
    }

    PtyProcess second;
    int status = -1;

    ASSERT_TRUE(second.start(XNOTE_E2E_BIN, {"--tty", "--bases-dir", this->bases()}));
    ASSERT_TRUE(second.waitFor("xnote --tty", std::chrono::seconds(20))) << second.screen(); // a new copy, not a handover
    second.send("q");
    ASSERT_TRUE(second.waitEnd(std::chrono::seconds(10), status));
}

TEST_F(WireE2e, AServerRunDoesNotTakeTheLock) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--bases-dir", this->bases()}));
    EXPECT_FALSE(fs::exists(this->_runtime / "xnote")); // the address-only run raises no window: nothing to hand over to
}
