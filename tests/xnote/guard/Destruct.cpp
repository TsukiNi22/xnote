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
##  @file Destruct.cpp

File Description:
##  Tests of the destruction of a base folder: shred, duress decoy and wipe
\**************************************************************/

#include "xnote/guard/GuardType.hpp"
#include "xnote/guard/Destruct.hpp"
#include "xnote/api/Support.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <random>

using Code = utils::exception::ExternalCode;

namespace {

class DestructTest: public ::testing::Test {
    protected:
        std::filesystem::path _root;

        void SetUp(void) override
        {
            std::random_device seed;

            this->_root = std::filesystem::temp_directory_path() / ("xnote-guard-" + std::to_string(seed()));
            std::filesystem::create_directories(this->_root / "base" / "blobs");
            write(this->_root / "base" / "base.xnote", std::string(100000, 'k'));
            write(this->_root / "base" / "blobs" / "a.bin", "fake blob");
        }

        void TearDown(void) override
        {
            std::error_code ec;

            std::filesystem::remove_all(this->_root, ec);
        }

        static void write(const std::filesystem::path& file, const std::string& text)
        {
            std::ofstream(file, std::ios::binary) << text;
        }
};

} // namespace

TEST_F(DestructTest, ShredRemovesEveryFileAndTheFolder) {
    const std::uintmax_t written = xnote::guard::Destruct::shred(this->_root / "base");

    EXPECT_EQ(written, 100000u + 9u);
    EXPECT_FALSE(std::filesystem::exists(this->_root / "base"));
    EXPECT_TRUE(std::filesystem::exists(this->_root)); // the parent stays
}

TEST_F(DestructTest, ShredOfAFolderGoneIsNothing) {
    EXPECT_EQ(xnote::guard::Destruct::shred(this->_root / "missing"), 0u);
}

TEST_F(DestructTest, ShredOfAFileIsRefused) {
    tests::api::expectCode([&] {(void)xnote::guard::Destruct::shred(this->_root / "base" / "base.xnote");}, Code::GuardDestroy);
    EXPECT_TRUE(std::filesystem::exists(this->_root / "base" / "base.xnote"));
}

#ifndef _WIN32
    TEST_F(DestructTest, ShredNeverFollowsALink) {
        std::filesystem::create_directories(this->_root / "outside");
        write(this->_root / "outside" / "keep.txt", "not of the base");
        std::filesystem::create_symlink(this->_root / "outside" / "keep.txt", this->_root / "base" / "link");
        (void)xnote::guard::Destruct::shred(this->_root / "base");
        std::ifstream kept(this->_root / "outside" / "keep.txt");
        std::string text;

        std::getline(kept, text);
        EXPECT_EQ(text, "not of the base");
        EXPECT_FALSE(std::filesystem::exists(this->_root / "base"));
    }
#endif

TEST_F(DestructTest, DuressDecoyTouchesNothing) {
    bool recreated = false;

    xnote::guard::Destruct::duress(xnote::guard::DuressAction::Decoy, this->_root / "base", [&recreated]() {recreated = true;});
    EXPECT_FALSE(recreated);
    EXPECT_EQ(std::filesystem::file_size(this->_root / "base" / "base.xnote"), 100000u);
}

TEST_F(DestructTest, DuressWipeShredsThenRecreatesInTheSameFolder) {
    bool emptyWhenRecreated = false;

    xnote::guard::Destruct::duress(xnote::guard::DuressAction::Wipe, this->_root / "base", [&]() {
        emptyWhenRecreated = std::filesystem::is_empty(this->_root / "base");
    });
    EXPECT_TRUE(emptyWhenRecreated);
    EXPECT_FALSE(std::filesystem::exists(this->_root / "base" / "base.xnote"));
}
