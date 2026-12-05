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
##  @file Assets.cpp

File Description:
##  Unit tests of the web UI files: the embedded pack, a folder (--web-dir), the cache headers
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/ui/Assets.hpp"
#include "xnote/ui/Pack.hpp"
#include "xnote/ui/Mime.hpp"
#include "tools/TempDir.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

#ifndef _WIN32
    #include <cstdio>
    #include <array>
#endif

// Request GET of a path, with the If-None-Match header when given
static xnote::server::Request get(const std::string& path, const std::string& noneMatch = "")
{
    xnote::server::Request request;

    request.path = path;
    if (!noneMatch.empty()) request.headers["if-none-match"] = noneMatch;
    return request;
}

static void write(const std::filesystem::path& file, const std::string& content)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << content;
}

// Folder of a small web UI: index, a script, and what must stay hidden
static void makeWebDir(const tests::tools::TempDir& dir)
{
    write(dir / "index.html", "<!doctype html><title>fake</title>");
    write(dir / "js/app.js", "console.log(1);");
    write(dir / "css/base.css", "body {}");
    write(dir / ".secret", "hidden");
    write(dir / "tests/a.test.js", "test");
}

/* ------------------------------- Embedded pack ------------------------------- */

TEST(Assets, PackHasTheIndexPage) {
    xnote::ui::Assets assets;
    std::optional<xnote::ui::Asset> index = assets.find("/index.html");

    ASSERT_TRUE(index.has_value());
    EXPECT_EQ(index->mime, "text/html; charset=utf-8");
    EXPECT_TRUE(index->gzip);
    EXPECT_EQ(index->etag.size(), 64u); // SHA-256 in hex
    EXPECT_FALSE(assets.fromFolder());
}

TEST(Assets, RootIsTheIndexPage) {
    xnote::ui::Assets assets;
    std::optional<xnote::ui::Asset> root = assets.find("/");
    std::optional<xnote::ui::Asset> index = assets.find("/index.html");

    ASSERT_TRUE(root.has_value());
    ASSERT_TRUE(index.has_value());
    EXPECT_EQ(root->etag, index->etag);
    EXPECT_EQ(root->body, index->body);
}

TEST(Assets, PackBodyIsGzip) {
    xnote::ui::Assets assets;
    std::optional<xnote::ui::Asset> index = assets.find("/index.html");

    ASSERT_TRUE(index.has_value());
    ASSERT_GT(index->body.size(), 2u);
    EXPECT_EQ(static_cast<unsigned char>(index->body[0]), 0x1f); // gzip magic
    EXPECT_EQ(static_cast<unsigned char>(index->body[1]), 0x8b);
}

TEST(Assets, PackIsSortedAndEntriesAreServed) {
    xnote::ui::Assets assets;

    ASSERT_GT(xnote::ui::pack_count, 10u);
    for (std::size_t i = 0; i < xnote::ui::pack_count; ++i) {
        const xnote::ui::PackEntry& entry = xnote::ui::pack_entries[i];

        if (i > 0) EXPECT_LT(std::string(xnote::ui::pack_entries[i - 1].path), std::string(entry.path)); // the bisection needs it
        EXPECT_EQ(std::string(entry.mime), std::string(xnote::ui::mime_of(entry.path))) << entry.path; // the table of the script and the C++ one agree
        EXPECT_GT(entry.size, 0u) << entry.path;
        ASSERT_TRUE(assets.find(entry.path).has_value()) << entry.path;
    }
}

TEST(Assets, PackPathsMatchTheIndex) {
    xnote::ui::Assets assets;
    std::vector<std::string> paths = assets.paths();

    ASSERT_EQ(paths.size(), xnote::ui::pack_count);
    EXPECT_TRUE(std::is_sorted(paths.begin(), paths.end()));
    EXPECT_NE(std::find(paths.begin(), paths.end(), "/index.html"), paths.end());
}

