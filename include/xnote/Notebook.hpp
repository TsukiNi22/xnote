/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 06/09/2026 by @author Tsukini

File Name:
##  @file Notebook.hpp

File Description:
##  You know, I don t think there are good or bad descriptions,
##  for me, life is all about functions...
\**************************************************************/

#ifndef NOTEBOOK_H
    #define NOTEBOOK_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    //#include <iostream>

namespace xnote { // namespace start
//----------------------------------------------------------------//
/* CLASS */

class Notebook {
    private:
        /* Nothing */

    public:
        // ---------- Pre-Function -------- //
        void init(const int argc, const char* const argv[]);
        void run(void);

        // ------------ Operator ---------- //
        Notebook& operator=(const Notebook& other) = delete;
        Notebook& operator=(Notebook&& other) = delete;

        // ---------- Constructor --------- //
        Notebook() = default;
        Notebook(const Notebook& other) = delete;
        Notebook(Notebook&& other) = delete;

        // ----------- Destructor --------- //
        ~Notebook() = default;
};

} // namespace end
#endif /* NOTEBOOK_H */
