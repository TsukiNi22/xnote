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
##  @file Reader.cpp

File Description:
##  The cleaned reader, on lexbor
\**************************************************************/

#include "xnote/links/Reader.hpp"
#include "xnote/links/Filter.hpp"  // xnote::links::isTracker, isAdName, cleanUrl
#include "xnote/net/Url.hpp"       // xnote::net::parseUrl
#include <lexbor/dom/interfaces/character_data.h> // lxb_dom_character_data_t
#include <lexbor/html/html.h>      // lxb_html_*, lxb_dom_*
#include <algorithm>               // std::find
#include <memory>                  // std::unique_ptr
#include <array>                   // std::array

namespace {
constexpr std::size_t DEPTH_MAX = 64;
constexpr std::size_t OUTPUT_MAX = 1 << 20;
constexpr std::array<std::string_view, 25> KEPT = {
    "p", "h1", "h2", "h3", "h4", "h5", "h6", "ul", "ol", "li", "blockquote", "pre", "code", "em", "strong", "b", "i",
    "a", "table", "tr", "td", "th", "br", "hr", "figcaption"
};
// Left out with all they hold
constexpr std::array<std::string_view, 17> DROPPED = {
    "script", "style", "iframe", "frame", "object", "embed", "form", "nav", "aside", "footer", "noscript", "template",
    "svg", "canvas", "video", "audio", "button"
};

std::string escaped(const std::string_view text)
{
    std::string out;

    for (const char c: text) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else if (c == '\'') out += "&#39;";
        else out.push_back(c);
    }
    return out;
}

std::string_view name_of(lxb_dom_element_t* element)
{
    std::size_t length = 0;
    const lxb_char_t* name = lxb_dom_element_local_name(element, &length);

    return name == nullptr ? std::string_view{} : std::string_view(reinterpret_cast<const char*>(name), length);
}

std::string_view attribute(lxb_dom_element_t* element, const std::string_view name)
{
    std::size_t length = 0;
    const lxb_char_t* value = lxb_dom_element_get_attribute(element, reinterpret_cast<const lxb_char_t*>(name.data()), name.size(), &length);

    return value == nullptr ? std::string_view{} : std::string_view(reinterpret_cast<const char*>(value), length);
}

// An http(s) address from the href of a page, empty for anything else (javascript:, data:, a tracker)
std::string target_of(const std::string_view href, const xnote::net::Url& base)
{
    std::string full(href);

    if (href.starts_with("//")) full = base.scheme + ":" + full;
    else if (href.starts_with("/")) full = base.scheme + "://" + base.host + (base.port != 0 ? ":" + std::to_string(base.port) : "") + full;
    const std::optional<xnote::net::Url> url = xnote::net::parseUrl(full);

    return !url || xnote::links::isTracker(url->host) ? "" : xnote::links::cleanUrl(full);
}

struct Walk {
    xnote::links::Page& page;
    xnote::net::Url base;

    void node(lxb_dom_node_t* current, const std::size_t depth) // NOLINT(misc-no-recursion): bounded by DEPTH_MAX
    {
        if (depth > DEPTH_MAX || this->page.html.size() > OUTPUT_MAX) return;
        if (current->type == LXB_DOM_NODE_TYPE_TEXT) {
            const lexbor_str_t& text = lxb_dom_interface_character_data(current)->data;

            this->page.html += escaped({reinterpret_cast<const char*>(text.data), text.length});
            return;
        }
        if (current->type != LXB_DOM_NODE_TYPE_ELEMENT) return;
        lxb_dom_element_t* element = lxb_dom_interface_element(current);
        const std::string_view name = name_of(element);

        if (name == "img" || std::find(DROPPED.begin(), DROPPED.end(), name) != DROPPED.end()
            || xnote::links::isAdName(attribute(element, "class")) || xnote::links::isAdName(attribute(element, "id"))) {
            ++this->page.removed;
            return;
        }
        const bool kept = std::find(KEPT.begin(), KEPT.end(), name) != KEPT.end();
        const std::string href = name == "a" ? target_of(attribute(element, "href"), this->base) : "";

        if (kept && name == "a") this->page.html += href.empty() ? "<a>" : "<a href=\"" + escaped(href) + "\" rel=\"noreferrer noopener\">";
        else if (kept) this->page.html += "<" + std::string(name) + ">";
        this->children(current, depth);
        if (kept && name != "br" && name != "hr") this->page.html += "</" + std::string(name) + ">";
    }

    void children(lxb_dom_node_t* parent, const std::size_t depth) // NOLINT(misc-no-recursion)
    {
        for (lxb_dom_node_t* child = parent->first_child; child != nullptr; child = child->next)
            this->node(child, depth + 1);
    }

    // Title, description and site of the head, the first article or main of the body
    lxb_dom_node_t* survey(lxb_dom_node_t* current, const std::size_t depth) // NOLINT(misc-no-recursion)
    {
        lxb_dom_node_t* found = nullptr;

        if (depth > DEPTH_MAX) return nullptr;
        if (current->type == LXB_DOM_NODE_TYPE_ELEMENT) {
            lxb_dom_element_t* element = lxb_dom_interface_element(current);
            const std::string_view name = name_of(element);

            if (name == "meta") {
                const std::string_view key = attribute(element, "property").empty() ? attribute(element, "name") : attribute(element, "property");
                const std::string value(attribute(element, "content").substr(0, 1024));

                if (key == "og:title") this->page.title = value;
                else if (key == "og:site_name") this->page.site = value;
                else if (key == "og:description" || (key == "description" && this->page.description.empty())) this->page.description = value;
            } else if (name == "article" || name == "main") return current;
        }
        for (lxb_dom_node_t* child = current->first_child; child != nullptr && found == nullptr; child = child->next)
            found = this->survey(child, depth + 1);
        return found;
    }
};
} // namespace

xnote::links::Page xnote::links::readPage(const std::string_view html, const std::string_view address)
{
    xnote::links::Page page;
    const std::unique_ptr<lxb_html_document_t, void (*)(lxb_html_document_t*)> document(lxb_html_document_create(),
        [](lxb_html_document_t* owned) -> void { (void)lxb_html_document_destroy(owned); });

    if (!document || lxb_html_document_parse(document.get(), reinterpret_cast<const lxb_char_t*>(html.data()), html.size()) != LXB_STATUS_OK) return page;
    Walk walk{page, xnote::net::parseUrl(address).value_or(xnote::net::Url{})};
    lxb_dom_node_t* main = walk.survey(lxb_dom_interface_node(document.get()), 0);
    std::size_t length = 0;
    const lxb_char_t* title = lxb_html_document_title(document.get(), &length);

    if (page.title.empty() && title != nullptr) page.title = std::string(reinterpret_cast<const char*>(title), std::min<std::size_t>(length, 1024));
    if (page.site.empty()) page.site = walk.base.host;
    if (main == nullptr && document->body != nullptr) main = lxb_dom_interface_node(document->body);
    if (main != nullptr) walk.children(main, 0);
    return page;
}
