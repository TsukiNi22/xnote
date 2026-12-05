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
##  @file Unplug.cpp

File Description:
##  Tests of the unplug trigger with a fake device probe
\**************************************************************/

#include "xnote/guard/Unplug.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <optional>
#include <cstdint>
#include <string>
#include <map>

namespace {

// folder -> device; a missing folder is gone
struct Devices {
    std::map<std::string, std::uint64_t> folders;

    xnote::guard::DeviceProbe probe(void)
    {
        return [this](const std::filesystem::path& folder) -> std::optional<std::uint64_t> {
            const auto it = this->folders.find(folder.generic_string());

            if (it == this->folders.end()) return std::nullopt;
            return it->second;
        };
    };
};

} // namespace

TEST(Unplug, EmptyByDefault) {
    xnote::guard::Unplug unplug;
    Devices devices;

    EXPECT_TRUE(unplug.empty());
    EXPECT_FALSE(unplug.check(devices.probe()).has_value());
    EXPECT_FALSE(unplug.check({}).has_value());
}

TEST(Unplug, AFolderStillThereIsFine) {
    xnote::guard::Unplug unplug;
    Devices devices;

    devices.folders["/media/key/b-1"] = 7;
    unplug.add("b-1", "/media/key/b-1", devices.probe());
    EXPECT_EQ(unplug.size(), 1u);
    EXPECT_FALSE(unplug.check(devices.probe()).has_value());
}

TEST(Unplug, AFolderGoneFires) {
    xnote::guard::Unplug unplug;
    Devices devices;

    devices.folders["/media/key/b-1"] = 7;
    devices.folders["/home/user.example/b-2"] = 1;
    unplug.add("b-1", "/media/key/b-1", devices.probe());
    unplug.add("b-2", "/home/user.example/b-2", devices.probe());
    devices.folders.erase("/media/key/b-1");
    EXPECT_EQ(unplug.check(devices.probe()), "b-1");
}

TEST(Unplug, AnotherDeviceFires) {
    xnote::guard::Unplug unplug;
    Devices devices;

    devices.folders["/media/key/b-1"] = 7;
    unplug.add("b-1", "/media/key/b-1", devices.probe());
    devices.folders["/media/key/b-1"] = 1; // unmounted: the mount point left behind is on the parent device
    EXPECT_EQ(unplug.check(devices.probe()), "b-1");
}

TEST(Unplug, AFolderNeverSeenIsNotWatched) {
    xnote::guard::Unplug unplug;
    Devices devices;

    unplug.add("b-1", "/nowhere", devices.probe());
    EXPECT_FALSE(unplug.check(devices.probe()).has_value());
}

TEST(Unplug, RemoveStopsTheWatch) {
    xnote::guard::Unplug unplug;
    Devices devices;

    devices.folders["/media/key/b-1"] = 7;
    unplug.add("b-1", "/media/key/b-1", devices.probe());
    unplug.remove("b-1");
    unplug.remove("b-unknown");
    devices.folders.clear();
    EXPECT_TRUE(unplug.empty());
    EXPECT_FALSE(unplug.check(devices.probe()).has_value());
}
