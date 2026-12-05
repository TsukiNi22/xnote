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
##  @file Chromium.cpp

File Description:
##  Chromium-like --app window: the arguments, the RAM profile, the child
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/Chromium.hpp"
#include "xnote/window/OpenUrl.hpp"
#include <string_view>
#include <filesystem>
#include <utility>
#include <string>
#include <vector>

std::filesystem::path xnote::window::find_executable(const std::vector<std::string>& names, const std::string_view pathList)
{
    /* Phase 2: split pathList on ':' (';' on Windows), first regular executable file of the names */
    (void)names;
    (void)pathList;
    return {};
}

std::vector<std::string> xnote::window::chromium_arguments(const std::filesystem::path& program, const std::string& url, const std::filesystem::path& profile, const xnote::window::WindowOptions& options)
{
    /* Phase 2: --app=<url> --user-data-dir=<profile> --no-first-run ... --window-size=WxH */
    (void)program;
    (void)url;
    (void)profile;
    (void)options;
    return {};
}

void xnote::window::RamProfile::create(const bool sensitive)
{
    /* Phase 2: profile_root(sensitive) + a random name, 0700 */
    (void)sensitive;
}

void xnote::window::RamProfile::wipe(void) noexcept
{
    /* Phase 2: overwrite the files with zeros, remove the folder */
}

void xnote::window::Chromium::open(const std::string& url)
{
    /* Phase 2: valid_url, profile, argument array, child */
    (void)url;
}

void xnote::window::Chromium::wait(void)
{
    /* Phase 2 */
}

void xnote::window::Chromium::close(void) noexcept
{
    /* Phase 2 */
}

xnote::window::Chromium::Chromium(std::filesystem::path program, xnote::window::WindowOptions options)
: _program{std::move(program)}, _options{std::move(options)}
{
    /* Nothing */
}

bool xnote::window::Chromium::focus(void) noexcept
{
    return false;
}

xnote::window::RamProfile::~RamProfile()
{
    this->wipe();
}

xnote::window::Chromium::~Chromium()
{
    this->close();
}
