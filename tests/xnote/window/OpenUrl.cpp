/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file OpenUrl.cpp

File Description:
##  Unit tests of the system opener of an address (Linux: xdg-open, found in the PATH)
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/OpenUrl.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef _WIN32
    #include <sys/stat.h>
    #include <cstdlib>
    #include <chrono>
    #include <thread>

    // Put a folder first in the PATH for the life of the object (and the old PATH back after)
    class PathGuard {
        private:
            std::string _old;
            bool _had;
        public:
            explicit PathGuard(const std::string& value): _had(std::getenv("PATH") != nullptr)
            {
                if (this->_had) this->_old = std::getenv("PATH");
                (void)setenv("PATH", value.c_str(), 1);
            }
            ~PathGuard()
            {
                if (this->_had) (void)setenv("PATH", this->_old.c_str(), 1);
                else unsetenv("PATH");
            }
    };

    /* ------------------------------- open_url ------------------------------- */

    // A fake xdg-open writes its argument to a file: the real browser is never started
    TEST(OpenUrl, RunsXdgOpenWithTheAddress) {
        tests::tools::TempDir dir;
        const std::filesystem::path out = dir / "argument.txt";
        const std::filesystem::path script = dir / "xdg-open";

        {
            std::ofstream file(script);
            file << "#!/bin/sh\nprintf '%s' \"$1\" > '" << out.string() << "'\n";
        }
        chmod(script.c_str(), 0755);

        PathGuard guard(dir.path().string());
        xnote::window::open_url("http://127.0.0.1:7777/?t=abc");

        std::string argument;
        for (int i = 0; i < 40 && argument.empty(); ++i) { // the child runs on its own: wait up to 2 s
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::ifstream file(out);
            std::getline(file, argument);
        }
        EXPECT_EQ(argument, "http://127.0.0.1:7777/?t=abc");
    }

    TEST(OpenUrl, MissingXdgOpenIsAnError) {
        tests::tools::TempDir dir; // empty: no xdg-open in the PATH
        PathGuard guard(dir.path().string());
        const utils::exception::InternalCode code = static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::WindowOpenFailed);

        try {
            xnote::window::open_url("http://127.0.0.1:7777/");
            FAIL() << "no exception";
        } catch (const utils::exception::IException& e) {
            EXPECT_EQ(e.getCode(), code);
        }
    }
#else
    // ShellExecuteW would start the real browser: nothing to run here
    TEST(OpenUrl, WindowsBackendIsNotRunInTests) {
        SUCCEED();
    }
#endif
