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
##  @file RemoteRoutes.cpp

File Description:
##  The rights of the paired devices: given from this computer only
\**************************************************************/

#include "xnote/api/routes/RemoteRoutes.hpp"
#include "xnote/server/e2e/Remote.hpp"
#include "xnote/server/Router.hpp"
#include <gtest/gtest.h>
#include <string>

using xnote::server::Method;
using xnote::server::Response;

namespace {

class RemoteRoutesTest: public ::testing::Test {
    protected:
        xnote::server::Router _router;
        xnote::server::e2e::Remote _remote{{}, [](xnote::server::Request&) {return xnote::server::Response{};}}; // nothing bound
        xnote::api::RemoteRoutes _routes{_remote};

        void SetUp(void) override {this->_routes.install(this->_router);};

        Response call(const Method method, const std::string& path, const std::string& body, const bool remote)
        {
            xnote::server::Request request;
            request.method = method;
            request.path = path;
            request.body = body;
            request.remote = remote;
            return this->_router.dispatch(request);
        }
};

} // namespace

TEST_F(RemoteRoutesTest, ADeviceGivesItselfNoRight) {
    EXPECT_NE(this->call(Method::Put, "/api/v1/server", R"({"next":{"tools":true}})", true).status, 200);
    EXPECT_NE(this->call(Method::Put, "/api/v1/devices/0000000000000000", R"({"tools":true})", true).status, 200);
    EXPECT_FALSE(this->_remote.getPairing().getNextRights().tools);
    EXPECT_EQ(this->call(Method::Put, "/api/v1/server", R"({"next":{"tools":true}})", false).status, 200);
    EXPECT_TRUE(this->_remote.getPairing().getNextRights().tools);
    EXPECT_FALSE(this->_remote.getPairing().getNextRights().route);
    EXPECT_EQ(this->call(Method::Put, "/api/v1/devices/0000000000000000", R"({"tools":true})", false).status, 404);
}
