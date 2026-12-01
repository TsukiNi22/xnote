/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 17/10/2026 by @author Tsukini

File Name:
##  @file Notebook.cpp

File Description:
##  Unit tests of the Notebook class (init from the arguments, run)
\**************************************************************/

#define _Exception
#define _Verbose
#include <utils/utils.hpp>
#include "xnote/Notebook.hpp"
#include <gtest/gtest.h>

/* Init */
TEST(Notebook, InitWithoutArgument)
{
    xnote::Notebook core;
    const char* const argv[] = {"xnote", nullptr};

    EXPECT_NO_THROW(core.init(1, argv));
}

TEST(Notebook, InitSetsTheVerboseLevel)
{
    xnote::Notebook core;
    const char* const argv[] = {"xnote", "--verbose", "none", nullptr};

    EXPECT_NO_THROW(core.init(3, argv));
    EXPECT_EQ(utils::verbose::verbose.load(), utils::verbose::Verbose::None);
}

TEST(Notebook, InitRefusesAnInvalidVerboseLevel)
{
    xnote::Notebook core;
    const char* const argv[] = {"xnote", "--verbose", "loud", nullptr};

    EXPECT_THROW(core.init(3, argv), utils::exception::IException);
}

/* Run */
TEST(Notebook, RunDoesNothing)
{
    xnote::Notebook core;

    EXPECT_NO_THROW(core.run());
}
