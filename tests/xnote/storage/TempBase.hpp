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
##  @file TempBase.hpp

File Description:
##  Tests of the storage: a temporary base folder, deleted at the end, and the exception code check
\**************************************************************/

#ifndef TEMPBASE_H
    #define TEMPBASE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>               // IException, InternalCode, ExternalCode
    #include "xnote/storage/StorageType.hpp" // xnote::storage::Mode
    #include "xnote/storage/Base.hpp"        // xnote::storage::Base
    #include <gtest/gtest.h>                 // ADD_FAILURE, EXPECT_EQ
    #include <system_error>                  // std::error_code
    #include <filesystem>                    // std::filesystem::path
    #include <random>                        // std::random_device
    #include <string>                        // std::string

namespace tests::storage { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The call must throw an exception whose code is `code`; its info is returned ("" when nothing was thrown)
template<typename Fn>
std::string expectCode(Fn fn, const utils::exception::ExternalCode code)
{
    try {
        fn();
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(code));
        return e.info();
    }
    ADD_FAILURE() << "no exception";
    return {};
}

//----------------------------------------------------------------//
/* CLASS */

// A new folder in the temporary directory (a base is created in it unless empty_folder), removed with its content
class TempBase {
    private:
        std::filesystem::path _folder;

    public:
        // ------------ Function ---------- //
        /* getter */
        inline const std::filesystem::path& getFolder(void) const {return this->_folder;};

        // ---------- Constructor --------- //
        TempBase(const bool empty_folder = false)
        {
            std::random_device device;

            this->_folder = std::filesystem::temp_directory_path() / ("xnote-storage-test-" + std::to_string(device()) + std::to_string(device()));
            if (empty_folder) std::filesystem::create_directories(this->_folder);
            else xnote::storage::Base::create(this->_folder, xnote::storage::Mode::Notebook, "Notes example");
        };

        TempBase(const TempBase& other) = delete;
        TempBase(TempBase&& other) = delete;

        // ----------- Destructor --------- //
        ~TempBase() noexcept
        {
            std::error_code error;

            (void)std::filesystem::remove_all(this->_folder, error);
        };
};

} // namespace end
#endif /* TEMPBASE_H */
