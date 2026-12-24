/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file TransferType.cpp

File Description:
##  Record kinds of each mode
\**************************************************************/

#include "xnote/transfer/TransferType.hpp"

xnote::transfer::File xnote::transfer::makeFile(const std::string_view name, const std::string_view text)
{
    return {std::string(name), xnote::crypto::SecureBuffer::from(xnote::transfer::bytesOf(text))};
}

const std::vector<std::string>& xnote::transfer::kindsOf(const std::string_view mode)
{
    static const std::vector<std::string> notebook = {"pages", "journal", "tasks", "media", "bookmarks", "snippets", "tables", "rows", "templates", "calendar"};
    static const std::vector<std::string> vault = {"entries"};
    static const std::vector<std::string> profiler = {"entities", "relations", "events", "sources", "findings"};
    static const std::vector<std::string> none = {};

    if (mode == "notebook") return notebook;
    if (mode == "vault") return vault;
    if (mode == "profiler") return profiler;
    return none;
}
