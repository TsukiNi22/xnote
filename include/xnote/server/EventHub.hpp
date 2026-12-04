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
##  @file EventHub.hpp

File Description:
##  Server-sent events: the subscribers of /events and the broadcast of the frames
\**************************************************************/

#ifndef EVENTHUB_H
    #define EVENTHUB_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _cold, _hot, _nodiscard
    #include "EventStream.hpp"  // xnote::server::EventStream
    #include <string_view>      // std::string_view
    #include <cstddef>          // std::size_t
    #include <memory>           // std::shared_ptr
    #include <vector>           // std::vector
    #include <mutex>            // std::mutex

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class EventHub {
    private:
        std::vector<std::shared_ptr<xnote::server::EventStream>> _streams;
        std::size_t _max;
        bool _closed = false;
        mutable std::mutex _lock;

    public:
        // ---------- Pre-Function -------- //
        _cold _nodiscard std::shared_ptr<xnote::server::EventStream> subscribe(void); // nullptr beyond the limit or once closed
        _cold void unsubscribe(const std::shared_ptr<xnote::server::EventStream>& stream);
        _hot void publish(const std::string_view type, const std::string_view json); // "event: <type>\ndata: <json>\n\n" to every subscriber, from any thread
        _cold void close(void) noexcept; // closes every stream: the HTTP threads end
        _cold void open(void); // accept subscribers again (a restarted server)
        _cold _nodiscard std::size_t count(void) const;

        // ------------ Operator ---------- //
        EventHub& operator=(const EventHub& other) = delete;
        EventHub& operator=(EventHub&& other) = delete;

        // ---------- Constructor --------- //
        EventHub(const std::size_t max = 3): _max{max} { /* Nothing */ };

        EventHub(const EventHub& other) = delete;
        EventHub(EventHub&& other) = delete;

        // ----------- Destructor --------- //
        ~EventHub() noexcept {this->close();};
};

} // namespace end
#endif /* EVENTHUB_H */
