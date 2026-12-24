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
##  @file ProfilerProvider.hpp

File Description:
##  Graph of a Profiler base
\**************************************************************/

#ifndef PROFILERPROVIDER_H
    #define PROFILERPROVIDER_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp> // _hot
    #include "IProvider.hpp"   // xnote::graph::IProvider

namespace xnote::graph { // namespace start

//----------------------------------------------------------------//
/* CLASS */

// The entities as nodes (category = type) and their relations as edges
class ProfilerProvider final: public xnote::graph::IProvider {
    public:
        // ---------- Pre-Function -------- //
        _hot void provide(xnote::graph::Model& model) const override;

        // ------------ Operator ---------- //
        ProfilerProvider& operator=(const ProfilerProvider& other) = delete;
        ProfilerProvider& operator=(ProfilerProvider&& other) = delete;

        // ---------- Constructor --------- //
        ProfilerProvider() = default;

        ProfilerProvider(const ProfilerProvider& other) = delete;
        ProfilerProvider(ProfilerProvider&& other) = delete;

        // ----------- Destructor --------- //
        ~ProfilerProvider() override = default;
};

} // namespace end

#endif /* PROFILERPROVIDER_H */
