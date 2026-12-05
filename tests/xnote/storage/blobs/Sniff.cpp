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
##  @file Sniff.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/storage/blobs/Sniff.hpp"
#include "xnote/storage/TempBase.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

using xnote::storage::blobs::BlobType;
using xnote::storage::blobs::Sniff;

namespace {

std::vector<std::uint8_t> raw(const std::string& text, const std::size_t pad = 64)
{
    std::vector<std::uint8_t> out(text.begin(), text.end());

    out.resize(std::max(out.size(), pad), 0x41);
    return out;
}

std::vector<std::uint8_t> ftyp(const std::string& brand)
{
    std::vector<std::uint8_t> out = {0, 0, 0, 0x18, 'f', 't', 'y', 'p'};

    out.insert(out.end(), brand.begin(), brand.end());
    out.resize(32, 0);
    return out;
}

}

TEST(BlobSniff, MagicNumbersGiveTheType) {
    EXPECT_EQ(Sniff::detect(std::vector<std::uint8_t>{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0}, "").mime, "image/png");
    EXPECT_EQ(Sniff::detect(std::vector<std::uint8_t>{0xFF, 0xD8, 0xFF, 0xE0, 0}, "image/jpeg").mime, "image/jpeg");
    EXPECT_EQ(Sniff::detect(raw("GIF89a"), "image/gif").type, BlobType::Gif);
    EXPECT_EQ(Sniff::detect(raw(std::string("RIFF\0\0\0\0WEBPVP8 ", 16), 40), "").mime, "image/webp");
    EXPECT_EQ(Sniff::detect(ftyp("isom"), "video/mp4").type, BlobType::Video);
    EXPECT_EQ(Sniff::detect(ftyp("M4A "), "audio/mp4").type, BlobType::Audio);
    EXPECT_EQ(Sniff::detect(ftyp("avif"), "").mime, "image/avif");
    EXPECT_EQ(Sniff::detect(raw("fLaC"), "audio/flac").mime, "audio/flac");
    EXPECT_EQ(Sniff::detect(raw("%PDF-1.7\n"), "application/pdf").type, BlobType::Pdf);
    EXPECT_EQ(Sniff::detect(raw("glTF"), "").mime, "model/gltf-binary");
    EXPECT_EQ(Sniff::detect(raw("ID3"), "audio/mpeg").mime, "audio/mpeg");
}

TEST(BlobSniff, TheContentWinsInsideAFamily) {
    const xnote::storage::blobs::Sniffed sniffed = Sniff::detect(std::vector<std::uint8_t>{0xFF, 0xD8, 0xFF, 0xE0, 0}, "image/png; charset=binary");

    EXPECT_EQ(sniffed.mime, "image/jpeg");
}

TEST(BlobSniff, AnotherFamilyIsRefused) {
    tests::storage::expectCode([] {(void)Sniff::detect(std::vector<std::uint8_t>{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0}, "video/mp4");}, utils::exception::ExternalCode::StorageBlobMime);
    tests::storage::expectCode([] {(void)Sniff::detect(raw("%PDF-1.4\n"), "image/png");}, utils::exception::ExternalCode::StorageBlobMime);
}

TEST(BlobSniff, ActiveContentAndUnknownFilesAreRefused) {
    for (const char* text: {"<svg xmlns=\"http://www.w3.org/2000/svg\"></svg>", "<!doctype html><script>1</script>", "<?xml version=\"1.0\"?><a/>", "MZ\x90\x00 an executable", "PK\x03\x04 an archive", "plain text example"}) {
        for (const char* declared: {"", "application/octet-stream", "image/svg+xml", "text/html", "image/png", "model/obj"})
            tests::storage::expectCode([&] {(void)Sniff::detect(raw(text), declared);}, utils::exception::ExternalCode::StorageBlobMime);
    }
}

TEST(BlobSniff, EmptyContentIsRefused) {
    tests::storage::expectCode([] {(void)Sniff::detect({}, "image/png");}, utils::exception::ExternalCode::StorageBlobMime);
}

TEST(BlobSniff, ModelsWithoutAMagicNumberNeedTheirShape) {
    EXPECT_EQ(Sniff::detect(raw("{\"asset\": {\"version\": \"2.0\"}}"), "model/gltf+json").type, BlobType::Model);
    EXPECT_EQ(Sniff::detect(raw("# a mesh\nv 0 0 0\nv 1 0 0\nf 1 2 1\n"), "model/obj").mime, "model/obj");
    EXPECT_EQ(Sniff::detect(raw("solid cube\nfacet normal 0 0 1\n"), "model/stl").mime, "model/stl");
    tests::storage::expectCode([] {(void)Sniff::detect(raw("{\"hello\": 1}"), "model/gltf+json");}, utils::exception::ExternalCode::StorageBlobMime);
    tests::storage::expectCode([] {(void)Sniff::detect(raw("v 0 0 0\n"), "");}, utils::exception::ExternalCode::StorageBlobMime); // no declared model type: nothing to decide on
    tests::storage::expectCode([] {(void)Sniff::detect(raw("not a mesh at all\n"), "model/obj");}, utils::exception::ExternalCode::StorageBlobMime);
}

TEST(BlobSniff, TheTableIsCoherent) {
    for (const char* mime: {"image/png", "image/gif", "video/webm", "audio/flac", "application/pdf", "model/stl"}) {
        const std::optional<BlobType> type = Sniff::typeOf(mime);

        ASSERT_TRUE(type.has_value()) << mime;
        EXPECT_FALSE(Sniff::typeName(*type).empty());
        EXPECT_NE(Sniff::extension(mime), "bin");
    }
    EXPECT_FALSE(Sniff::typeOf("image/svg+xml").has_value());
    EXPECT_EQ(Sniff::extension("text/html"), "bin");
}
