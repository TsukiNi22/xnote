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
##  @file FakeClient.hpp

File Description:
##  FakeClient
\**************************************************************/

#ifndef FAKECLIENT_H
    #define FAKECLIENT_H
    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>            // ErrorException, ExternalCode
    #include "xnote/net/http/IClient.hpp" // xnote::net::http::IClient, Call, Reply
    #include <string>                     // std::string
    #include <vector>                     // std::vector

namespace tests::net { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// No network: the replies given in advance, one per request; no reply left is a request that failed
class FakeClient final: public xnote::net::http::IClient {
    public:
        mutable std::vector<xnote::net::http::Call> calls;
        mutable std::vector<std::string> proxies;
        mutable std::vector<xnote::net::http::Reply> replies;

        // ------------ Function ---------- //
        xnote::net::http::Reply send(const xnote::net::http::Call& call, const std::string& proxy) const override
        {
            this->calls.push_back(call);
            this->proxies.push_back(proxy);
            if (this->replies.empty()) throw utils::exception::ErrorException(utils::exception::ExternalCode::NetRequestFailed, "no answer");
            xnote::net::http::Reply reply = this->replies.front();
            this->replies.erase(this->replies.begin());
            if (reply.url.empty()) reply.url = call.url;
            return reply;
        }

        void answer(const std::string& body, const long status = 200, const std::string& type = "application/json") const {this->replies.push_back({status, "", type, body});};
};

} // namespace end
#endif /* FAKECLIENT_H */