TEST(Assets, PackLeavesTheDevelopmentFilesOut) {
    xnote::ui::Assets assets;

    for (const std::string& path: assets.paths()) {
        EXPECT_FALSE(path.starts_with("/tests/")) << path;
        EXPECT_FALSE(path.ends_with(".md")) << path;
        EXPECT_EQ(path.find("/."), std::string::npos) << path;
    }
}

#ifndef _WIN32
    // The gzip bytes decompress to the file of web/ (gzip -dc: the test has no zlib)
    TEST(Assets, PackIndexIsTheFileOfWeb) {
        const std::filesystem::path web = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path().parent_path() / "web";
        xnote::ui::Assets assets;
        std::optional<xnote::ui::Asset> index = assets.find("/index.html");
        tests::tools::TempDir dir;

        ASSERT_TRUE(index.has_value());
        write(dir / "index.html.gz", index->body);
        FILE* pipe = popen(("gzip -dc '" + (dir / "index.html.gz").string() + "'").c_str(), "r");
        ASSERT_NE(pipe, nullptr);

        std::string content;
        std::array<char, 4096> chunk;
        for (std::size_t read = 0; (read = fread(chunk.data(), 1, chunk.size(), pipe)) > 0;)
            content.append(chunk.data(), read);
        ASSERT_EQ(pclose(pipe), 0);

        std::ifstream file(web / "index.html", std::ios::binary);
        const std::string expected((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        ASSERT_FALSE(expected.empty());
        EXPECT_EQ(content, expected);
    }
#endif

/* ------------------------------- Paths ------------------------------- */

TEST(Assets, UnknownPathIsNone) {
    xnote::ui::Assets assets;

    EXPECT_FALSE(assets.find("/nothing-here.js").has_value());
    EXPECT_FALSE(assets.find("").has_value());
    EXPECT_FALSE(assets.find("index.html").has_value()); // always from the root
}

TEST(Assets, UnsafePathsAreNone) {
    xnote::ui::Assets assets;

    for (const char* path: {"/../index.html", "/js/../index.html", "/./index.html", "//index.html", "/js//a.js", "/.hidden", "/js/.hidden.js",
                            "/tests/api.test.js", "/README.md-not-there", "/C:/windows", "/a\\b", "/{id}", "/index.html/"})
        EXPECT_FALSE(assets.find(path).has_value()) << path;
    EXPECT_FALSE(assets.find(std::string("/index.html\0x", 13)).has_value()); // a null byte
    EXPECT_FALSE(assets.find("/" + std::string(600, 'a')).has_value()); // too long
}

/* ------------------------------- serve ------------------------------- */

TEST(Assets, ServeHasTheHeaders) {
    xnote::ui::Assets assets;
    xnote::server::Response response = assets.serve(get("/index.html"));

    EXPECT_EQ(response.status, 200);
    EXPECT_EQ(response.contentType, "text/html; charset=utf-8");
    EXPECT_EQ(response.headers["Content-Encoding"], "gzip");
    EXPECT_EQ(response.headers["Vary"], "Accept-Encoding");
    EXPECT_EQ(response.headers["Cache-Control"], "no-cache"); // keep it, but ask again: the names are not hashed
    EXPECT_EQ(response.headers["X-Content-Type-Options"], "nosniff");
    ASSERT_EQ(response.headers["ETag"].size(), 66u); // the quoted hex
    EXPECT_EQ(response.headers["ETag"].front(), '"');
    EXPECT_EQ(response.headers["ETag"].back(), '"');
    EXPECT_FALSE(response.body.empty());
}

TEST(Assets, ServeRootIsTheIndexPage) {
    xnote::ui::Assets assets;

    EXPECT_EQ(assets.serve(get("/")).body, assets.serve(get("/index.html")).body);
}

TEST(Assets, ServeAnswers304OnTheSameEtag) {
    xnote::ui::Assets assets;
    const std::string etag = assets.serve(get("/index.html")).headers["ETag"];
    xnote::server::Response response = assets.serve(get("/index.html", etag));

    EXPECT_EQ(response.status, 304);
    EXPECT_TRUE(response.body.empty());
    EXPECT_EQ(response.headers["ETag"], etag);
    EXPECT_EQ(response.headers["Cache-Control"], "no-cache");
    EXPECT_EQ(response.headers.count("Content-Encoding"), 0u); // nothing to decode
}

TEST(Assets, ServeEtagListWeakAndStar) {
    xnote::ui::Assets assets;
    const std::string etag = assets.serve(get("/index.html")).headers["ETag"];

    EXPECT_EQ(assets.serve(get("/index.html", "W/" + etag)).status, 304);
    EXPECT_EQ(assets.serve(get("/index.html", "\"other\", " + etag)).status, 304);
    EXPECT_EQ(assets.serve(get("/index.html", "*")).status, 304);
    EXPECT_EQ(assets.serve(get("/index.html", "\"other\"")).status, 200);
    EXPECT_EQ(assets.serve(get("/index.html", etag.substr(1, 64))).status, 200); // not quoted: not a tag
    EXPECT_EQ(assets.serve(get("/index.html", "\"" + etag.substr(1, 63) + "\"")).status, 200); // one character short
}

TEST(Assets, ServeEtagIsPerFile) {
    xnote::ui::Assets assets;
    const std::string index = assets.serve(get("/index.html")).headers["ETag"];
    const std::vector<std::string> paths = assets.paths();
    const auto other = std::find_if(paths.begin(), paths.end(), [&](const std::string& path) {return path.ends_with(".css");});

    ASSERT_NE(other, paths.end());
    EXPECT_EQ(assets.serve(get(*other, index)).status, 200); // the tag of another file is not this file's
}

TEST(Assets, ServeNotFoundAndMethods) {
    xnote::ui::Assets assets;
    xnote::server::Response missing = assets.serve(get("/nothing-here.js"));
    xnote::server::Request post = get("/index.html");

    EXPECT_EQ(missing.status, 404);
    EXPECT_EQ(missing.contentType, "text/plain; charset=utf-8");
    post.method = xnote::server::Method::Post;
    xnote::server::Response refused = assets.serve(post);
    EXPECT_EQ(refused.status, 405);
    EXPECT_EQ(refused.headers["Allow"], "GET");
    EXPECT_TRUE(refused.body == "Method not allowed");
}

/* ------------------------------- Folder (--web-dir) ------------------------------- */

TEST(Assets, FolderServesItsFiles) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;

    makeWebDir(dir);
    assets.setWebDir(dir.path());
    EXPECT_TRUE(assets.fromFolder());

    std::optional<xnote::ui::Asset> script = assets.find("/js/app.js");
    ASSERT_TRUE(script.has_value());
    EXPECT_EQ(script->body, "console.log(1);");
    EXPECT_EQ(script->mime, "text/javascript; charset=utf-8");
    EXPECT_FALSE(script->gzip);
    EXPECT_TRUE(script->etag.empty());
    ASSERT_TRUE(assets.find("/").has_value());
    EXPECT_EQ(assets.find("/")->body, "<!doctype html><title>fake</title>");
}

TEST(Assets, FolderReadsAtEachRequest) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;

    makeWebDir(dir);
    assets.setWebDir(dir.path());
    write(dir / "js/app.js", "console.log(2);");
    EXPECT_EQ(assets.find("/js/app.js")->body, "console.log(2);");
    write(dir / "js/new.js", "new");
    EXPECT_TRUE(assets.find("/js/new.js").has_value());
}

