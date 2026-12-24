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
##  @file Csv.cpp

File Description:
##  CSV of the vault
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/vault/Formats.hpp"
#include <algorithm>       // std::find
#include <array>           // std::array

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::vault::Item;

namespace {
constexpr std::size_t ROWS_MAX = 100000;

struct Column {
    std::string_view target;
    std::array<std::string_view, 6> names;
};

constexpr std::array<Column, 8> COLUMNS = {{
    {"title", {"title", "name", "account", "item", "", ""}},
    {"url", {"url", "uri", "website", "login_uri", "site", "web site"}},
    {"user", {"username", "user", "login", "login_username", "email", "user name"}},
    {"password", {"password", "login_password", "pass", "", "", ""}},
    {"notes", {"notes", "note", "comment", "comments", "extra", ""}},
    {"folder", {"folder", "group", "grouping", "vault", "", ""}},
    {"totp", {"totp", "login_totp", "otp", "otpauth", "2fa", ""}},
    {"type", {"type", "", "", "", "", ""}},
}};

std::string lower(std::string text)
{
    for (char& c: text)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return text;
}
} // namespace

std::vector<std::vector<std::string>> xnote::transfer::vault::csv::rows(const std::string_view text)
{
    std::vector<std::vector<std::string>> out;
    std::vector<std::string> row;
    std::string cell;
    bool quoted = false;

    for (std::size_t i = text.starts_with("\xEF\xBB\xBF") ? 3: 0; i < text.size(); i++) {
        const char c = text[i];

        if (quoted) {
            if (c != '"') cell += c;
            else if (i + 1 < text.size() && text[i + 1] == '"') cell += text[++i];
            else quoted = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            row.push_back(std::move(cell));
            cell.clear();
        } else if (c == '\n') {
            row.push_back(std::move(cell));
            cell.clear();
            if (out.size() >= ROWS_MAX) throw ErrorException(ExternalCode::TransferInvalidFile, "CSV: too many rows");
            out.push_back(std::move(row));
            row.clear();
        } else if (c != '\r') {
            cell += c;
        }
    }
    if (quoted) throw ErrorException(ExternalCode::TransferInvalidFile, "CSV: a quote is not closed");
    if (!cell.empty() || !row.empty()) {
        row.push_back(std::move(cell));
        out.push_back(std::move(row));
    }
    return out;
}

std::string xnote::transfer::vault::csv::line(const std::vector<std::string>& cells)
{
    std::string out;

    for (std::size_t i = 0; i < cells.size(); i++) {
        if (i != 0) out += ',';
        if (cells[i].find_first_of(",\"\r\n") == std::string::npos) {
            out += cells[i];
            continue;
        }
        out += '"';
        for (const char c: cells[i])
            out.append(c == '"' ? 2 : 1, c);
        out += '"';
    }
    return out + "\r\n";
}

std::vector<Item> xnote::transfer::vault::csv::read(const std::string_view text)
{
    const std::vector<std::vector<std::string>> all = xnote::transfer::vault::csv::rows(text);
    std::vector<std::string_view> targets;
    std::vector<Item> items;

    if (all.empty()) return items;
    for (const std::string& header: all.front()) {
        const std::string name = lower(header);
        std::string_view target;

        for (const Column& column: COLUMNS)
            if (!name.empty() && std::find(column.names.begin(), column.names.end(), name) != column.names.end()) target = column.target;
        targets.push_back(target);
    }
    if (std::find(targets.begin(), targets.end(), "password") == targets.end() && std::find(targets.begin(), targets.end(), "title") == targets.end())
        throw ErrorException(ExternalCode::TransferInvalidFile, "CSV: no title or password column");
    for (std::size_t r = 1; r < all.size(); r++) {
        Item item;

        for (std::size_t c = 0; c < all[r].size() && c < targets.size(); c++) {
            const std::string& value = all[r][c];

            if (value.empty()) continue;
            if (targets[c] == "title") item.title = value;
            else if (targets[c] == "url") item.url = value;
            else if (targets[c] == "user") item.user = value;
            else if (targets[c] == "password") item.password = value;
            else if (targets[c] == "notes") item.notes = value;
            else if (targets[c] == "folder") item.folder = value;
            else if (targets[c] == "totp") item.totp = xnote::transfer::vault::totpSeed(value);
            else if (targets[c] == "type") item.type = value == "login" ? "account" : value;
            else item.fields.push_back({all.front()[c], value, false});
        }
        items.push_back(std::move(item));
    }
    return items;
}

std::string xnote::transfer::vault::csv::write(const std::vector<Item>& items)
{
    std::string out = xnote::transfer::vault::csv::line({"folder", "type", "title", "url", "username", "password", "notes", "totp"});

    for (const Item& item: items)
        out += xnote::transfer::vault::csv::line({item.folder, item.type, item.title, item.url, item.user, item.password, item.notes, item.totp});
    return out;
}
