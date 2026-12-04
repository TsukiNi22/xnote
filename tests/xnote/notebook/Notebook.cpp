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
##  @file Notebook.cpp

File Description:
##  Unit tests of the Notebook mode service
\**************************************************************/

#include "xnote/notebook/Notebook.hpp"
#include <gtest/gtest.h>
#include <string_view>
#include <algorithm>
#include <vector>

/* ------------------------------- Notebook ------------------------------- */

TEST(Notebook, KindsOfTheMode) {
    const std::vector<std::string_view>& kinds = xnote::notebook::Notebook::kinds();

    EXPECT_EQ(kinds.size(), 8u);
    EXPECT_NE(std::find(kinds.begin(), kinds.end(), "pages"), kinds.end());
    EXPECT_NE(std::find(kinds.begin(), kinds.end(), "journal"), kinds.end());
}

TEST(Notebook, KindsAreValidRecordKinds) {
    // Record kinds: 1 to 32 characters among a-z, 0-9 and _ (StorageInvalidKind otherwise)
    for (const std::string_view kind: xnote::notebook::Notebook::kinds()) {
        EXPECT_FALSE(kind.empty());
        EXPECT_LE(kind.size(), 32u);
        EXPECT_TRUE(std::all_of(kind.begin(), kind.end(), [](const char c) {return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';})) << kind;
    }
}
