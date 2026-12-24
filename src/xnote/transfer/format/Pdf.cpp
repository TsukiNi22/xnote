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
##  @file Pdf.cpp

File Description:
##  PDF export through libharu
\**************************************************************/

#define _Exception
#include <utils/utils.hpp> // utils::exception
#include "xnote/transfer/format/Document.hpp"
#include "xnote/transfer/format/Text.hpp" // xnote::transfer::format::text
#include <algorithm>                      // std::min
#include <hpdf.h>                         // HPDF_Doc
#include <memory>                         // std::unique_ptr
#include <string>                         // std::string

using utils::exception::ExternalCode;
using utils::exception::ErrorException;
using xnote::transfer::Dataset;
using xnote::transfer::File;
using xnote::storage::Record;
namespace format = xnote::transfer::format;

namespace {
constexpr float MARGIN = 56.0F; // points
constexpr float SIZE = 10.0F;
constexpr float TITLE_SIZE = 15.0F;

// Windows-1252 is what the built-in fonts of a PDF reader cover
std::string latin(const std::string_view text, std::size_t& lost)
{
    static constexpr std::pair<std::uint32_t, unsigned char> HIGH[] = {{0x20AC, 0x80}, {0x2018, 0x91}, {0x2019, 0x92}, {0x201C, 0x93}, {0x201D, 0x94},
        {0x2022, 0x95}, {0x2013, 0x96}, {0x2014, 0x97}, {0x2026, 0x85}, {0x0152, 0x8C}, {0x0153, 0x9C}, {0x2122, 0x99}};
    std::string out;

    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        const std::size_t width = first < 0x80 ? 1 : first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
        std::uint32_t code = first < 0x80 ? first : first & (0x3FU >> (width - 1));

        for (std::size_t k = 1; k < width && i + k < text.size(); k++)
            code = (code << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3FU);
        i += width;
        if (code == '\t') out += "    ";
        else if (code == '\n' || (code >= 32 && code < 127) || (code >= 160 && code < 256)) out.push_back(static_cast<char>(code));
        else if (code >= 32) {
            char found = '?';

            for (const auto &[from, to]: HIGH)
                if (code == from) found = static_cast<char>(to);
            if (found == '?') lost++;
            out.push_back(found);
        }
    }
    return out;
}

class Writer {
    private:
        std::unique_ptr<std::remove_pointer_t<HPDF_Doc>, void (*)(HPDF_Doc)> _pdf{HPDF_New(nullptr, nullptr), HPDF_Free};
        HPDF_Page _page = nullptr;
        HPDF_Font _font = nullptr;
        HPDF_Font _bold = nullptr;
        float _y = 0;

        void page(void)
        {
            this->_page = HPDF_AddPage(this->_pdf.get());
            if (this->_page == nullptr) throw ErrorException(ExternalCode::TransferFailure, "PDF page");
            HPDF_Page_SetSize(this->_page, HPDF_PAGE_SIZE_A4, HPDF_PAGE_PORTRAIT);
            this->_y = HPDF_Page_GetHeight(this->_page) - MARGIN;
        }

        void draw(const std::string& text, HPDF_Font font, const float size)
        {
            if (this->_page == nullptr || this->_y - size < MARGIN) this->page();
            this->_y -= size * 1.4F;
            HPDF_Page_BeginText(this->_page);
            HPDF_Page_SetFontAndSize(this->_page, font, size);
            HPDF_Page_TextOut(this->_page, MARGIN, this->_y, text.c_str());
            HPDF_Page_EndText(this->_page);
        }

    public:
        void gap(void) {this->_y -= SIZE;};

        // One source line, wrapped on the words to the width of the page
        void write(std::string line, const bool bold, const float size)
        {
            HPDF_Font font = bold ? this->_bold : this->_font;

            do {
                if (this->_page == nullptr) this->page();
                HPDF_Page_SetFontAndSize(this->_page, font, size);
                const float width = HPDF_Page_GetWidth(this->_page) - 2 * MARGIN;
                std::size_t fit = HPDF_Page_MeasureText(this->_page, line.c_str(), width, HPDF_TRUE, nullptr);

                if (fit == 0) fit = HPDF_Page_MeasureText(this->_page, line.c_str(), width, HPDF_FALSE, nullptr); // a word wider than the page
                fit = std::min(std::max<std::size_t>(fit, 1), line.size());
                this->draw(line.substr(0, fit), font, size);
                line.erase(0, fit);
            } while (!line.empty());
        }

        std::string bytes(void)
        {
            if (this->_page == nullptr) this->page();
            if (HPDF_SaveToStream(this->_pdf.get()) != HPDF_OK) throw ErrorException(ExternalCode::TransferFailure, "PDF save");
            HPDF_UINT32 size = HPDF_GetStreamSize(this->_pdf.get());
            std::string out(size, '\0');

            HPDF_ResetStream(this->_pdf.get());
            (void)HPDF_ReadFromStream(this->_pdf.get(), reinterpret_cast<HPDF_BYTE*>(out.data()), &size);
            out.resize(size);
            return out;
        }

        Writer(void)
        {
            if (this->_pdf == nullptr) throw ErrorException(ExternalCode::TransferFailure, "PDF");
            HPDF_SetCompressionMode(this->_pdf.get(), HPDF_COMP_ALL);
            this->_font = HPDF_GetFont(this->_pdf.get(), "Helvetica", "WinAnsiEncoding");
            this->_bold = HPDF_GetFont(this->_pdf.get(), "Helvetica-Bold", "WinAnsiEncoding");
            if (this->_font == nullptr || this->_bold == nullptr) throw ErrorException(ExternalCode::TransferFailure, "PDF font");
        }
};
} // namespace

File format::pdf(Dataset& dataset)
{
    Writer writer;
    std::size_t lost = 0;

    for (const Record& record: dataset.records) {
        writer.write(latin(format::text::title(record), lost), true, TITLE_SIZE);
        const std::string content = latin(format::text::body(record), lost);

        for (std::size_t start = 0; start < content.size();) {
            const std::size_t end = std::min(content.find('\n', start), content.size());
            const std::string line = content.substr(start, end - start);

            if (line.empty()) writer.gap();
            else writer.write(line, line.starts_with('#'), SIZE);
            start = end + 1;
        }
        for (const auto &[key, value]: format::text::details(record))
            writer.write(latin("- " + key + ": " + value, lost), false, SIZE);
        writer.gap();
    }
    if (lost != 0) dataset.warnings.push_back(std::to_string(lost) + " character(s) not covered by the PDF font are written '?'");
    return xnote::transfer::makeFile((dataset.name.empty() ? "xnote" : dataset.name) + ".pdf", writer.bytes());
}
