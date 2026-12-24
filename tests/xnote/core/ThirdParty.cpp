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
##  @file ThirdParty.cpp

File Description:
##  Unit tests of the vendored code: versions, build options
\**************************************************************/

#include "xnote/core/Licenses.hpp"
#include <gtest/gtest.h>
#include <qrcodegen.hpp>
#include <string_view>
#include <pugixml.hpp>
#include <md4c-html.h>
#include <algorithm>
#include <sqlite3.h>
#include <httplib.h>
#include <yyjson.h>
#include <blake3.h>
#include <string>

// Version written in the --licenses list
static std::string_view listedVersion(const std::string_view name)
{
    const std::vector<xnote::core::ThirdParty>& list = xnote::core::third_party();
    auto it = std::find_if(list.begin(), list.end(), [&](const xnote::core::ThirdParty& code) {return code.name == name;});

    return (it == list.end() ? std::string_view() : it->version);
}

/* ------------------------------- SQLite ------------------------------- */

TEST(ThirdParty, SqliteVersion) {
    EXPECT_STREQ(sqlite3_libversion(), "3.54.1");
    EXPECT_EQ(listedVersion("SQLite"), sqlite3_libversion());
}

TEST(ThirdParty, SqliteBuildOptions) {
    EXPECT_EQ(sqlite3_compileoption_used("ENABLE_FTS5"), 1);
    EXPECT_EQ(sqlite3_compileoption_used("OMIT_LOAD_EXTENSION"), 1);
    EXPECT_EQ(sqlite3_compileoption_used("SECURE_DELETE"), 1);
    EXPECT_EQ(sqlite3_compileoption_used("TEMP_STORE=3"), 1);
    EXPECT_EQ(sqlite3_threadsafe(), 1);
}

TEST(ThirdParty, SqliteFts5AndSerialize) {
    sqlite3* db = nullptr;
    sqlite3_int64 size = 0;

    ASSERT_EQ(sqlite3_open(":memory:", &db), SQLITE_OK);
    EXPECT_EQ(sqlite3_exec(db, "CREATE VIRTUAL TABLE search USING fts5(text); INSERT INTO search VALUES ('fake page about example.org');", nullptr, nullptr, nullptr), SQLITE_OK);
    unsigned char* bytes = sqlite3_serialize(db, "main", &size, 0);
    EXPECT_NE(bytes, nullptr);
    EXPECT_GT(size, 0);
    sqlite3_free(bytes);
    EXPECT_EQ(sqlite3_close(db), SQLITE_OK);
}

/* ------------------------------- Exports ------------------------------- */

TEST(ThirdParty, PugixmlVersion) {
    EXPECT_EQ(PUGIXML_VERSION, 1160);
    EXPECT_EQ(listedVersion("pugixml"), "1.16");
}

TEST(ThirdParty, Md4cRendersWithoutRawHtml) {
    std::string html;
    const std::string_view markdown = "**fake** <script>alert(1)</script>";
    void (*append)(const MD_CHAR*, MD_SIZE, void*) = [](const MD_CHAR* text, MD_SIZE size, void* out) {static_cast<std::string*>(out)->append(text, size);};

    ASSERT_EQ(md_html(markdown.data(), markdown.size(), append, &html, MD_FLAG_NOHTML, 0), 0);
    EXPECT_NE(html.find("<strong>fake</strong>"), std::string::npos);
    EXPECT_EQ(html.find("<script>"), std::string::npos);
}

/* ------------------------------- yyjson ------------------------------- */

TEST(ThirdParty, YyjsonVersion) {
    EXPECT_STREQ(YYJSON_VERSION_STRING, "0.13.0");
    EXPECT_EQ(listedVersion("yyjson"), YYJSON_VERSION_STRING);
}

TEST(ThirdParty, YyjsonParse) {
    const std::string_view text = R"({"title": "Fake page", "rev": 3})";
    yyjson_doc* doc = yyjson_read(text.data(), text.size(), 0);

    ASSERT_NE(doc, nullptr);
    EXPECT_EQ(yyjson_get_int(yyjson_obj_get(yyjson_doc_get_root(doc), "rev")), 3);
    EXPECT_STREQ(yyjson_get_str(yyjson_obj_get(yyjson_doc_get_root(doc), "title")), "Fake page");
    yyjson_doc_free(doc);
}

/* ------------------------------- cpp-httplib ------------------------------- */

TEST(ThirdParty, HttplibVersion) {
    EXPECT_STREQ(CPPHTTPLIB_VERSION, "0.69.0");
    EXPECT_EQ(listedVersion("cpp-httplib"), CPPHTTPLIB_VERSION);
}

/* ------------------------------- BLAKE3 ------------------------------- */

TEST(ThirdParty, Blake3Version) {
    EXPECT_STREQ(blake3_version(), "1.8.9");
    EXPECT_EQ(listedVersion("BLAKE3"), blake3_version());
}

/* ------------------------------- Server mode ------------------------------- */

// Monocypher has no version macro: the crypto itself is checked against its vectors (xnote/server/Pake.cpp)
TEST(ThirdParty, ServerModeVersions) {
    EXPECT_EQ(listedVersion("Monocypher"), "4.0.3");
    EXPECT_EQ(listedVersion("QR Code generator"), "1.8.0");
    EXPECT_EQ(listedVersion("noble-curves"), "1.9.7");
    EXPECT_EQ(listedVersion("noble-ciphers"), "1.3.0");
}

TEST(ThirdParty, QrCodeEncodes) {
    EXPECT_GE(qrcodegen::QrCode::encodeText("http://192.0.2.7:8080/#pair=ABCDEF23", qrcodegen::QrCode::Ecc::LOW).getSize(), 21);
}
