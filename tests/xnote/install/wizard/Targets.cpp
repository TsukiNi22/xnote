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
##  @file Targets.cpp

File Description:
##  Unit tests
\**************************************************************/

#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Targets.hpp"
#include "xnote/install/FakeOpener.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <set>

using tests::install::expectCode;
using utils::exception::ExternalCode;
using xnote::install::Targets;
using xnote::install::TargetsConfig;

namespace {

// Fake mountinfo (fixture): a root disk, a USB key (udisks), a flagged removable disk, an SD card, a name with a space
const char* const MOUNTINFO =
    "22 1 259:2 / / rw,relatime shared:1 - btrfs /dev/nvme0n1p2 rw,ssd\n"
    "30 22 8:17 / MEDIA/KEY-DEMO rw,nosuid shared:5 - exfat /dev/sdb1 rw,uid=1000\n"
    "31 22 8:33 / /mnt/flagged rw,relatime shared:6 - ext4 /dev/sdc1 rw\n"
    "32 22 179:1 / /mnt/sd rw,relatime shared:7 - vfat /dev/mmcblk0p1 rw\n"
    "33 22 8:49 / MEDIA/MY\\040STICK rw,relatime shared:8 - vfat /dev/sdd1 rw\n"
    "34 22 0:30 / /tmp rw,nosuid shared:9 - tmpfs tmpfs rw\n"
    "garbage line\n"
    "35 22 8:65 / /mnt/fixed rw,relatime shared:10 - ext4 /dev/sde1 rw\n";

class TargetsTest: public ::testing::Test {
    protected:
        tests::install::TempDir _root;
        tests::install::FakeOpener _opener;
        TargetsConfig _config;

        void put(const std::filesystem::path& path, const std::string& text)
        {
            std::filesystem::create_directories(path.parent_path());
            std::ofstream(path) << text;
        }

        void SetUp(void) override
        {
            std::string mounts = MOUNTINFO;

            for (std::size_t at = mounts.find("MEDIA"); at != std::string::npos; at = mounts.find("MEDIA"))
                mounts.replace(at, 5, this->_root.make("media").string());
            for (const char* point: {"/mnt/flagged", "/mnt/sd", "/mnt/fixed"})
                mounts.replace(mounts.find(point), std::string(point).size(), this->_root.make(std::string("mnt") + point).string());
            this->_root.make("media/KEY-DEMO");
            this->_root.make("media/MY STICK");
            this->put(this->_root.sub("mountinfo"), mounts);
            this->put(this->_root.sub("sys/sdc/removable"), "1\n");
            this->put(this->_root.sub("sys/mmcblk0/removable"), "1\n");
            this->put(this->_root.sub("sys/sde/removable"), "0\n");
            this->put(this->_root.sub("sys/nvme0n1/removable"), "0\n");
            this->_config.program = this->_root.make("program");
            this->_config.home = this->_root.make("home");
            this->_config.data = this->_root.sub("data");
            this->_config.mountinfo = this->_root.sub("mountinfo");
            this->_config.sysBlock = this->_root.sub("sys");
            this->_config.mediaRoots = {this->_root.sub("media")};
            this->_config.self = "xnote";
        }
};

} // namespace

TEST(TargetsParse, MountinfoGivesDeviceMountPointAndFileSystem) {
    const std::vector<xnote::install::MountEntry> mounts = Targets::parseMountinfo("30 22 8:17 / /run/media/u/KEY rw,nosuid shared:5 - exfat /dev/sdb1 rw,uid=1000\n");

    ASSERT_EQ(mounts.size(), 1u);
    EXPECT_EQ(mounts[0].device, "/dev/sdb1");
    EXPECT_EQ(mounts[0].path, "/run/media/u/KEY");
    EXPECT_EQ(mounts[0].fs, "exfat");
}

TEST(TargetsParse, OctalEscapesAreDecoded) {
    const std::vector<xnote::install::MountEntry> mounts = Targets::parseMountinfo("33 22 8:49 / /run/media/u/MY\\040STICK rw shared:8 - vfat /dev/sdd1 rw\n");

    ASSERT_EQ(mounts.size(), 1u);
    EXPECT_EQ(mounts[0].path, "/run/media/u/MY STICK");
}

