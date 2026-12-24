/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 05/12/2026 by @author Tsukini

File Name:
##  @file Launch.cpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#define _Attribute
#define _Exception
#include <utils/utils.hpp>
#include "xnote/install/wizard/Platform.hpp"
#include "xnote/install/wizard/Wizard.hpp"
#include <system_error>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using utils::exception::ErrorException;
using utils::exception::ExternalCode;

/* ------------------------------- launch ------------------------------- */

void xnote::install::Wizard::launch(const xnote::install::WizardResult& result)
{
    std::error_code error;

    if (result.launch.empty() || !fs::is_regular_file(result.launch, error)) throw ErrorException(ExternalCode::InstallLaunchRefused);
    if (!xnote::install::spawn_detached(result.launch)) throw ErrorException(ExternalCode::InstallLaunchRefused);
}
