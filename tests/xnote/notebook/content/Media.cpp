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
##  @file Media.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/notebook/content/Media.hpp"
#include "xnote/storage/TempBase.hpp"
#include <gtest/gtest.h>
#include <string>

using Code = utils::exception::ExternalCode;
using xnote::notebook::Media;
using tests::storage::expectCode;

namespace {

const std::string ID = "3f2a9c1e7b5d4a60918e2c4b6d8f0a12";
const std::string POSTER = "0123456789abcdef0123456789abcdef";

std::string doc(const std::string& extra = "")
{
    return "{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":\"Prototype buoy\"" + extra + "}";
}

}

TEST(Media, ARecordOfTheMinimumIsAccepted) {
    EXPECT_EQ(Media::check(doc()), doc());
}

TEST(Media, TheFullShapeIsKept) {
    const std::string full = "{\"blob\":\"" + ID + "\",\"type\":\"video\",\"title\":{\"en\":\"Basin test\",\"fr\":\"Essai en bassin\"},\"caption\":\"1080p\",\"tags\":[\"lanternfish\",\"test\"],\"poster\":\"" + POSTER + "\",\"width\":1920,\"height\":1080,\"duration\":94}";

    EXPECT_EQ(Media::check(full), full);
    EXPECT_EQ(*Media::blobOf(full), ID);
    EXPECT_EQ(*Media::posterOf(full), POSTER);
    EXPECT_FALSE(Media::posterOf(doc()).has_value());
}

TEST(Media, TextsAreTrimmedAndNullsDropped) {
    EXPECT_EQ(Media::check("{\"blob\":\"" + ID + "\",\"type\":\"pdf\",\"title\":\"  Datasheet \\n\",\"caption\":null,\"poster\":null,\"width\":null}"), "{\"blob\":\"" + ID + "\",\"type\":\"pdf\",\"title\":\"Datasheet\"}");
}

TEST(Media, EveryTypeOfTheListIsAccepted) {
    for (const char* type: {"image", "video", "audio", "gif", "pdf", "model"})
        EXPECT_NO_THROW((void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"" + std::string(type) + "\",\"title\":\"x\"}")) << type;
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"3d\",\"title\":\"x\"}");}, Code::NotebookInvalid); // the POC name
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"svg\",\"title\":\"x\"}");}, Code::NotebookInvalid);
}

TEST(Media, RequiredMembers) {
    expectCode([] {(void)Media::check("{\"type\":\"image\",\"title\":\"x\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"title\":\"x\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("[]");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("not json");}, Code::NotebookInvalid);
}

TEST(Media, TheBlobIdIsAnIdAndNothingElse) {
    for (const char* bad: {"", "short", "3F2A9C1E7B5D4A60918E2C4B6D8F0A12", "../../etc/passwd", "3f2a9c1e7b5d4a60918e2c4b6d8f0a1z", "3f2a9c1e7b5d4a60918e2c4b6d8f0a123"})
        expectCode([&] {(void)Media::check("{\"blob\":\"" + std::string(bad) + "\",\"type\":\"image\",\"title\":\"x\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":12,\"type\":\"image\",\"title\":\"x\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"poster\":\"nope\""));}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"poster\":\"" + ID + "\""));}, Code::NotebookInvalid); // the poster is another blob
}

TEST(Media, TextRules) {
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":\"   \"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":\"a\\u0001b\"}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":\"" + std::string(257, 'x') + "\"}");}, Code::NotebookLimit);
    expectCode([] {(void)Media::check(doc(",\"caption\":\"" + std::string(2001, 'x') + "\""));}, Code::NotebookLimit);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":{\"english\":\"x\"}}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check("{\"blob\":\"" + ID + "\",\"type\":\"image\",\"title\":{}}");}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"caption\":5"));}, Code::NotebookInvalid);
}

TEST(Media, TagsAndNumbers) {
    std::string many = "[";

    for (int i = 0; i < 33; ++i) many += std::string(i ? "," : "") + "\"t" + std::to_string(i) + "\"";
    expectCode([&] {(void)Media::check(doc(",\"tags\":" + many + "]"));}, Code::NotebookLimit);
    expectCode([] {(void)Media::check(doc(",\"tags\":\"one\""));}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"tags\":[\"" + std::string(49, 'x') + "\"]"));}, Code::NotebookLimit);
    expectCode([] {(void)Media::check(doc(",\"width\":-1"));}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"duration\":1.5"));}, Code::NotebookInvalid);
    expectCode([] {(void)Media::check(doc(",\"pages\":1000000001"));}, Code::NotebookInvalid);
    EXPECT_NO_THROW((void)Media::check(doc(",\"pages\":12,\"duration\":0")));
}

TEST(Media, UnknownMembersStay) {
    EXPECT_EQ(Media::check(doc(",\"seed\":\"buoy\"")), doc(",\"seed\":\"buoy\""));
}