TEST(TargetsParse, MalformedLinesAreSkipped) {
    EXPECT_TRUE(Targets::parseMountinfo("").empty());
    EXPECT_TRUE(Targets::parseMountinfo("nonsense\n1 2 3\n- - -\n").empty());
    EXPECT_EQ(Targets::parseMountinfo("1 2 3:4 / /a rw - ext4 /dev/sda1 rw\nbad\n5 6 3:4 / /b rw - ext4 /dev/sda2 rw\n").size(), 2u);
}

TEST(TargetsParse, TheNumberOfLinesIsLimited) {
    std::string text;

    for (int i = 0; i < 6000; i++)
        text += "1 2 3:4 / /m" + std::to_string(i) + " rw - ext4 /dev/sda1 rw\n";
    EXPECT_EQ(Targets::parseMountinfo(text).size(), 4096u);
}

TEST(TargetsBlock, TheDiskOfAPartition) {
    EXPECT_EQ(Targets::blockOf("/dev/sdb1"), "sdb");
    EXPECT_EQ(Targets::blockOf("/dev/sdb"), "sdb");
    EXPECT_EQ(Targets::blockOf("/dev/nvme0n1p2"), "nvme0n1");
    EXPECT_EQ(Targets::blockOf("/dev/nvme0n1"), "nvme0n1");
    EXPECT_EQ(Targets::blockOf("/dev/mmcblk0p1"), "mmcblk0");
    EXPECT_EQ(Targets::blockOf("tmpfs"), "");
    EXPECT_EQ(Targets::blockOf("/dev/"), "");
    EXPECT_EQ(Targets::blockOf("/dev/mapper/x"), "");
}

TEST(TargetsNormalize, AnAbsolutePathWithoutDotDotIsKept) {
    #ifdef _WIN32
        EXPECT_EQ(Targets::normalize("C:\\Users\\x\\xnote\\"), std::filesystem::path("C:\\Users\\x\\xnote"));
    #else
        EXPECT_EQ(Targets::normalize("/home/x/xnote/"), std::filesystem::path("/home/x/xnote"));
        EXPECT_EQ(Targets::normalize("/home/x/./xnote"), std::filesystem::path("/home/x/xnote"));
    #endif
}

TEST(TargetsNormalize, RelativeDotDotEmptyAndRootAreRefused) {
    tests::install::expectCode([]() {(void)Targets::normalize("");}, ExternalCode::InstallInvalidTarget);
    tests::install::expectCode([]() {(void)Targets::normalize("xnote");}, ExternalCode::InstallInvalidTarget);
    #ifndef _WIN32
        tests::install::expectCode([]() {(void)Targets::normalize("/home/x/../y");}, ExternalCode::InstallInvalidTarget);
        tests::install::expectCode([]() {(void)Targets::normalize("/");}, ExternalCode::InstallInvalidTarget);
    #endif
}

#ifndef _WIN32 // the drives come from /proc/self/mountinfo (a fixture here); Windows asks GetDriveTypeW
    TEST_F(TargetsTest, RemovableDrivesAreTheFlaggedOnesAndTheMediaFolders) {
        const std::vector<xnote::install::RemovableDrive> drives = Targets(this->_opener, this->_config).removable();
        std::set<std::string> labels;

        for (const xnote::install::RemovableDrive& drive: drives)
            labels.insert(drive.label);
        EXPECT_EQ(labels, (std::set<std::string>{"KEY-DEMO", "MY STICK", "flagged", "sd"}));
        for (const xnote::install::RemovableDrive& drive: drives) {
            EXPECT_TRUE(drive.writable);
            EXPECT_GT(drive.totalBytes, 0u);
            EXPECT_EQ(drive.bases, 0u);
            if (drive.label == "KEY-DEMO") {
                EXPECT_EQ(drive.device, "/dev/sdb1");
                EXPECT_EQ(drive.fs, "exfat");
            }
        }
    }

    TEST_F(TargetsTest, TheFixedDiskAndTheRootAreNotRemovable) {
        const Targets targets(this->_opener, this->_config);

        EXPECT_FALSE(targets.isRemovable(this->_root.sub("mnt/mnt/fixed/xnote")));
        EXPECT_TRUE(targets.isRemovable(this->_root.sub("media/KEY-DEMO/xnote")));
        EXPECT_FALSE(targets.isRemovable(this->_root.sub("media")));
        EXPECT_FALSE(targets.isRemovable(this->_root.sub("home/xnote")));
    }

    TEST_F(TargetsTest, ABaseOnAKeyIsCounted) {
        this->_opener.add(this->_root, "media/KEY-DEMO/xnote/bases/notes", "notebook", 0, "Notes");
        for (const xnote::install::RemovableDrive& drive: Targets(this->_opener, this->_config).removable())
            EXPECT_EQ(drive.bases, drive.label == "KEY-DEMO" ? 1u : 0u);
    }

    TEST_F(TargetsTest, AMissingMountinfoGivesNoDrive) {
        this->_config.mountinfo = this->_root.sub("nothing");
        EXPECT_TRUE(Targets(this->_opener, this->_config).removable().empty());
    }

