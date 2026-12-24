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
##  @file Redirect.cpp

File Description:
##  Redirect
\**************************************************************/

#include "xnote/net/http/CurlClient.hpp"
#include "tools/ExpectCode.hpp"   // tests::tools::expectCode
#include <gtest/gtest.h>
#include <httplib.h>              // httplib::Server
#include <string>                 // std::string, std::to_string
#include <thread>                 // std::jthread

/* ------------------------------- Local ------------------------------- */

// An instance of the local network is reached, a redirect of it to another local host is not
TEST(NetRedirect, AllowLocalCoversTheCalledHostOnly) {
    httplib::Server server;
    int port = 0;

    server.Get("/same", [](const httplib::Request& request, httplib::Response& response) {
        (void)request;
        response.set_redirect("/end");
    });
    server.Get("/away", [&port](const httplib::Request& request, httplib::Response& response) {
        (void)request;
        response.set_redirect("http://localhost:" + std::to_string(port) + "/end");
    });
    server.Get("/end", [](const httplib::Request& request, httplib::Response& response) {
        (void)request;
        response.set_content("end", "text/plain");
    });
    port = server.bind_to_any_port("127.0.0.1");
    ASSERT_GT(port, 0);

    const std::jthread thread([&server]() {(void)server.listen_after_bind();});
    const std::string base = "http://127.0.0.1:" + std::to_string(port);
    const xnote::net::http::CurlClient client;
    xnote::net::http::Call call;

    server.wait_until_ready();
    call.allowLocal = true;
    call.url = base + "/same";
    EXPECT_EQ(client.send(call, "").body, "end");
    call.url = base + "/away";
    tests::tools::expectCode([&]() { (void)client.send(call, ""); }, utils::exception::ExternalCode::NetBlockedAddress);
    server.stop();
}
