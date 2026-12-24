/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini
Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file RequestFuzz.cpp

File Description:
##  Mutated requests of the text tool: answered or refused
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/profiler/text/Request.hpp"
#include "tools/Mutate.hpp"
#include <gtest/gtest.h>
#include <random>
#include <string>

namespace {

constexpr std::size_t ROUNDS = 4000;

} // namespace

TEST(RequestFuzz, MutatedRequestsAreAnsweredOrRefused) {
    static const std::string SEED = R"j({"text":"Fake text, send it asap. éàü","set":"cleanup","mode":"correct","rules":[{"match":"(a+)","replace":"$1"}]})j";
    std::mt19937 random(3);

    for (std::size_t round = 0; round < ROUNDS; round++) {
        const std::string input = tests::tools::mutate(SEED, random);

        tests::tools::survives([&] {(void)xnote::profiler::text::rewrite(input);});
    }
}
