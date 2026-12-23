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
##  Tests of the external editor: the command, and the private temporary file that is wiped
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/tty/editor/Editor.hpp"
#include "tools/ExpectCode.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <cstdlib>
#include <fstream>
#include <string>

TEST(TtyEditor, SplitCommandKeepsQuotes) {
    const std::vector<std::string> words = xnote::tty::split_command("code -w  \"my file\" 'a b'");

    ASSERT_EQ(words.size(), 4U);
    EXPECT_EQ(words[0], "code");
    EXPECT_EQ(words[1], "-w");
    EXPECT_EQ(words[2], "my file");
    EXPECT_EQ(words[3], "a b");
    EXPECT_TRUE(xnote::tty::split_command("   ").empty());
    EXPECT_EQ(xnote::tty::split_command("''").size(), 1U);
}

#ifndef _WIN32

    namespace {

    // EDITOR / VISUAL / TMPDIR set for the life of the object, the old values back after
    class EnvGuard {
        private:
            std::string _name;
            std::string _old;
            bool _had;

        public:
            EnvGuard(const std::string& name, const std::string& value): _name(name)
            {
                const char* old = std::getenv(name.c_str());

                this->_had = old != nullptr;
                if (this->_had) this->_old = old;
                ::(void)setenv(name.c_str(), value.c_str(), 1);
            }

            ~EnvGuard()
            {
                if (this->_had) ::setenv(this->_name.c_str(), this->_old.c_str(), 1);
                else ::unsetenv(this->_name.c_str());
            }
    };

    std::filesystem::path script(const tests::tools::TempDir& dir, const std::string& name, const std::string& body)
    {
        const std::filesystem::path path = dir / name;
        std::ofstream(path) << "#!/bin/sh\n" << body << "\n";
        std::filesystem::permissions(path, std::filesystem::perms::owner_all);
        return path;
    }

    std::size_t leftovers(const std::filesystem::path& dir)
    {
        std::size_t count = 0;

        for (const std::filesystem::directory_entry& entry: std::filesystem::directory_iterator(dir))
            if (entry.path().filename().string().rfind("xnote-edit-", 0) == 0) count++;
        return count;
    }

    } // namespace

    TEST(TtyEditor, TheCommandIsVisualThenEditorThenVi) {
        EnvGuard visual("VISUAL", "");
        EnvGuard editor("EDITOR", "nano");

        EXPECT_EQ(xnote::tty::editor_command(), "nano");
        EnvGuard visual2("VISUAL", "ed -s");
        EXPECT_EQ(xnote::tty::editor_command(), "ed -s");
        EnvGuard visual3("VISUAL", "");
        EnvGuard editor2("EDITOR", "");
        EXPECT_EQ(xnote::tty::editor_command(), "vi");
    }

    TEST(TtyEditor, TheEditorChangesTheFileAndNothingIsLeft) {
        tests::tools::TempDir dir;
        const std::filesystem::path program = script(dir, "edit.sh", "printf 'added line\\n' >> \"$1\"");
        EnvGuard visual("VISUAL", "");
        EnvGuard editor("EDITOR", program.string());
        EnvGuard tmp("TMPDIR", dir.path().string());

        EXPECT_EQ(xnote::tty::edit_external("first\n"), "first\nadded line\n");
        EXPECT_EQ(leftovers(dir.path()), 0U);
    }

    TEST(TtyEditor, TheFileIsPrivateAndHoldsTheTextWhileTheEditorRuns) {
        tests::tools::TempDir dir;
        const std::filesystem::path program = script(dir, "look.sh", "stat -c '%a' \"$1\" > \"$(dirname \"$1\")/mode.txt\"; cat \"$1\" > \"$(dirname \"$1\")/seen.txt\"");
        EnvGuard visual("VISUAL", "");
        EnvGuard editor("EDITOR", program.string());
        EnvGuard tmp("TMPDIR", dir.path().string());

        EXPECT_EQ(xnote::tty::edit_external("page text"), "page text");
        std::string mode;
        std::string seen;

        std::ifstream(dir / "mode.txt") >> mode;
        std::getline(std::ifstream(dir / "seen.txt"), seen);
        EXPECT_EQ(mode, "600");
        EXPECT_EQ(seen, "page text");
        EXPECT_EQ(leftovers(dir.path()), 0U);
    }

    TEST(TtyEditor, AFailingEditorIsAnErrorAndNothingIsLeft) {
        tests::tools::TempDir dir;
        const std::filesystem::path program = script(dir, "fail.sh", "exit 3");
        EnvGuard visual("VISUAL", "");
        EnvGuard editor("EDITOR", program.string());
        EnvGuard tmp("TMPDIR", dir.path().string());

        tests::tools::expectCode([]() {(void)xnote::tty::edit_external("x");}, utils::exception::ExternalCode::TtyEditorFailed);
        EXPECT_EQ(leftovers(dir.path()), 0U);
    }

    TEST(TtyEditor, AMissingEditorIsAnError) {
        tests::tools::TempDir dir;
        EnvGuard visual("VISUAL", "");
        EnvGuard editor("EDITOR", (dir / "no-such-editor").string());
        EnvGuard tmp("TMPDIR", dir.path().string());

        tests::tools::expectCode([]() {(void)xnote::tty::edit_external("x");}, utils::exception::ExternalCode::TtyEditorFailed);
        EXPECT_EQ(leftovers(dir.path()), 0U);
    }

#endif
