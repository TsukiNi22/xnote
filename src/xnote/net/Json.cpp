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
##  @file Json.cpp

File Description:
##  Reading the JSON answers of the services
\**************************************************************/

#include "xnote/net/Json.hpp"

xnote::net::Json::Json(const std::string_view text): _doc(yyjson_read(text.data(), text.size(), 0))
{}

xnote::net::Json::~Json() noexcept
{
    yyjson_doc_free(this->_doc);
}

std::string xnote::net::Json::text(yyjson_val* object, const char* key)
{
    yyjson_val* value = yyjson_obj_get(object, key);

    if (yyjson_is_str(value)) return std::string(yyjson_get_str(value), yyjson_get_len(value));
    if (yyjson_is_int(value)) return std::to_string(yyjson_get_sint(value));
    return "";
}

std::vector<yyjson_val*> xnote::net::Json::items(yyjson_val* array)
{
    std::vector<yyjson_val*> found;
    const std::size_t size = yyjson_is_arr(array) ? yyjson_arr_size(array) : 0;
    yyjson_val* value = size > 0 ? yyjson_arr_get_first(array) : nullptr;

    for (std::size_t i = 0; i < size; ++i) {
        found.push_back(value);
        value = unsafe_yyjson_get_next(value);
    }
    return found;
}
