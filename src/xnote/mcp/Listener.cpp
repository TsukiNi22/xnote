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
##  @file Listener.cpp

File Description:
##  POST /mcp: host, origin, token and content type checks, then the protocol
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/server/Access.hpp"
#include "xnote/crypto/Random.hpp"
#include "xnote/mcp/Listener.hpp"
#include <httplib.h>
#include <array>

namespace {

constexpr std::size_t BODY_MAX = 1 << 20; // bytes of one JSON-RPC message
constexpr std::size_t WORKERS = 2;
constexpr std::size_t TOKEN_BYTES = 32;

std::string_view view(const xnote::crypto::SecureBuffer& buffer)
{
    return {reinterpret_cast<const char*>(buffer.data()), buffer.size()};
}

// Loopback name with the port, no Origin, the bearer token: the status to answer, 0 = accepted
int refusal(const httplib::Request& req, const std::string& port, const std::string_view token)
{
    const std::string host = req.get_header_value("Host");
    const std::string authorization = req.get_header_value("Authorization");

    if (req.has_header("Origin") || (host != "127.0.0.1:" + port && host != "localhost:" + port)) return 403;
    if (!authorization.starts_with("Bearer ") || !xnote::server::Access::equals(std::string_view(authorization).substr(7), token)) return 401;
    if (!req.get_header_value("Content-Type").starts_with("application/json")) return 415;
    return 0;
}

}

void xnote::mcp::Listener::start(const std::uint16_t port, xnote::mcp::Handle handle)
{
    constexpr char digits[] = "0123456789abcdef";
    std::array<std::uint8_t, TOKEN_BYTES> random = {};
    int bound = 0;

    this->stop();
    xnote::crypto::random::fill(random);
    this->_token = xnote::crypto::SecureBuffer(TOKEN_BYTES * 2);
    for (std::size_t i = 0; i < TOKEN_BYTES; ++i) {
        this->_token.data()[i * 2] = static_cast<std::uint8_t>(digits[random[i] >> 4]);
        this->_token.data()[i * 2 + 1] = static_cast<std::uint8_t>(digits[random[i] & 15]);
    }
    this->_handle = std::move(handle);
    this->_http = std::make_unique<httplib::Server>();

    httplib::Server& http = *this->_http;

    http.new_task_queue = []() {return new httplib::ThreadPool(WORKERS);};
    http.set_payload_max_length(BODY_MAX);
    http.set_read_timeout(10, 0);
    http.set_write_timeout(10, 0);
    http.set_socket_options([](socket_t sock) {
        // never SO_REUSEPORT (the httplib default), as the app server
        #ifdef _WIN32
            httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
        #else
            httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
        #endif
    });
    http.Post("/mcp", [this](const httplib::Request& req, httplib::Response& res) {
        const int status = refusal(req, std::to_string(this->_port), view(this->_token));

        res.set_header("Cache-Control", "no-store");
        res.set_header("X-Content-Type-Options", "nosniff");
        if (status != 0) {
            res.status = status;
            return;
        }

        const std::optional<std::string> answer = this->_handle(req.body);

        if (answer) res.set_content(*answer, "application/json");
        else res.status = 202;
    });
    bound = port == 0 ? http.bind_to_any_port("127.0.0.1") : (http.bind_to_port("127.0.0.1", port) ? port : -1);
    if (bound <= 0) {
        this->stop();
        throw utils::exception::ErrorException(utils::exception::ExternalCode::ServerBind, "mcp port " + std::to_string(port));
    }
    this->_port = static_cast<std::uint16_t>(bound);
    this->_thread = std::jthread([&http]() {(void)http.listen_after_bind();});
    http.wait_until_ready();
}

void xnote::mcp::Listener::stop(void) noexcept
{
    if (this->_http) this->_http->stop();
    if (this->_thread.joinable()) this->_thread.join();
    this->_http.reset();
    this->_token = xnote::crypto::SecureBuffer();
    this->_port = 0;
}

xnote::mcp::Listener::Listener() = default;

xnote::mcp::Listener::~Listener() noexcept
{
    this->stop();
}
