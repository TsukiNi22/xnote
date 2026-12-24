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
##  @file ChildProcess.hpp

File Description:
##  A child process tied to the core: it dies with it (platform file: linux/ or windows/)
\**************************************************************/

#ifndef CHILDPROCESS_H
    #define CHILDPROCESS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #define _Attribute
    #include <utils/utils.hpp>              // _cold, _nodiscard
    #include <atomic>                       // std::atomic
    #include <string>                       // std::string
    #include <vector>                       // std::vector

namespace xnote::window { // namespace start
//----------------------------------------------------------------//
/* CLASS */

// Linux: posix_spawn, the child sets PR_SET_PDEATHSIG (SIGKILL) and has /dev/null for its streams. Windows: CreateProcessW inside a Job object
// with JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE. The arguments are an array, never a shell line.
class ChildProcess final {
    private:
        std::atomic<long> _pid = -1; // Linux pid, -1 when not running (wait and terminate may run on two threads)
        _unused void* _handle = nullptr; // Windows: process handle (the Job handle follows it)
        _unused void* _job = nullptr; // Windows: Job object

    public:
        // ---------- Pre-Function -------- //
        _cold void start(const std::vector<std::string>& argv); // WindowSpawnFailed; argv[0] is the program path
        _cold void wait(void) noexcept; // blocks until the child ends (any thread); returns at once when not running
        _cold void terminate(void) noexcept; // SIGTERM then SIGKILL after a short delay (Windows: TerminateProcess); no effect when not running
        /* getter */
        _cold _nodiscard bool running(void) const noexcept;

        // ------------ Operator ---------- //
        ChildProcess& operator=(const ChildProcess& other) = delete;
        ChildProcess& operator=(ChildProcess&& other) = delete;

        // ---------- Constructor --------- //
        ChildProcess() = default;
        ChildProcess(const ChildProcess& other) = delete;
        ChildProcess(ChildProcess&& other) = delete;

        // ----------- Destructor --------- //
        ~ChildProcess() {this->terminate();};
};

} // namespace end
#endif /* CHILDPROCESS_H */
