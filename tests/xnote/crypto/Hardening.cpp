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
##  @file Hardening.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifdef _WIN32
    #include <windows.h>
#endif
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/crypto/Hardening.hpp"
#include <gtest/gtest.h>
#include <cstdint>
#ifndef _WIN32
    #include <sys/resource.h>
    #include <sys/prctl.h>
#endif

/* ------------------------------ hardening ------------------------------ */

TEST(HardeningTest, ProcessIsHardened) {
    const xnote::crypto::HardeningStatus status = xnote::crypto::hardening::hardenProcess();

    EXPECT_TRUE(status.coreDumpsOff);
    EXPECT_GT(status.lockLimit, 0u);
    EXPECT_EQ(status.lockLimit, xnote::crypto::hardening::lockLimit());
    #ifdef _WIN32
        EXPECT_TRUE(status.errorReportingOff);
        EXPECT_NE(SetErrorMode(0) & SEM_NOGPFAULTERRORBOX, 0u);
    #else
        rlimit core{};

        EXPECT_TRUE(status.notDumpable);
        EXPECT_EQ(prctl(PR_GET_DUMPABLE, 0, 0, 0, 0), 0);
        ASSERT_EQ(getrlimit(RLIMIT_CORE, &core), 0);
        EXPECT_EQ(core.rlim_cur, 0u);
        EXPECT_EQ(core.rlim_max, 0u);
        prctl(PR_SET_DUMPABLE, 1, 0, 0, 0); // back for the leak check of the sanitizers at exit
    #endif
}

TEST(HardeningTest, TwiceIsHarmless) {
    (void)xnote::crypto::hardening::hardenProcess();
    EXPECT_TRUE(xnote::crypto::hardening::hardenProcess().coreDumpsOff);
    #ifndef _WIN32
        prctl(PR_SET_DUMPABLE, 1, 0, 0, 0);
    #endif
}
