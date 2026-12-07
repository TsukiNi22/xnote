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
##  @file Search.cpp

File Description:
##  The search routes of M5 on the real binary: Open base, sealed base with a decoy, the demo base
\**************************************************************/

#define _Manip
#include <utils/utils.hpp>
#include "E2e.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>

using tests::e2e::E2eTest;
using tests::e2e::has;

namespace {

const std::string PASS = "fake passphrase one";
const std::string DURESS = "fake duress passphrase";

bool inside(const std::string& body, const std::string& text)
{
    return body.find(text) != std::string::npos;
}

std::string b64(const std::string& text)
{
    return utils::smanip::codec::Base64Codec().encode(text);
}

class SearchE2e: public E2eTest {
    protected:
        std::string page(const std::string& base, const std::string& id, const std::string& title, const std::string& body, const std::string& tag)
        {
            const httplib::Result written = this->send("POST", "/api/v1/b/" + base + "/pages", R"({"author":"Ana Example","id":")" + id + R"(","data":{"title":")" + title + R"(","body":")" + body + R"(","tags":[")" + tag + R"("]}})");

            EXPECT_TRUE(written);
            if (!written) return {};
            EXPECT_EQ(written->status, 201) << written->body;
            return written->body;
        }

        std::string get(const std::string& target, const int status = 200)
        {
            const httplib::Result result = this->send("GET", target);

            EXPECT_TRUE(result) << target;
            if (!result) return {};
            EXPECT_EQ(result->status, status) << target << " " << result->body;
            return result->body;
        }

        // A Restricted Profiler base with a decoy region (a Notebook is always Open); its id
        std::string createSealed(void)
        {
            const httplib::Result created = this->send("POST", "/api/v1/bases", R"({"mode":"profiler","preset":"restricted","name":"Case example","owner":"Ana Example","alias":"Otter","passphrase":")" + b64(PASS)
                + R"(","duress":{"passphrase":")" + b64(DURESS) + R"(","action":"decoy"}})");

            EXPECT_TRUE(created);
            if (!created) return {};
            EXPECT_EQ(created->status, 201) << created->body;
            const std::size_t at = created->body.find("\"id\":\"b-");

            return at == std::string::npos ? std::string() : created->body.substr(at + 6, 14);
        }
};

} // namespace

TEST_F(SearchE2e, TheSearchRoutesRunOnAnOpenAndASealedBase) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--bases-dir", (this->_dir / "bases").string(), (this->_dir / "base").string()}));
    ASSERT_NO_FATAL_FAILURE(this->login());
    this->page("notebook", "p1", "Sensor calibration", "Calibrate the pressure sensor of the buoy.", "hardware");
    this->page("notebook", "p2", "Barometer drift", "The pressure sensor of the buoy drifts.", "hardware");

    // One base: search (5.A), completion, related, classify, recents
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/search?q=sensor"), "\"id\":\"p1\""));
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/complete?q=bar&field=title"), "\"text\":\"Barometer drift\""));
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/complete?field=tag"), "{\"text\":\"hardware\",\"count\":2"));
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/search/related?kind=pages&id=p1"), "\"id\":\"p2\""));
    const httplib::Result classified = this->send("POST", "/api/v1/b/notebook/search/classify", R"({"text":"the pressure sensor of the buoy"})");

    ASSERT_TRUE(classified);
    EXPECT_EQ(classified->status, 200) << classified->body;
    EXPECT_TRUE(has(classified, "\"section\":\"pages\""));
    ASSERT_EQ(this->send("PUT", "/api/v1/b/notebook/palette/recents", R"({"items":["pages:p1"]})")->status, 200);
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/palette/recents"), "\"items\":[\"pages:p1\"]"));

    // A sealed base: searched from itself (with the Open one), never from the Open base
    const std::string id = this->createSealed();

    ASSERT_EQ(id.size(), 14u);
    this->page(id, "s1", "Sensor of the case", "A marker sensor quokkaword.", "secret");
    ASSERT_EQ(this->send("PUT", "/api/v1/b/" + id + "/palette/recents", R"({"items":["pages:s1"]})")->status, 200);
    const std::string fromOpen = this->get("/api/v1/search?from=notebook&q=sensor");

    EXPECT_TRUE(inside(fromOpen, "{\"base\":\"notebook\",\"kind\":\"pages\",\"id\":\"p1\""));
    EXPECT_EQ(fromOpen.find(id), std::string::npos) << fromOpen;
    EXPECT_EQ(fromOpen.find("quokkaword"), std::string::npos);
    const std::string fromSealed = this->get("/api/v1/search?from=" + id + "&q=sensor");

    EXPECT_TRUE(inside(fromSealed, "{\"base\":\"" + id + "\",\"kind\":\"pages\",\"id\":\"s1\""));
    EXPECT_TRUE(inside(fromSealed, "{\"base\":\"notebook\",\"kind\":\"pages\",\"id\":\"p1\""));

    // Locked: the recents go, the decoy opened by the duress passphrase knows nothing of the real region
    ASSERT_EQ(this->send("POST", "/api/v1/bases/" + id + "/lock", "{}")->status, 200);
    EXPECT_EQ(this->get("/api/v1/search?from=notebook&q=sensor").find(id), std::string::npos);
    EXPECT_EQ(this->get("/api/v1/search?from=" + id + "&q=sensor", 423).find("quokkaword"), std::string::npos);
    const httplib::Result decoy = this->send("POST", "/api/v1/bases/" + id + "/unlock", "{\"passphrase\":\"" + b64(DURESS) + "\",\"readOnly\":false}");

    ASSERT_TRUE(decoy);
    ASSERT_EQ(decoy->status, 200) << decoy->body;
    EXPECT_TRUE(inside(this->get("/api/v1/b/" + id + "/palette/recents"), "\"items\":[]"));
    const std::string fromDecoy = this->get("/api/v1/search?from=" + id + "&q=quokkaword");

    EXPECT_FALSE(inside(fromDecoy, "\"id\":\"s1\"")) << fromDecoy;
    EXPECT_TRUE(inside(this->get("/api/v1/b/" + id + "/search?q=quokkaword"), "\"total\":0"));
}

TEST_F(SearchE2e, TheSearchRoutesRunOnTheDemoBase) {
    ASSERT_NO_FATAL_FAILURE(this->launch({"--demo"}));
    ASSERT_NO_FATAL_FAILURE(this->login());

    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/complete?field=section"), "{\"text\":\"pages\""));
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/search?q=a&group=kind"), "\"groups\":["));
    EXPECT_TRUE(inside(this->get("/api/v1/search?from=notebook&q=a"), "\"bases\":[{\"base\":\"notebook\""));
    EXPECT_TRUE(inside(this->get("/api/v1/b/notebook/palette/recents"), "\"items\":[]"));
}
