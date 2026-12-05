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
##  @file SecureBuffer.hpp

File Description:
##  Locked, non-dumpable, zeroed buffer holding every secret of xnote
\**************************************************************/

#ifndef SECUREBUFFER_H
    #define SECUREBUFFER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>  // _hot, _cold, _nodiscard
    #include "SecureMemory.hpp" // xnote::crypto::memory::wipe
    #include <cstdint>          // std::uint8_t
    #include <cstddef>          // std::size_t
    #include <span>             // std::span

namespace xnote::crypto { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// The only home of a secret (key, passphrase, plain text of a sealed base): page aligned memory locked out of the swap
// (best effort, see isLocked), out of the core dumps, zeroed by OPENSSL_cleanse on free and resize; move only
class SecureBuffer {
    private:
        std::uint8_t* _data = nullptr; // pages of _capacity bytes (rounded up to the page size)
        std::size_t _size = 0;
        std::size_t _capacity = 0;
        bool _locked = false;

        // ---------- Pre-Function -------- //
        void allocate_(const std::size_t capacity); // new pages, locked and out of the dumps (CryptoOutOfMemory)
        void release_(void) noexcept; // wipe the whole capacity, unlock, free

    public:
        // ---------- Pre-Function -------- //
        _hot void resize(const std::size_t size); // new bytes zeroed; a move to bigger pages wipes the old ones, a shrink wipes the tail
        _hot void reserve(const std::size_t capacity); // room for appends without a move
        _hot void append(const std::span<const std::uint8_t> bytes); // grows by 1.5x (the old pages wiped)
        _hot _nodiscard bool equals(const xnote::crypto::SecureBuffer& other) const noexcept; // constant time on the bytes (sizes compared first)
        _cold _nodiscard static xnote::crypto::SecureBuffer from(const std::span<const std::uint8_t> bytes); // copy of bytes held elsewhere (the caller wipes the source)

        // ------------ Function ---------- //
        _hot inline void wipe(void) noexcept                                  {xnote::crypto::memory::wipe(this->_data, this->_size);}; // zero every byte, the size stays
        _hot inline void clear(void) noexcept                                 {this->release_();}; // wipe and free, size 0
        _cold _nodiscard inline xnote::crypto::SecureBuffer clone(void) const {return xnote::crypto::SecureBuffer::from(this->span());}; // explicit copy (no copy constructor)

        /* getter */
        _hot _nodiscard inline std::uint8_t* data(void)                       {return this->_data;};
        _hot _nodiscard inline const std::uint8_t* data(void) const           {return this->_data;};
        _hot _nodiscard inline std::size_t size(void) const                   {return this->_size;};
        _hot _nodiscard inline std::size_t capacity(void) const               {return this->_capacity;};
        _hot _nodiscard inline bool empty(void) const                         {return this->_size == 0;};
        _cold _nodiscard inline bool isLocked(void) const                     {return this->_locked;}; // false: the pages may reach the swap (lock limit)
        _hot _nodiscard inline std::span<std::uint8_t> span(void)             {return {this->_data, this->_size};};
        _hot _nodiscard inline std::span<const std::uint8_t> span(void) const {return {this->_data, this->_size};};
        _hot _nodiscard inline std::uint8_t* begin(void)                      {return this->_data;};
        _hot _nodiscard inline std::uint8_t* end(void)                        {return this->_data + this->_size;};
        _hot _nodiscard inline const std::uint8_t* begin(void) const          {return this->_data;};
        _hot _nodiscard inline const std::uint8_t* end(void) const            {return this->_data + this->_size;};

        // ------------ Operator ---------- //
        _hot _nodiscard inline std::uint8_t& operator[](const std::size_t index)             {return this->_data[index];};
        _hot _nodiscard inline const std::uint8_t& operator[](const std::size_t index) const {return this->_data[index];};

        SecureBuffer& operator=(const SecureBuffer& other) = delete;
        SecureBuffer& operator=(SecureBuffer&& other) noexcept; // the old content wiped first

        // ---------- Constructor --------- //
        SecureBuffer(void) = default; // empty, nothing allocated
        explicit SecureBuffer(const std::size_t size); // size zeroed bytes (CryptoOutOfMemory)

        SecureBuffer(const SecureBuffer& other) = delete;
        SecureBuffer(SecureBuffer&& other) noexcept; // other left empty

        // ----------- Destructor --------- //
        ~SecureBuffer() noexcept; // wipe and free
};

} // namespace end
#endif /* SECUREBUFFER_H */