TEST(Assets, FolderHidesWhatTheScriptLeavesOut) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;

    makeWebDir(dir);
    assets.setWebDir(dir.path());
    EXPECT_FALSE(assets.find("/.secret").has_value());
    EXPECT_FALSE(assets.find("/tests/a.test.js").has_value());
    EXPECT_FALSE(assets.find("/../" + dir.path().filename().string() + "/index.html").has_value());
    EXPECT_FALSE(assets.find("/js").has_value()); // a folder
    EXPECT_FALSE(assets.find("/js/").has_value());
    EXPECT_EQ(assets.paths(), (std::vector<std::string>{"/css/base.css", "/index.html", "/js/app.js"}));
}

#ifndef _WIN32
    TEST(Assets, FolderRefusesALinkOutOfTheFolder) {
        tests::tools::TempDir dir;
        tests::tools::TempDir outside;
        xnote::ui::Assets assets;

        makeWebDir(dir);
        write(outside / "private.txt", "not for the page");
        std::filesystem::create_symlink(outside / "private.txt", dir / "link.txt");
        std::filesystem::create_directory_symlink(outside.path(), dir / "linked");
        assets.setWebDir(dir.path());
        EXPECT_FALSE(assets.find("/link.txt").has_value());
        EXPECT_FALSE(assets.find("/linked/private.txt").has_value());
    }

    TEST(Assets, FolderRefusesAHugeFile) {
        tests::tools::TempDir dir;
        xnote::ui::Assets assets;

        makeWebDir(dir);
        std::ofstream big(dir / "big.bin", std::ios::binary);
        big.seekp(33ll * 1024 * 1024); // sparse: no disk used
        big.put('x');
        big.close();
        assets.setWebDir(dir.path());
        EXPECT_FALSE(assets.find("/big.bin").has_value()); // the limit is 32 MiB
    }
