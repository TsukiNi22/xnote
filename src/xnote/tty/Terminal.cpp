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
##  @file Terminal.cpp

File Description:
##  Color depth of a terminal from its environment
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/ITerminal.hpp"
#include <string_view>

xnote::tty::Depth xnote::tty::detect_depth(const std::function<const char*(const char*)>& env, const bool windows)
{
    const char* noColor = env("NO_COLOR");

    if (noColor != nullptr && noColor[0] != '\0') return xnote::tty::Depth::None;
    if (windows) return xnote::tty::Depth::TrueColor;
    const char* colorTerm = env("COLORTERM");

    if (colorTerm != nullptr && (std::string_view(colorTerm) == "truecolor" || std::string_view(colorTerm) == "24bit")) return xnote::tty::Depth::TrueColor;
    const char* term = env("TERM");

    if (term == nullptr || term[0] == '\0' || std::string_view(term) == "dumb") return xnote::tty::Depth::None;
    if (std::string_view(term).find("256color") != std::string_view::npos) return xnote::tty::Depth::Ansi256;
    return xnote::tty::Depth::Ansi16;
}
