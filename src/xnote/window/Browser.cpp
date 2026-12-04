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
##  @file Browser.cpp

File Description:
##  Window backend on the default browser, and the check of the address it opens
\**************************************************************/

#define _Exception
#define _Attribute
#include <utils/utils.hpp>
#include "xnote/window/OpenUrl.hpp"
#include "xnote/window/Browser.hpp"
#include <string_view>
#include <functional>
#include <utility>
#include <string>

// Characters allowed after the scheme: unreserved and reserved ones of RFC 3986 and %, without the quote (no space, quote, < > ^ | ` or \)
_nodiscard static bool url_char(const char c)
{
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return std::string_view("-._~:/?#[]@!$&()*+,;=%").find(c) != std::string_view::npos;
}

bool xnote::window::valid_url(const std::string_view url)
{
    constexpr std::size_t MAX_URL_SIZE = 2048;
    std::string_view rest = url;

    if (url.size() > MAX_URL_SIZE) return false;
    if (rest.starts_with("http://")) rest.remove_prefix(7);
    else if (rest.starts_with("https://")) rest.remove_prefix(8);
    else return false;

    if (rest.empty() || rest.front() == '/') return false; // no host
    for (const char c: rest)
        if (!url_char(c)) return false;
    return true;
}

void xnote::window::Browser::open(const std::string& url)
{
    if (!xnote::window::valid_url(url)) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::WindowInvalidUrl, "the address is not an http(s) one");
    this->_opener(url);
}

xnote::window::Browser::Browser()
: _opener{[](const std::string& url) {xnote::window::open_url(url);}}
{
    /* Nothing */
}

xnote::window::Browser::Browser(std::function<void(const std::string&)> opener)
: _opener{std::move(opener)}
{
    /* Nothing */
}
