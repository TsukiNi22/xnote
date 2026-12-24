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
##  @file BaseLock.cpp

File Description:
##  Lock of the folder of a base on Windows: <folder>/.lock without write sharing
\**************************************************************/

#include <windows.h> // xstyle: ignore CPP-INCLUDE-ORDER (windows.h before libutils, its _unused macro breaks winioctl.h)
#define _Attribute
#define _Exception
#define _Platform
#include <utils/utils.hpp>
#include "xnote/storage/Base.hpp"
#include "xnote/storage/Sql.hpp"
#include <filesystem>
#include <string>

void xnote::storage::Base::lock_(void)
{
    const std::filesystem::path file = this->_folder / ".lock";
    const std::string content = this->lockText_();

    // No write sharing: a second opener gets a sharing violation; deleted when the handle closes (crash included)
    HANDLE handle = CreateFileW(file.wstring().c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    DWORD written = 0;

    if (handle == INVALID_HANDLE_VALUE) _unlikely {
        const DWORD code = GetLastError();

        if (code == ERROR_SHARING_VIOLATION || code == ERROR_ACCESS_DENIED || code == ERROR_LOCK_VIOLATION)
            throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageBaseLocked, xnote::storage::sql::utf8(this->_folder));
        throw utils::exception::ErrorException(utils::exception::ExternalCode::StorageIo, "cannot create the lock file");
    }
    (void)SetEndOfFile(handle);
    (void)WriteFile(handle, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    this->_lock = reinterpret_cast<std::intptr_t>(handle);
}

void xnote::storage::Base::unlock_(void) noexcept
{
    if (this->_lock == -1) return;
    (void)CloseHandle(reinterpret_cast<HANDLE>(this->_lock));
    this->_lock = -1;
}
