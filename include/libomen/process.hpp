/**
 * @file process.hpp
 *
 * @brief Public interface for interacting with a tracee process.
 *
 * Declares process_state (stopped, running, exited, terminated),
 * stop_reason (a decoded waitpid status), and the process class.
 */


#ifndef OMEN_PROCESS_HPP
#define OMEN_PROCESS_HPP

#include <cstdint>
#include <filesystem>
#include <memory>
#include <sys/types.h>


namespace omen {
    

    /**
     * @brief Defines the possible states of a process.
     *
     * - stopped: process execution is suspended.
     * - running: process is currently executing.
     * - exited: process has completed through an exit mechanism.
     * - terminated: process has been killed by a signal.
     */
    enum class process_state {
        stopped,
        running,
        exited,
        terminated
    };


    /**
     * @brief Represents the reason for a process's state change.
     *
     * Encapsulates the decoded wait_status returned by waitpid(),
     * including the resulting process state, and its associated
     * exit code or signal.
     */
    struct stop_reason {

        /**
         * @brief Constructs a stop reason from a process's wait status.
         *
         * @param[in] wait_status Status returned through waitpid().
         *
         * @throws omen::error If waitpid() fails.
         * @see process::wait_on_signal()
         */
        stop_reason(int wait_status);

        process_state reason; ///< Resulting process state.

        /**
         * @brief Exit code or signal number, depending on @p reason. 
         *
         * - exited: Process exit code.
         * - terminated: Terminating signal number.
         * - stopped: Stopping signal number.
         */
        std::uint8_t info;
    };


    /**
     * @brief Represents a Linux process being traced by OMEN.
     *
     * Provides interfaces for launching, attaching a traced process, and
     * controlling it's execution. 
     *
     * Process objects are non-copyable and must be created through the 
     * launch() or attach() factory methods.
     */
    class process {

        public:

            process() = delete; // disable default constructor
            process(const process&) = delete; // disable copy constructor
            process& operator=(const process&) = delete; // disable copy assignment

            /**
             * @brief Destructor to clean up associated process.
             *
             * Detaches from traced process, and terminates it if @p terminate_on_end_
             * is enabled. Otherwise, the process is allowed to continue execution.
             *
             * @details The deconstructor performs the following actions depending on
             *          the state of the tracee:
             *          - If the tracee is running: sends `SIGSTOP` and wait
             *          - PTRACE_DETATCH ends tracing
             *          - Sends `SIGCONT` to ensure process isn't left stopped
             *          - If OMEN launched it, sends `SIGKILL` and reaps it
             */
            ~process();


            /**
             * @brief Launches a tracee program under debugger control.
             *
             * Creates a child process, establishes tracing relationship, and
             * waits for its initial process event.
             *
             * @param[in] path Filesystem path to executable.
             * @param[in] debug Debug mode.
             *
             * @return Unique pointer to the process object.
             * @throws omen::error If process creation or initialization fails.
             *
             * @note The launched process is intended to be terminated when
             * its associated process object is destroyed.
             */
            static std::unique_ptr<process> launch(std::filesystem::path path, bool debug = true);


            /**
             * @brief Attaches to an existing tracee process.
             *
             * Establishes a tracing relationship with the specified process
             * and waits for its initial process event.
             *
             * @param[in] pid Process identifier of the target process.
             * @return Unique pointer to the process object.
             * @throws omen::error If the PID is invalid or attachment fails.
             *
             * @note The attached process is intended to remain alive when 
             * its associated process object is destroyed.
             */
            static std::unique_ptr<process> attach(pid_t pid);
           

            /**
             * @brief Resumes execution of a stopped process.
             *
             * Updates the process state to process_state::running upon
             * successfully resuming execution.
             *
             * @pre The process is in a ptrace-stop.
             * @throws omen::error If process is unable to be resumed.
             */
            void resume();


            /**
             * @brief Waits for a reportable process event.
             *
             * Blocks until the process stops, exits normally, or is terminated
             * by a signal. Creates a corresponding @p stop_reason object.
             *
             * @return Decoded stop_reason object for the process event.
             * @throws omen::error If waitpid() fails.
             *
             * @details @c waitpid() blocks until the tracee changes state, then
             *          packs the result into an integer. @p stop_reason unpacks it:
             *          - WIFEXITED: exited normally, info holds the exit code
             *          - WIFSIGNALED: killed by a signal, info holds the signal number
             *          - WIFSTOPPED: paused, still alive, info holds the signal number
             */
            stop_reason wait_on_signal();

            
            /**
             * @brief Retrieves the associated process's identifier.
             * 
             * @return PID associated with the process object.
             */
            pid_t pid() const { return pid_; }


            /**
             * @brief Retrieves the associated process's state.
             *
             * @return process_state associated with the process object.
             */
            process_state state() const { return state_; }

        private:

            /**
             * @brief Initializes a process object.
             *
             * @param[in] pid Process identifier of the target process.
             * @param[in] terminate_on_end Whether to terminate the target
             *            process when this object is destroyed.
             * @param[in] is_attached Whether the debugger is attached to
             *            the launched process.
             *
             * @note Does not setup the tracing relationship itself.
             *
             * @see launch()
             * @see attach()
             */
            process(pid_t pid, bool terminate_on_end, bool is_attached)
                : pid_(pid), 
                  terminate_on_end_(terminate_on_end),
                  is_attached_(is_attached),
                  state_(is_attached_ ? process_state::stopped
                                      : process_state::running)
        {}


            pid_t pid_ = 0; ///< Target process identifier.

            bool terminate_on_end_ = true; ///< Whether to terminate the target upon destruction.

            bool is_attached_ = true; ///< Whether the debugger is attached to the launched process.

            process_state state_ = process_state::stopped; ///< Most recently recorded execution state.
   
            int pending_signal_ = 0; ///< Signal to deliver on the next resume, or 0.
    };

}

#endif
