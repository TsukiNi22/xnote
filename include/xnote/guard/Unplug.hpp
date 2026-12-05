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
##  @file Unplug.hpp

File Description:
##  Base medium unplugged: the folder of a sensitive base gone or on another device
\**************************************************************/

#ifndef UNPLUG_H
    #define UNPLUG_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _cold, _hot, _nodiscard
    #include "GuardType.hpp"   // xnote::guard::Sources (device probe)
    #include <filesystem>      // std::filesystem::path
    #include <functional>      // std::function
    #include <optional>        // std::optional
    #include <cstdint>         // std::uint64_t
    #include <cstddef>         // std::size_t
    #include <string>          // std::string
    #include <map>             // std::map

namespace xnote::guard { // namespace start
//----------------------------------------------------------------//
/* TYPEDEF */

using DeviceProbe = std::function<std::optional<std::uint64_t>(const std::filesystem::path& folder)>;

//----------------------------------------------------------------//
/* CLASS */

// Polled by the guard every tick (one stat per watched folder): portable, no inotify or device notification to keep
// alive, and a lazy unmount or a USB key pulled out both show as a folder gone or a device that changed (the mount point
// left behind is on the parent device). Not thread safe (the guard holds its lock)
class Unplug {
    private:
        std::map<std::string, std::filesystem::path> _folders; // by base id
        std::map<std::string, std::optional<std::uint64_t>> _devices; // device of each folder when it was added

    public:
        // ---------- Pre-Function -------- //
        _cold void add(const std::string& id, const std::filesystem::path& folder, const xnote::guard::DeviceProbe& probe); // reads the device now
        _cold void remove(const std::string& id);
        _hot _nodiscard std::optional<std::string> check(const xnote::guard::DeviceProbe& probe) const; // the id of the first base whose folder is gone, none = all there

        // ------------ Function ---------- //
        /* getter */
        _hot _nodiscard inline std::size_t size(void) const {return this->_folders.size();};
        _hot _nodiscard inline bool empty(void) const       {return this->_folders.empty();};

        // ------------ Operator ---------- //
        Unplug& operator=(const Unplug& other) = delete;
        Unplug& operator=(Unplug&& other) = delete;

        // ---------- Constructor --------- //
        Unplug() = default;

        Unplug(const Unplug& other) = delete;
        Unplug(Unplug&& other) = delete;

        // ----------- Destructor --------- //
        ~Unplug() = default;
};

} // namespace end
#endif /* UNPLUG_H */