#endif

TEST(Assets, FolderServeNeverKeepsAndHasNoEtag) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;

    makeWebDir(dir);
    assets.setWebDir(dir.path());
    xnote::server::Response response = assets.serve(get("/js/app.js", "*"));

    EXPECT_EQ(response.status, 200); // no tag: no 304, even with "*"
    EXPECT_EQ(response.headers["Cache-Control"], "no-store");
    EXPECT_EQ(response.headers.count("ETag"), 0u);
    EXPECT_EQ(response.headers.count("Content-Encoding"), 0u);
    EXPECT_EQ(response.body, "console.log(1);");
}

TEST(Assets, SetWebDirNeedsAnIndex) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;
    const utils::exception::InternalCode code = static_cast<utils::exception::InternalCode>(utils::exception::ExternalCode::UiWebDirInvalid);

    // Missing folder
    try {
        assets.setWebDir(dir / "missing");
        FAIL() << "no exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), code);
    }
    // Folder without index.html
    write(dir / "other.html", "x");
    try {
        assets.setWebDir(dir.path());
        FAIL() << "no exception";
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), code);
    }
    EXPECT_FALSE(assets.fromFolder()); // the pack stays
    EXPECT_TRUE(assets.find("/index.html").has_value());
}

TEST(Assets, PathsOfAFolderSkipUnsafeNames) {
    tests::tools::TempDir dir;
    xnote::ui::Assets assets;

    makeWebDir(dir);
    write(dir / "{id}.js", "x"); // would be a parameter of the router
    assets.setWebDir(dir.path());
    const std::vector<std::string> paths = assets.paths();

    EXPECT_EQ(std::find(paths.begin(), paths.end(), "/{id}.js"), paths.end());
}

/* ------------------------------- sensitive session (M2) ------------------------------- */

TEST(Assets, NoStoreIsOffByDefault) {
    xnote::ui::Assets assets;

    EXPECT_FALSE(assets.noStore());
}

TEST(Assets, NoStoreDropsTheEtagAndThe304) {
    xnote::ui::Assets assets;
    const std::string etag = assets.serve(get("/index.html")).headers["ETag"];

    assets.setNoStore();
    assets.setNoStore(); // a latch: twice is once
    xnote::server::Response response = assets.serve(get("/index.html", etag));

    EXPECT_TRUE(assets.noStore());
    EXPECT_EQ(response.status, 200);
    EXPECT_FALSE(response.body.empty());
    EXPECT_EQ(response.headers["Cache-Control"], "no-store");
    EXPECT_EQ(response.headers.count("ETag"), 0u);
}
