/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 23/12/2026 by @author Tsukini

File Name:
##  @file Timing.hpp

File Description:
##  Time bounds of the tests, wider in an AddressSanitizer build (several times slower)
\**************************************************************/

#ifndef TIMING_H
    #define TIMING_H

    //----------------------------------------------------------------//
    /* DEFINE */

    // GCC defines the macro, clang answers __has_feature
    #if defined(__SANITIZE_ADDRESS__)
        #define XNOTE_TEST_ASAN
    #elif defined(__has_feature)
        #if __has_feature(address_sanitizer)
            #define XNOTE_TEST_ASAN
        #endif
    #endif

namespace tests::tools { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

#ifdef XNOTE_TEST_ASAN
    inline constexpr long long TIME_FACTOR = 4;
#else
    inline constexpr long long TIME_FACTOR = 1;
#endif

} // namespace end
#endif /* TIMING_H */
