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
##  @file Levels.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/InstallType.hpp"
#include "xnote/install/Levels.hpp"
#include <string_view>

int xnote::install::Levels::resolve(const xnote::install::CreateRequest& request)
{
    int level = XNOTE_LEVEL_OPEN;

    if (!xnote::install::Levels::isMode(request.mode)) throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "unknown mode");
    if (request.preset == "open") level = XNOTE_LEVEL_OPEN;
    else if (request.preset == "restricted") level = XNOTE_LEVEL_RESTRICTED;
    else if (request.preset == "custom") level = (request.encrypted.value_or(false) ? XNOTE_LEVEL_ENCRYPTED : 0) | (request.sensitive.value_or(false) ? XNOTE_LEVEL_SENSITIVE : 0);
    else throw utils::exception::ErrorException(utils::exception::ExternalCode::ApiBadRequest, "unknown preset");
    if (request.mode == "notebook" && level != XNOTE_LEVEL_OPEN)
        throw utils::exception::ErrorException(utils::exception::ExternalCode::InstallInvalidLevel, "a Notebook is always Open");
    if (request.mode == "vault" && !xnote::install::Levels::encrypted(level))
        throw utils::exception::ErrorException(utils::exception::ExternalCode::InstallInvalidLevel, "a Vault is encrypted at least");
    return level;
}
