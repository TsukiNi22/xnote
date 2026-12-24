/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Doc.cpp

File Description:
##  JSON document whose memory is wiped
\**************************************************************/

#include "xnote/crypto/SecureMemory.hpp"
#include "xnote/vault/entry/Doc.hpp"
#include <yyjson.h>
#include <cstdlib>
#include <utility>

namespace {

void* wiped_malloc(void*, std::size_t size)
{
    return xnote::crypto::memory::allocate(size);
}

void* wiped_realloc(void*, void* block, std::size_t, std::size_t size)
{
    return xnote::crypto::memory::reallocate(block, size);
}

void wiped_free(void*, void* block)
{
    xnote::crypto::memory::release(block);
}

const yyjson_alc WIPED = {wiped_malloc, wiped_realloc, wiped_free, nullptr};

// Text of a yyjson_*_write call, its buffer wiped
std::string take(char* text, const std::size_t size)
{
    const std::string out = text == nullptr ? std::string() : std::string(text, size);

    if (text != nullptr) wiped_free(nullptr, text);
    return out;
}

} // namespace

xnote::vault::Doc::Doc(xnote::vault::Doc&& other) noexcept
: _doc{std::exchange(other._doc, nullptr)}
{}

xnote::vault::Doc& xnote::vault::Doc::operator=(xnote::vault::Doc&& other) noexcept
{
    if (this == &other) return *this;
    yyjson_mut_doc_free(this->_doc);
    this->_doc = std::exchange(other._doc, nullptr);
    return *this;
}

xnote::vault::Doc::~Doc() noexcept
{
    yyjson_mut_doc_free(this->_doc);
}

std::optional<xnote::vault::Doc> xnote::vault::Doc::parse(const std::string_view text)
{
    yyjson_doc* read = yyjson_read_opts(const_cast<char*>(text.data()), text.size(), YYJSON_READ_NOFLAG, &WIPED, nullptr);
    xnote::vault::Doc doc;

    if (read == nullptr) return std::nullopt;
    if (yyjson_is_obj(yyjson_doc_get_root(read))) doc._doc = yyjson_doc_mut_copy(read, &WIPED);
    yyjson_doc_free(read);
    if (doc._doc == nullptr) return std::nullopt;
    return doc;
}

yyjson_mut_val* xnote::vault::Doc::root(void) const // xstyle: ignore CPP-SINGLE-STATEMENT (keeps the library include out of the header)
{
    return yyjson_mut_doc_get_root(this->_doc);
}

std::string xnote::vault::Doc::write(void) const
{
    std::size_t size = 0;
    char* text = yyjson_mut_write_opts(this->_doc, YYJSON_WRITE_NOFLAG, &WIPED, &size, nullptr);

    return take(text, size);
}

std::string xnote::vault::Doc::write(const yyjson_mut_val* value)
{
    std::size_t size = 0;
    char* text = yyjson_mut_val_write_opts(value, YYJSON_WRITE_NOFLAG, &WIPED, &size, nullptr);

    return take(text, size);
}

std::optional<std::string_view> xnote::vault::Doc::text(yyjson_mut_val* object, const std::string_view key)
{
    yyjson_mut_val* value = xnote::vault::Doc::member(object, key);

    if (!yyjson_mut_is_str(value)) return std::nullopt;
    return std::string_view(yyjson_mut_get_str(value), yyjson_mut_get_len(value));
}

void xnote::vault::Doc::set(yyjson_mut_doc* doc, yyjson_mut_val* object, const std::string_view key, yyjson_mut_val* value)
{
    (void)yyjson_mut_obj_remove_keyn(object, key.data(), key.size());
    (void)yyjson_mut_obj_add(object, yyjson_mut_strncpy(doc, key.data(), key.size()), value);
}
