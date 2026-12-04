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
##  @file TempDir.hpp

File Description:
##  RAII temporary directory used by the tests (Linux and Windows)
\**************************************************************/

#ifndef TEMPDIR_H
    #define TEMPDIR_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <system_error> // std::error_code
    #include <filesystem>   // std::filesystem::path, std::filesystem::temp_directory_path
    #include <stdexcept>    // std::runtime_error
    #include <cstdint>      // std::uint64_t
    #include <cstddef>      // std::size_t
    #include <random>       // std::random_device
    #include <string>       // std::string, std::to_string

namespace tests::tools { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Create a unique directory at construction and remove it at destruction
class TempDir {
    private:
        std::filesystem::path _path;

    public:
        // ------------ Function ---------- //
        const std::filesystem::path& path(void) const                  {return this->_path;};
        std::filesystem::path operator/(const std::string& name) const {return this->_path / name;};

        // ---------- Constructor --------- //
        TempDir(void)
        {
            std::random_device random;

            // create_directory is false when the name is taken: try another one
            for (std::size_t i = 0; i < 16; ++i) {
                const std::uint64_t id = (static_cast<std::uint64_t>(random()) << 32) | random();
                this->_path = std::filesystem::temp_directory_path() / ("xnote-tests-" + std::to_string(id));
                if (std::filesystem::create_directory(this->_path)) return;
            }
            throw std::runtime_error("no free temporary directory"); // std only: the test tools work without libutils (xstyle: ignore LU-EXCEPTION)
        };

        TempDir(const TempDir& other) = delete;
        TempDir& operator=(const TempDir& other) = delete;

        // ----------- Destructor --------- //
        ~TempDir() {std::error_code ec; std::filesystem::remove_all(this->_path, ec);};
};

} // namespace end
#endif /* TEMPDIR_H */
