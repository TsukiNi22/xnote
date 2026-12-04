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
##  @file ExpectCode.hpp

File Description:
##  Check that a call throws a libutils exception with an exact code
\**************************************************************/

#ifndef EXPECTCODE_H
    #define EXPECTCODE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp> // IException, InternalCode, ExternalCode
    #include <gtest/gtest.h>   // ADD_FAILURE, EXPECT_EQ

namespace tests::tools { // namespace start
//----------------------------------------------------------------//
/* FUNCTION */

// The call must throw an exception whose code is `code`; the info (field and rule) is returned ("" when nothing was thrown)
template <typename Function>
std::string expectCode(Function function, const utils::exception::ExternalCode code)
{
    try {
        function();
    } catch (const utils::exception::IException& e) {
        EXPECT_EQ(e.getCode(), static_cast<utils::exception::InternalCode>(code));
        return e.info();
    }
    ADD_FAILURE() << "no exception";
    return {};
}

} // namespace end
#endif /* EXPECTCODE_H */
