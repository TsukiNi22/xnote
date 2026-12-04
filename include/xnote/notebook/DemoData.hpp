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
##  @file DemoData.hpp

File Description:
##  The rows of the demo notebook (generated from web/demo by gen_demo_data.js)
\**************************************************************/

#ifndef DEMODATA_H
    #define DEMODATA_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <string_view> // std::string_view
    #include <vector>      // std::vector

namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* STRUCT */

// The records of one kind as a JSON array (each with its "id"), in the order they are written
struct DemoRows {
    std::string_view kind;
    std::string_view json;
};

// Every kind of the demo, the ones other records point at first (templates, media, tasks, tables, pages...)
const std::vector<xnote::notebook::DemoRows>& demoRows(void);

} // namespace end
#endif /* DEMODATA_H */
