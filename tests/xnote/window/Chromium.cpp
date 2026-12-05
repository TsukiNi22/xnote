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
##  @file Chromium.cpp

File Description:
##  Unit tests of the Chromium-like window: the arguments, the executable search, the RAM profile and the child
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/Chromium.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>

namespace {
// A temporary folder removed with the test
class TempFolder final {
    private:
        std::filesystem::path _path;

    public:
        const std::filesystem::path& path(void) const {return this->_path;};
        TempFolder()
        {
            this->_path = std::filesystem::temp_directory_path() / ("xnote-test-window-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(this->_path);
        }
        ~TempFolder()
        {
            std::error_code error;

            std::filesystem::remove_all(this->_path, error);
        }
};

bool has(const std::vector<std::string>& arguments, const std::string& wanted)
{
    return std::find(arguments.begin(), arguments.end(), wanted) != arguments.end();
}
}

/* ------------------------------- arguments ------------------------------- */

TEST(Chromium, ArgumentsAreAnArrayWithoutShell) {
    xnote::window::WindowOptions options;
    const std::string url = "http://127.0.0.1:5000/?ticket=a b;rm -rf /"; // one argument whatever it holds
    const std::vector<std::string> arguments = xnote::window::chromium_arguments("/usr/bin/chromium", url, "/dev/shm/xnote-profile", options);

    ASSERT_GE(arguments.size(), 8u);
    EXPECT_EQ(arguments[0], "/usr/bin/chromium");
    EXPECT_TRUE(has(arguments, "--app=" + url));
    EXPECT_TRUE(has(arguments, "--user-data-dir=/dev/shm/xnote-profile"));
    EXPECT_TRUE(has(arguments, "--no-first-run"));
    EXPECT_TRUE(has(arguments, "--disable-extensions"));
    EXPECT_TRUE(has(arguments, "--incognito"));
    EXPECT_TRUE(has(arguments, "--window-size=1280,800"));
}

TEST(Chromium, ArgumentsFollowTheSize) {
    xnote::window::WindowOptions options;

    options.width = 900;
    options.height = 600;
    EXPECT_TRUE(has(xnote::window::chromium_arguments("c", "http://h/", "p", options), "--window-size=900,600"));
}

/* ------------------------------- find_executable ------------------------------- */

#ifndef _WIN32
    TEST(Chromium, FindsTheFirstNameInThePathOrder) {
        TempFolder one, two;

        std::ofstream(one.path() / "brave").put('x');
        std::ofstream(two.path() / "chromium").put('x');
        std::ofstream(two.path() / "brave").put('x');
        std::filesystem::permissions(one.path() / "brave", std::filesystem::perms::owner_all);
        std::filesystem::permissions(two.path() / "chromium", std::filesystem::perms::owner_all);
        std::filesystem::permissions(two.path() / "brave", std::filesystem::perms::owner_all);

        const std::string list = one.path().string() + ":" + two.path().string();

        EXPECT_EQ(xnote::window::find_executable({"chromium", "brave"}, list), two.path() / "chromium"); // the name order first
        EXPECT_EQ(xnote::window::find_executable({"brave"}, list), one.path() / "brave"); // then the folder order
    }

