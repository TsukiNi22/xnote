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
##  @file Window.cpp

File Description:
##  Unit tests of the choice of the window backend (fake candidates)
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/window/Window.hpp"
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

namespace {
// A backend that only has a name and a flag
class FakeWindow final: public xnote::window::IWindow {
    private:
        std::string _name;
        bool _traces;

    public:
        void open(const std::string&) override                     {}
        void wait(void) override                                   {}
        void close(void) noexcept override                         {}
        bool focus(void) noexcept override                         {return false;};
        _nodiscard bool tracksClose(void) const noexcept override  {return true;};
        _nodiscard bool leavesTraces(void) const noexcept override {return this->_traces;};
        _nodiscard std::string name(void) const override           {return this->_name;};
        FakeWindow(std::string name, const bool traces): _name{std::move(name)}, _traces{traces} {}
};

xnote::window::Candidate fake(const xnote::window::Kind kind, const std::string& name, const bool available, const bool traces)
{
    return {kind, name, [available]() {return available;}, [name, traces](const xnote::window::WindowOptions&) -> std::unique_ptr<xnote::window::IWindow> {return std::make_unique<FakeWindow>(name, traces);}};
}

std::vector<xnote::window::Candidate> chain(const bool webview, const bool app)
{
    return {fake(xnote::window::Kind::Browser, "browser", true, true), fake(xnote::window::Kind::App, "app", app, false), fake(xnote::window::Kind::Webview, "webview", webview, false)};
}
}

TEST(Window, ParseChoice) {
    EXPECT_EQ(xnote::window::parse_choice("auto"), xnote::window::Choice::Auto);
    EXPECT_EQ(xnote::window::parse_choice("webview"), xnote::window::Choice::Webview);
    EXPECT_EQ(xnote::window::parse_choice("app"), xnote::window::Choice::App);
    EXPECT_EQ(xnote::window::parse_choice("browser"), xnote::window::Choice::Browser);
    EXPECT_EQ(xnote::window::parse_choice("none"), xnote::window::Choice::None);
    EXPECT_THROW((void)xnote::window::parse_choice("Auto"), utils::exception::ErrorException);
}

TEST(Window, AutoFollowsTheChain) {
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, {}, chain(true, true))->name(), "webview");
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, {}, chain(false, true))->name(), "app");
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, {}, chain(false, false))->name(), "browser");
}

TEST(Window, SensitiveNeverTakesTheBrowser) {
    xnote::window::WindowOptions options;

    options.sensitive = true;
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, options, chain(false, true))->name(), "app");
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, options, chain(false, false)), nullptr);
    EXPECT_THROW((void)xnote::window::choose_window(xnote::window::Choice::Browser, options, chain(true, true)), utils::exception::ErrorException);
}

TEST(Window, ForcedChoiceAndNone) {
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::None, {}, chain(true, true)), nullptr);
    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::App, {}, chain(true, true))->name(), "app");
    EXPECT_THROW((void)xnote::window::choose_window(xnote::window::Choice::Webview, {}, chain(false, true)), utils::exception::ErrorException);
}

TEST(Window, ACandidateThatCannotStartIsSkipped) {
    xnote::window::Candidate broken = {xnote::window::Kind::Webview, "webview", []() {return true;}, [](const xnote::window::WindowOptions&) -> std::unique_ptr<xnote::window::IWindow> {
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowNoBackend, "no display");
    }};
    const std::vector<xnote::window::Candidate> candidates = {broken, fake(xnote::window::Kind::Browser, "browser", true, true)};

    EXPECT_EQ(xnote::window::choose_window(xnote::window::Choice::Auto, {}, candidates)->name(), "browser"); // the chain goes on
    EXPECT_THROW((void)xnote::window::choose_window(xnote::window::Choice::Webview, {}, candidates), utils::exception::ErrorException); // forced: the reason
}