#endif

TEST_F(TargetsTest, FoldersAreTheUsualPlaces) {
    this->_opener.add(this->_root, "home/xnote/bases/notes", "notebook", 0, "Notes");
    const std::vector<xnote::install::FolderTarget> folders = Targets(this->_opener, this->_config).folders();

    ASSERT_EQ(folders.size(), 3u);
    EXPECT_EQ(folders[0].path, this->_root.sub("home/xnote"));
    EXPECT_TRUE(folders[0].exists);
    EXPECT_TRUE(folders[0].writable);
    EXPECT_EQ(folders[0].bases, 1u);
    EXPECT_FALSE(folders[1].exists); // ~/Documents/xnote: not there, its parent is not either
    EXPECT_FALSE(folders[1].writable);
    EXPECT_FALSE(folders[2].exists); // the data folder, to be created under an existing parent
    EXPECT_TRUE(folders[2].writable);
}

TEST_F(TargetsTest, TheDefaultFolderIsXnoteInTheHome) {
    EXPECT_EQ(Targets(this->_opener, this->_config).defaultFolder(), this->_root.sub("home/xnote"));
}

TEST_F(TargetsTest, PayloadIsFoundNextToTheBinaryInLibAndInThePayloadFolder) {
    Targets targets(this->_opener, this->_config);

    EXPECT_TRUE(targets.payload().linuxBinary.empty());
    EXPECT_TRUE(targets.payload().windowsBinary.empty());
    this->put(this->_root.sub("program/xnote"), "fake linux binary");
    EXPECT_EQ(targets.payload().linuxBinary, this->_root.sub("program/xnote"));
    EXPECT_TRUE(targets.payload().windowsBinary.empty());
    this->put(this->_root.sub("program/payload/xnote.exe"), "fake windows binary");
    EXPECT_EQ(targets.payload().windowsBinary, this->_root.sub("program/payload/xnote.exe"));
}

TEST_F(TargetsTest, PayloadInTheLibFolderOfAPackage) {
    this->_config.program = this->_root.make("usr/bin");
    this->put(this->_root.sub("usr/lib/xnote/xnote"), "fake");
    this->put(this->_root.sub("usr/lib/xnote/xnote.exe"), "fake");
    const xnote::install::Payload payload = Targets(this->_opener, this->_config).payload();

    EXPECT_FALSE(payload.linuxBinary.empty());
    EXPECT_FALSE(payload.windowsBinary.empty());
}

TEST_F(TargetsTest, AnUnknownProgramFolderHasNoPayload) {
    this->_config.program.clear();
    EXPECT_TRUE(Targets(this->_opener, this->_config).payload().linuxBinary.empty());
}

TEST_F(TargetsTest, WritableAtTheFolderOrItsParent) {
    EXPECT_TRUE(Targets::writableAt(this->_root.path()));
    EXPECT_TRUE(Targets::writableAt(this->_root.sub("new")));
    EXPECT_FALSE(Targets::writableAt(this->_root.sub("a/b/c")));
    this->put(this->_root.sub("file"), "x");
    EXPECT_FALSE(Targets::writableAt(this->_root.sub("file")));
}
