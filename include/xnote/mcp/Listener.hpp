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
##  @file Listener.hpp

File Description:
##  Second HTTP listener of the MCP server: loopback, bearer token, off until started
\**************************************************************/

#ifndef LISTENER_H
    #define LISTENER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>             // _cold, _nodiscard
    #include "../crypto/SecureBuffer.hpp"  // xnote::crypto::SecureBuffer
    #include <functional>                  // std::function
    #include <optional>                    // std::optional
    #include <cstdint>                     // std::uint16_t
    #include <memory>                      // std::unique_ptr
    #include <string>                      // std::string
    #include <thread>                      // std::jthread
    #include <mutex>                       // std::mutex

//----------------------------------------------------------------//
/* PROTOTYPE */

namespace httplib { // namespace start
class Server;
} // namespace end

namespace xnote::mcp { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

// One JSON-RPC message in, the answer out (empty: a notification)
using Handle = std::function<std::optional<std::string>(const std::string_view message)>;

//----------------------------------------------------------------//
/* CLASS */

// The second listener: loopback only, off until start(), a new bearer token at each start. A request with an Origin header
// (a web page) is refused, as is another Host. start() and stop() are not called concurrently by the owner
class Listener {
    private:
        std::unique_ptr<httplib::Server> _http; // cpp-httplib stays out of the headers
        xnote::crypto::SecureBuffer _token; // hex text of 32 random bytes
        xnote::mcp::Handle _handle;
        std::uint16_t _port = 0; // 0 = off
        std::jthread _thread;

    public:
        // ---------- Pre-Function -------- //
        _cold void start(const std::uint16_t port, xnote::mcp::Handle handle); // 0 = any free port; ServerBind
        _cold void stop(void) noexcept; // the token is wiped

        // ------------ Function ---------- //
        /* getter */
        _cold _nodiscard inline std::uint16_t getPort(void) const {return this->_port;};
        _cold _nodiscard inline std::string getUrl(void) const    {return this->_port == 0 ? std::string() : "http://127.0.0.1:" + std::to_string(this->_port) + "/mcp";}; // empty when off
        _cold _nodiscard inline std::string getToken(void) const  {return std::string(reinterpret_cast<const char*>(this->_token.data()), this->_token.size());}; // to show to the user; empty when off

        // ------------ Operator ---------- //
        Listener& operator=(const Listener& other) = delete;
        Listener& operator=(Listener&& other) = delete;

        // ---------- Constructor --------- //
        Listener();

        Listener(const Listener& other) = delete;
        Listener(Listener&& other) = delete;

        // ----------- Destructor --------- //
        ~Listener() noexcept; // stop
};

} // namespace end
#endif /* LISTENER_H */
