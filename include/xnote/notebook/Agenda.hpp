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
##  @file Agenda.hpp

File Description:
##  Reads of the calendar, the tasks and the journal: range, filters and sorts over the records
\**************************************************************/
#ifndef AGENDA_H
    #define AGENDA_H
    //----------------------------------------------------------------//
    /* INCLUDE */
    /* type */
    #define _Attribute
    #define _Exception
    #include <utils/utils.hpp>                 // _cold, _hot, _nodiscard
    #include "xnote/notebook/NotebookType.hpp" // xnote::notebook::Range, TaskQuery, JournalQuery, Found
    #include "xnote/notebook/IRecords.hpp"     // xnote::notebook::IRecords
    #include <string_view>                     // std::string_view
    #include <string>                          // std::string
namespace xnote::notebook { // namespace start
//----------------------------------------------------------------//
/* CLASS */
// Contract M4-4A section 3. Dates are the plain days of the client; "today" is given by the caller.
class Agenda {
    public:
        // ---------- Pre-Function -------- //
        _hot _nodiscard static xnote::notebook::Range range(const xnote::notebook::IRecords& records, const std::string& from, const std::string& to, const bool events, const bool tasks, const bool journal); // NotebookInvalid (bad date, to before from), NotebookLimit (over 366 days)
        _hot _nodiscard static xnote::notebook::Found tasks(const xnote::notebook::IRecords& records, const xnote::notebook::TaskQuery& query); // filtered and sorted; NotebookInvalid (bad state, sort, date)
        _hot _nodiscard static xnote::notebook::Found journal(const xnote::notebook::IRecords& records, const xnote::notebook::JournalQuery& query); // filtered, newest first unless ascending
        _hot _nodiscard static std::string state(const std::string_view data, const std::string& today); // overdue, today, week, later, someday or done: the state of a task

        // ------------ Operator ---------- //
        Agenda& operator=(const Agenda& other) = delete;
        Agenda& operator=(Agenda&& other) = delete;

        // ---------- Constructor --------- //
        Agenda() = delete;
        Agenda(const Agenda& other) = delete;
        Agenda(Agenda&& other) = delete;

        // ----------- Destructor --------- //
        ~Agenda() = default;
};
} // namespace end
#endif /* AGENDA_H */
