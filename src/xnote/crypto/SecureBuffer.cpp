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
##  @file SecureBuffer.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/crypto/SecureBuffer.hpp"
#include "xnote/crypto/SecureMemory.hpp"
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <limits>
#include <string>
#include <span>
#include <new>

/* ----------------------------- constructors ---------------------------- */

xnote::crypto::SecureBuffer::SecureBuffer(const std::size_t size)
{
    if (size == 0)
        return;
    this->allocate_(size);
    this->_size = size;
}

xnote::crypto::SecureBuffer::SecureBuffer(SecureBuffer&& other) noexcept
    : _data{std::exchange(other._data, nullptr)}, _size{std::exchange(other._size, 0)},
      _capacity{std::exchange(other._capacity, 0)}, _locked{std::exchange(other._locked, false)}
{
    /* Nothing */
}

xnote::crypto::SecureBuffer::~SecureBuffer() noexcept
{
    this->release_();
}

xnote::crypto::SecureBuffer& xnote::crypto::SecureBuffer::operator=(SecureBuffer&& other) noexcept
{
    if (this == &other)
        return *this;
    this->release_();
    this->_data = std::exchange(other._data, nullptr);
    this->_size = std::exchange(other._size, 0);
    this->_capacity = std::exchange(other._capacity, 0);
    this->_locked = std::exchange(other._locked, false);
    return *this;
}

/* ------------------------------- memory -------------------------------- */

void xnote::crypto::SecureBuffer::allocate_(const std::size_t capacity)
{
    const std::size_t page = xnote::crypto::memory::pageSize();

    // Whole pages: the lock and the dump flag never touch the memory of another object
    if (capacity > std::numeric_limits<std::size_t>::max() - page) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoOutOfMemory, "size " + std::to_string(capacity));
    this->_capacity = (capacity + page - 1) / page * page;
    this->_data = static_cast<std::uint8_t*>(::operator new(this->_capacity, std::align_val_t{page}, std::nothrow));
    if (!this->_data) _unlikely {
        this->_capacity = 0;
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoOutOfMemory, "size " + std::to_string(capacity));
    }
    std::memset(this->_data, 0, this->_capacity);
    this->_locked = xnote::crypto::memory::lock(this->_data, this->_capacity);
}

void xnote::crypto::SecureBuffer::release_(void) noexcept
{
    if (!this->_data)
        return;
    xnote::crypto::memory::wipe(this->_data, this->_capacity);
    if (this->_locked)
        xnote::crypto::memory::unlock(this->_data, this->_capacity);
    ::operator delete(this->_data, std::align_val_t{xnote::crypto::memory::pageSize()});
    this->_data = nullptr;
    this->_size = 0;
    this->_capacity = 0;
    this->_locked = false;
}

void xnote::crypto::SecureBuffer::resize(const std::size_t size)
{
    // The bytes after _size are always zero: a grow inside the capacity has nothing to clear
    if (size > this->_capacity)
        this->reserve(size);
    else if (size < this->_size)
        xnote::crypto::memory::wipe(this->_data + size, this->_size - size);
    this->_size = size;
}

void xnote::crypto::SecureBuffer::reserve(const std::size_t capacity)
{
    xnote::crypto::SecureBuffer bigger;

    if (capacity <= this->_capacity)
        return;
    bigger.allocate_(capacity);
    if (this->_size > 0)
        std::memcpy(bigger._data, this->_data, this->_size);
    bigger._size = this->_size;
    std::swap(this->_data, bigger._data);
    std::swap(this->_size, bigger._size);
    std::swap(this->_capacity, bigger._capacity);
    std::swap(this->_locked, bigger._locked);
}

void xnote::crypto::SecureBuffer::append(const std::span<const std::uint8_t> bytes)
{
    const std::size_t size = this->_size + bytes.size();
    xnote::crypto::SecureBuffer bigger;

    if (bytes.empty())
        return;
    if (bytes.size() > std::numeric_limits<std::size_t>::max() - this->_size) _unlikely
        throw utils::exception::ErrorException(utils::exception::ExternalCode::CryptoInvalidSize, "append over the address space");
    if (size <= this->_capacity) {
        std::memmove(this->_data + this->_size, bytes.data(), bytes.size());
        this->_size = size;
        return;
    }
    // New pages first, then the copies: bytes may point inside this buffer
    bigger.allocate_(std::max(size, this->_capacity + this->_capacity / 2));
    if (this->_size > 0)
        std::memcpy(bigger._data, this->_data, this->_size);
    std::memcpy(bigger._data + this->_size, bytes.data(), bytes.size());
    bigger._size = size;
    *this = std::move(bigger);
}

/* -------------------------------- copy --------------------------------- */

bool xnote::crypto::SecureBuffer::equals(const xnote::crypto::SecureBuffer& other) const noexcept
{
    if (this->_size != other._size)
        return false;
    return xnote::crypto::memory::equal(this->_data, other._data, this->_size);
}

xnote::crypto::SecureBuffer xnote::crypto::SecureBuffer::from(const std::span<const std::uint8_t> bytes)
{
    xnote::crypto::SecureBuffer copy(bytes.size());

    if (!bytes.empty())
        std::memcpy(copy._data, bytes.data(), bytes.size());
    return copy;
}
