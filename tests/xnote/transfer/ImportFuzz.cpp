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
##  @file ImportFuzz.cpp

File Description:
##  Mutated files given to the import: it must refuse them, never crash
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/transfer/container/Container.hpp"
#include "xnote/transfer/Fixtures.hpp"
#include "xnote/transfer/Import.hpp"
#include "tools/Mutate.hpp"
#include <gtest/gtest.h>
#include <random>
#include <vector>
#include <string>

namespace container = xnote::transfer::container;

namespace {

constexpr std::size_t ROUNDS = 1500; // by seed

struct Seed {
    std::string name;
    std::string bytes;
};

std::vector<Seed> seeds(void)
{
    std::vector<Seed> out = {
        {"export.json", R"({"format":"xnote","version":1,"mode":"notebook","records":[{"id":"a1","kind":"page","data":{"title":"T"}}],"attachments":[]})"},
        {"manifest.json", R"({"format":"xnote","version":1,"mode":"notebook"})"},
        {"page.md", "---\ntitle: Fake\ntags: [a, b]\n---\n# Title\nA [[link]] to another page.\n"},
        {"logins.csv", "name,url,username,password\nsite,https://site.example,user,not-a-real-password\n\"q\"\"uote\",,,\n"},
        {"bookmarks.html", "<!DOCTYPE NETSCAPE-Bookmark-file-1><DL><p><DT><A HREF=\"https://a.example\">a</A></DL><p>"},
        {"store.kdbx", std::string("\x03\xd9\xa2\x9a\x67\xfb\x4b\xb5\x01\x00\x04\x00\x02\x10\x00\x00\x00", 17)},
        {"export.1pux", std::string("PK\x03\x04", 4) + std::string(60, '\0')},
        {"graph.graphml", "<graphml><graph><node id=\"a\"/><edge source=\"a\" target=\"a\"/></graph></graphml>"}
    };

    for (const container::Type type: {container::Type::Zip, container::Type::SevenZip, container::Type::TarGz, container::Type::TarZst}) {
        std::vector<xnote::transfer::File> files;
        container::Options options;

        options.type = type;
        files.push_back(xnote::transfer::makeFile("manifest.json", R"({"format":"xnote","version":1,"mode":"notebook"})"));
        files.push_back(xnote::transfer::makeFile("records.json", "[]"));
        const xnote::transfer::File packed = container::pack(std::move(files), options);
        out.push_back({packed.name, std::string(xnote::transfer::textOf(packed.bytes))});
    }
    return out;
}

} // namespace

TEST(ImportFuzz, MutatedFilesAreRefusedOrRead) {
    std::mt19937 random(20261224);

    for (const Seed& seed: seeds()) {
        SCOPED_TRACE(seed.name);
        for (std::size_t round = 0; round < ROUNDS; round++) {
            const std::string input = tests::tools::mutate(seed.bytes, random);

            tests::tools::survives([&] {(void)xnote::transfer::readImport(xnote::transfer::makeFile(seed.name, input), nullptr, "");});
        }
    }
}
