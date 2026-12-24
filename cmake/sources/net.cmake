# Module net (xnote::net): route (Tor / direct), embedded Tor, HTTP client, proxy rules
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_NET
    src/xnote/net/Fingerprint.cpp
    src/xnote/net/Json.cpp
    src/xnote/net/Route.cpp
    src/xnote/net/Url.cpp
    src/xnote/net/http/CurlClient.cpp
    src/xnote/net/search/Parsers.cpp
    src/xnote/net/search/Search.cpp
    src/xnote/net/tor/Control.cpp
    src/xnote/net/tor/Embedded.cpp
    src/xnote/net/tor/TorService.cpp
)
