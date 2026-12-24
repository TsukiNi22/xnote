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
##  @file Filter.cpp

File Description:
##  Tracker and ad rules
\**************************************************************/

#include "xnote/links/Filter.hpp"
#include "xnote/net/Url.hpp"       // xnote::net::parseUrl, textOf
#include <algorithm>               // std::any_of
#include <cctype>                  // std::tolower, std::isalnum
#include <array>                   // std::array

namespace {
constexpr std::array<std::string_view, 20> HOSTS = {
    "doubleclick.net", "googlesyndication.com", "google-analytics.com", "googletagmanager.com", "googleadservices.com",
    "adnxs.com", "criteo.com", "taboola.com", "outbrain.com", "scorecardresearch.com", "quantserve.com", "hotjar.com",
    "facebook.net", "amazon-adsystem.com", "adsrvr.org", "rubiconproject.com", "pubmatic.com", "chartbeat.com",
    "matomo.cloud", "segment.io"
};
// Whole words of a class or an id
constexpr std::array<std::string_view, 16> NAMES = {
    "ad", "ads", "advert", "advertisement", "adsbygoogle", "banner", "promo", "sponsored", "sponsor", "cookie",
    "consent", "popup", "newsletter", "subscribe", "paywall", "tracking"
};
constexpr std::array<std::string_view, 12> PARAMETERS = {
    "fbclid", "gclid", "dclid", "msclkid", "yclid", "igshid", "mc_cid", "mc_eid", "_hsenc", "_hsmi", "mkt_tok", "ref_src"
};
} // namespace

bool xnote::links::isTracker(const std::string_view host)
{
    return std::any_of(HOSTS.begin(), HOSTS.end(), [host](const std::string_view known) -> bool {
        return host == known || (host.size() > known.size() && host.ends_with(known) && host[host.size() - known.size() - 1] == '.');
    });
}

bool xnote::links::isAdName(const std::string_view classes)
{
    std::string word;

    for (std::size_t i = 0; i <= classes.size(); ++i) {
        const unsigned char c = i < classes.size() ? static_cast<unsigned char>(classes[i]) : ' ';

        if (std::isalnum(c) != 0) {
            word.push_back(static_cast<char>(std::tolower(c)));
            continue;
        }
        if (std::find(NAMES.begin(), NAMES.end(), word) != NAMES.end()) return true;
        word.clear();
    }
    return false;
}

std::string xnote::links::cleanUrl(const std::string_view url)
{
    std::optional<xnote::net::Url> parsed = xnote::net::parseUrl(url);

    if (!parsed) return "";
    std::string kept;
    std::size_t start = 0;

    while (start < parsed->query.size()) {
        std::size_t end = parsed->query.find('&', start);

        if (end == std::string::npos) end = parsed->query.size();
        const std::string_view pair = std::string_view(parsed->query).substr(start, end - start);
        const std::string_view name = pair.substr(0, pair.find('='));

        start = end + 1;
        if (name.starts_with("utm_") || std::find(PARAMETERS.begin(), PARAMETERS.end(), name) != PARAMETERS.end() || pair.empty()) continue;
        kept += (kept.empty() ? "" : "&") + std::string(pair);
    }
    parsed->query = std::move(kept);
    return xnote::net::textOf(*parsed);
}
