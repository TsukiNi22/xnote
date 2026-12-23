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
##  @file Editor.cpp

File Description:
##  Edit a text in the external editor of the user ($VISUAL, $EDITOR): the command of the user
\**************************************************************/

#define _Attribute
#include <utils/utils.hpp>
#include "xnote/tty/editor/Editor.hpp"
#include <cstdlib>

std::vector<std::string> xnote::tty::split_command(const std::string_view command)
{
    std::vector<std::string> words;
    std::string word;
    char quote = '\0';
    bool open = false;

    for (const char c: command) {
        if (quote != '\0') {
            if (c == quote) quote = '\0';
            else word += c;
        } else if (c == '"' || c == '\'') {quote = c; open = true;}
        else if (c == ' ' || c == '\t') {
            if (!word.empty() || open) {words.push_back(word); word.clear(); open = false;}
        } else word += c;
    }
    if (!word.empty() || open) words.push_back(word);
    return words;
}

std::string xnote::tty::editor_command(void)
{
    for (const char* name: {"VISUAL", "EDITOR"}) {
        const char* value = std::getenv(name);

        if (value != nullptr && value[0] != '\0') return value;
    }
    #ifdef _WIN32
        return "notepad";
    #else
        return "vi";
    #endif
}
