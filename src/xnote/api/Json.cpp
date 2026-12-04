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
##  @file Json.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#include "xnote/api/Json.hpp"
#include <string_view>
#include <optional>
#include <yyjson.h>
#include <cstdint>
#include <cstddef>
#include <string>

xnote::api::Json::Json(xnote::api::Json&& other) noexcept
{
    /* Nothing */
}

xnote::api::Json::~Json() noexcept
{
    /* Nothing */
}

xnote::api::Json xnote::api::Json::parse(const std::string_view text, const std::size_t maxSize)
{
    /* Nothing */
    return {};
}

bool xnote::api::Json::isObject(void) const
{
    /* Nothing */
    return {};
}

std::optional<std::string> xnote::api::Json::getString(const std::string_view key) const
{
    /* Nothing */
    return {};
}

std::optional<std::int64_t> xnote::api::Json::getInt(const std::string_view key) const
{
    /* Nothing */
    return {};
}

std::optional<std::string> xnote::api::Json::getRaw(const std::string_view key) const
{
    /* Nothing */
    return {};
}

std::string xnote::api::Json::data(const std::string_view json, const std::uint64_t rev)
{
    /* Nothing */
    return {};
}

std::string xnote::api::Json::error(const std::string_view code, const std::string_view message, const std::string_view info)
{
    /* Nothing */
    return {};
}
