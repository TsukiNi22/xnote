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
##  @file Links.cpp

File Description:
##  [[links]] of a Markdown body and the folding of titles
\**************************************************************/

#include "xnote/notebook/Links.hpp"
#include <string_view>
#include <cstddef>
#include <utility>
#include <string>
#include <vector>

namespace {

bool isSpace(const char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

std::string_view trim(const std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();

    while (begin < end && isSpace(text[begin])) begin++;
    while (end > begin && isSpace(text[end - 1])) end--;
    return text.substr(begin, end - begin);
}

// The content between [[ and ]]: target, then #heading, then |alias
bool readLink(const std::string_view content, xnote::notebook::Link& link)
{
    std::string_view target = content;
    std::string_view alias;
    std::string_view heading;
    std::size_t at = target.find('|');

    if (at != std::string_view::npos) {
        alias = target.substr(at + 1);
        target = target.substr(0, at);
    }
    at = target.find('#');
    if (at != std::string_view::npos) {
        heading = target.substr(at + 1);
        target = target.substr(0, at);
    }
    target = trim(target);
    if (target.empty()) return false;
    link.target = std::string(target);
    link.heading = std::string(trim(heading));
    link.alias = std::string(trim(alias));
    return true;
}

// One line outside a fence: inline code is skipped, then every [[...]] is read
void readLine(const std::string_view line, const std::size_t max, std::vector<xnote::notebook::Link>& out)
{
    std::size_t i = 0;

    while (i < line.size() && out.size() < max) {
        if (line[i] == '`') {
            const std::size_t close = line.find('`', i + 1);
            i = (close == std::string_view::npos) ? i + 1 : close + 1;
        } else if (line[i] == '[' && i + 1 < line.size() && line[i + 1] == '[') {
            const std::size_t close = line.find("]]", i + 2);
            xnote::notebook::Link link;

            if (close == std::string_view::npos) break;
            const std::string_view content = line.substr(i + 2, close - i - 2);
            if (content.find('[') == std::string_view::npos && readLink(content, link)) {
                out.push_back(std::move(link));
                i = close + 2;
            } else {
                i += 2;
            }
        } else {
            i++;
        }
    }
}

} // namespace

std::vector<xnote::notebook::Link> xnote::notebook::Links::parse(const std::string_view body, const std::size_t max)
{
    std::vector<xnote::notebook::Link> out;
    std::string_view fence; // the marker that opened the current fenced block
    std::size_t begin = 0;

    while (begin <= body.size() && out.size() < max) {
        std::size_t end = body.find('\n', begin);
        if (end == std::string_view::npos) end = body.size();
        const std::string_view line = body.substr(begin, end - begin);
        const std::string_view head = trim(line);

        if (head.starts_with("```") || head.starts_with("~~~")) {
            if (fence.empty()) fence = head.substr(0, 3);
            else if (head.starts_with(fence)) fence = {};
        } else if (fence.empty()) {
            readLine(line, max, out);
        }
        begin = end + 1;
    }
    return out;
}

std::string xnote::notebook::Links::fold(const std::string_view text)
{
    const std::string_view clean = trim(text);
    std::string out;
    bool space = false;

    out.reserve(clean.size());
    for (const char c: clean) {
        if (isSpace(c)) {
            space = true;
            continue;
        }
        if (space) out.push_back(' ');
        space = false;
        out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c);
    }
    return out;
}

std::string xnote::notebook::Links::slug(const std::string_view text)
{
    const std::string folded = Links::fold(text);
    std::string out;
    bool dash = false;

    for (const char c: folded) {
        const bool keep = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
        if (keep) {
            if (dash && !out.empty()) out.push_back('-');
            dash = false;
            out.push_back(c);
        } else {
            dash = true;
        }
    }
    if (out.empty()) { // no ASCII letter left (ex: a title in another script): the bytes in hexadecimal
        static const char digits[] = "0123456789abcdef";
        for (const char c: folded) {
            out.push_back(digits[(static_cast<unsigned char>(c) >> 4) & 0xF]);
            out.push_back(digits[static_cast<unsigned char>(c) & 0xF]);
        }
        out.insert(0, "x-");
    }
    if (out.size() > 128) out.resize(128);
    return out;
}