    TEST(Chromium, SkipsMissingAndNotExecutable) {
        TempFolder folder;

        std::ofstream(folder.path() / "chromium").put('x'); // 0644
        std::filesystem::permissions(folder.path() / "chromium", std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
        EXPECT_TRUE(xnote::window::find_executable({"chromium", "nothing"}, folder.path().string()).empty());
        EXPECT_TRUE(xnote::window::find_executable({"chromium"}, "").empty());
        EXPECT_TRUE(xnote::window::find_executable({}, folder.path().string()).empty());
        EXPECT_TRUE(xnote::window::find_executable({"chromium"}, "::/nonexistent-folder:").empty());
    }

    /* ------------------------------- profile ------------------------------- */

    TEST(Chromium, ProfileRootFollowsTheRuntimeFolder) {
        TempFolder folder;

        ASSERT_EQ(setenv("XDG_RUNTIME_DIR", folder.path().c_str(), 1), 0);
        EXPECT_EQ(xnote::window::profile_root(false), folder.path());
        EXPECT_EQ(xnote::window::profile_root(true), folder.path()); // a tmpfs: allowed for a sensitive base on Linux
        ASSERT_EQ(setenv("XDG_RUNTIME_DIR", "/nonexistent-runtime-folder", 1), 0);
        EXPECT_EQ(xnote::window::profile_root(false), std::filesystem::path("/dev/shm")); // fallback
    }

    TEST(Chromium, ProfileIsCreatedPrivateAndWiped) {
        TempFolder folder;
        xnote::window::RamProfile profile;

        ASSERT_EQ(setenv("XDG_RUNTIME_DIR", folder.path().c_str(), 1), 0);
        EXPECT_TRUE(profile.path().empty());
        profile.create(true);
        ASSERT_FALSE(profile.path().empty());
        EXPECT_EQ(profile.path().parent_path(), folder.path());
        EXPECT_TRUE(std::filesystem::is_directory(profile.path()));
        EXPECT_EQ(std::filesystem::status(profile.path()).permissions() & std::filesystem::perms::all, std::filesystem::perms::owner_all);

        // What a browser leaves: files in folders
        const std::filesystem::path profilePath = profile.path();

        std::filesystem::create_directories(profilePath / "Default" / "Cache");
        std::ofstream(profilePath / "Default" / "Cache" / "data").write("secret page", 11);
        std::ofstream(profilePath / "Cookies").write("cookie", 6);
        profile.create(true); // already created: the same folder
        EXPECT_EQ(profile.path(), profilePath);
        profile.wipe();
        EXPECT_FALSE(std::filesystem::exists(profilePath));
        EXPECT_TRUE(profile.path().empty());
        profile.wipe(); // twice: no effect
    }

    TEST(Chromium, ProfileIsWipedByTheDestructor) {
        TempFolder folder;
        std::filesystem::path profilePath;

        ASSERT_EQ(setenv("XDG_RUNTIME_DIR", folder.path().c_str(), 1), 0);
        {
            xnote::window::RamProfile profile;

            profile.create(false);
            profilePath = profile.path();
            ASSERT_TRUE(std::filesystem::exists(profilePath));
        }
        EXPECT_FALSE(std::filesystem::exists(profilePath));
    }

    /* ------------------------------- child ------------------------------- */

    TEST(Chromium, ChildRunsAndIsWaitedFor) {
        xnote::window::ChildProcess child;

        EXPECT_FALSE(child.running());
        child.start({"/bin/sh", "-c", "exit 0"});
        EXPECT_TRUE(child.running());
        child.wait();
        EXPECT_FALSE(child.running());
        child.wait(); // twice: no effect
    }

    TEST(Chromium, ChildTerminateEndsALongRun) {
        xnote::window::ChildProcess child;
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();

        child.start({"/bin/sh", "-c", "sleep 30"});
        ASSERT_TRUE(child.running());
        child.terminate();
        EXPECT_FALSE(child.running());
        EXPECT_LT(std::chrono::steady_clock::now() - begin, std::chrono::seconds(10));
    }

    TEST(Chromium, ChildStartRefusesAMissingProgram) {
        xnote::window::ChildProcess child;

        EXPECT_THROW(child.start({"/nonexistent/program"}), utils::exception::ErrorException);
        EXPECT_FALSE(child.running());
        EXPECT_THROW(child.start({}), utils::exception::ErrorException);
    }

    TEST(Chromium, WindowRunsTheChildAndWipesTheProfileOnClose) {
        TempFolder folder;

        ASSERT_EQ(setenv("XDG_RUNTIME_DIR", folder.path().c_str(), 1), 0);
        // /bin/sleep takes the arguments of a browser as an error and ends: a stand-in that exits at once
        {
            xnote::window::Chromium window("/bin/true", xnote::window::WindowOptions{});

            window.open("http://127.0.0.1:5000/");
            window.wait(); // /bin/true ended
            EXPECT_TRUE(std::filesystem::is_empty(folder.path())); // the profile is gone
            EXPECT_TRUE(window.tracksClose());
            EXPECT_FALSE(window.leavesTraces());
            EXPECT_EQ(window.name(), "chromium");
        }
        {
            xnote::window::Chromium window("/bin/sleep", xnote::window::WindowOptions{}); // gets "--app=..." and fails at once too

            window.open("http://127.0.0.1:5000/");
            window.close();
            EXPECT_TRUE(std::filesystem::is_empty(folder.path()));
        }
    }

    TEST(Chromium, WindowRefusesAnInvalidUrl) {
        xnote::window::Chromium window("/bin/true", xnote::window::WindowOptions{});

        EXPECT_THROW(window.open("file:///etc/passwd"), utils::exception::ErrorException);
    }
#endif
