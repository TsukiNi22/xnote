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
##  @file Invite.cpp

File Description:
##  Invitation of the terminal: QR code drawn with half blocks
\**************************************************************/

#define _Attribute
#define _IOManip
#include <utils/utils.hpp>
#include "xnote/server/e2e/Invite.hpp"
#include <qrcodegen.hpp>
#include <string_view>
#include <string>

namespace {

constexpr int QUIET = 2; // white modules around the code

} // namespace

std::string xnote::server::e2e::invite_text(const std::string_view url, const std::string_view code, const bool qr)
{
    const std::string link = std::string(url) + "#pair=" + std::string(code);
    std::string out = "Server mode: " + std::string(url) + "\nPairing code: " + std::string(code) + "\n";

    if (!qr) return out;

    const qrcodegen::QrCode drawing = qrcodegen::QrCode::encodeText(link.c_str(), qrcodegen::QrCode::Ecc::LOW);
    const int end = drawing.getSize() + QUIET;

    for (int y = -QUIET; y < end; y += 2) { // two rows of modules per line; getModule is false outside the code
        out += utils::iomanip::color(utils::iomanip::Color::Black) + utils::iomanip::color(utils::iomanip::BackColor::BrightWhite);
        for (int x = -QUIET; x < end; ++x) {
            const bool top = drawing.getModule(x, y);
            const bool bottom = drawing.getModule(x, y + 1);

            out += top && bottom ? "\u2588" : top ? "\u2580" : bottom ? "\u2584" : " ";
        }
        out += utils::iomanip::reset() + "\n";
    }
    return out;
}
