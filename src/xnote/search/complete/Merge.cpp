/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 07/12/2026 by @author Tsukini

File Name:
##  @file Merge.cpp

File Description:
##  Merge of the answers of several bases: tier, then score, then the order of the bases
\**************************************************************/

#include "xnote/search/complete/Merge.hpp"
#include <algorithm>
#include <cstddef>
#include <vector>

std::vector<xnote::search::complete::Merged> xnote::search::complete::Merge::results(const std::vector<xnote::search::complete::BaseAnswer>& answers, const std::size_t limit)
{
    struct Entry {
        std::size_t base = 0; // order of the bases
        std::size_t rank = 0; // order inside its base
        const xnote::search::Result* result = nullptr;
    };
    std::vector<Entry> all;
    std::vector<xnote::search::complete::Merged> out;

    for (std::size_t base = 0; base < answers.size(); ++base)
        for (std::size_t rank = 0; rank < answers[base].results.size(); ++rank)
            all.push_back({base, rank, &answers[base].results[rank]});
    std::stable_sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) {
        if (a.result->tier != b.result->tier) return a.result->tier > b.result->tier;
        if (a.result->score != b.result->score) return a.result->score > b.result->score;
        return a.base != b.base ? a.base < b.base : a.rank < b.rank;
    });
    for (std::size_t i = 0; i < all.size() && i < limit; ++i)
        out.push_back({answers[all[i].base].base, *all[i].result});
    return out;
}
