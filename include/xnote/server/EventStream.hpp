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
##  @file EventStream.hpp

File Description:
##  One SSE subscriber: a bounded queue of frames the HTTP thread waits on
\**************************************************************/

#ifndef EVENTSTREAM_H
    #define EVENTSTREAM_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>    // _cold, _hot, _nodiscard
    #include <condition_variable> // std::condition_variable
    #include <cstddef>            // std::size_t
    #include <chrono>             // std::chrono::milliseconds
    #include <string>             // std::string
    #include <deque>              // std::deque
    #include <mutex>              // std::mutex

namespace xnote::server { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class EventStream {
    private:
        std::deque<std::string> _frames;
        std::size_t _capacity; // the oldest frames go when a slow client lets the queue grow
        bool _closed = false;
        std::condition_variable _wake;
        mutable std::mutex _lock;

    public:
        // ---------- Pre-Function -------- //
        _hot void push(std::string frame); // never blocks (called by the base workers)
        _hot _nodiscard bool wait(const std::chrono::milliseconds timeout, std::string& out); // the queued frames joined, or "" after the timeout; false once closed and drained
        _cold void close(void) noexcept; // wakes the waiting thread

        // ------------ Operator ---------- //
        EventStream& operator=(const EventStream& other) = delete;
        EventStream& operator=(EventStream&& other) = delete;

        // ---------- Constructor --------- //
        EventStream(const std::size_t capacity = 1000): _capacity{capacity} { /* Nothing */ };

        EventStream(const EventStream& other) = delete;
        EventStream(EventStream&& other) = delete;

        // ----------- Destructor --------- //
        ~EventStream() = default;
};

} // namespace end
#endif /* EVENTSTREAM_H */
