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
#include <sys/user.h>


namespace omen {
    

    /**
     * @brief Defines the possible states of a process.
     *
     * - stopped: Process execution is suspended.
     * - running: Process is currently executing.
     * - exited: Process has completed through an exit mechanism.
     * - terminated: Process has been killed by a signal.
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
         * @see omen::process::wait_on_signal()
         */
        stop_reason(int wait_status);

        process_state reason; ///< Resulting process state.

        /**
         * @brief Exit code or signal number, depending on `reason`.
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
     * Provides interfaces for launching or attaching to a traced process,
     * and controlling its execution.
     *
     * Process objects are non-copyable and must be created through the
     * launch() or attach() factory methods.
     */
    class process {

        public:

            process() = delete; // Disable default constructor.
            process(const process&) = delete; // Disable copy constructor.
            process& operator=(const process&) = delete; // Disable copy assignment.

            /**
             * @brief Destructor to clean up associated process.
             *
             * @details The destructor performs the following actions:
             *          - If the process has already ended: Does nothing.
             *          - If OMEN launched it: Sends `SIGKILL` and reaps
             *            it, without letting it run again.
             *          - If OMEN attached to it: Stops it if it is running,
             *            detaches with `PTRACE_DETACH`, then sends `SIGCONT`
             *            so it isn't left stopped.
             */
            ~process();


            /**
             * @brief Launches a tracee program under debugger control.
             *
             * Creates a child process, establishes tracing relationship, and
             * waits for its initial process event.
             *
             * @param[in] path Filesystem path to executable or program name found
             *                 through PATH.
             * @param[in] debug Debug mode that determines whether the process is traced.
             *
             * @return Unique pointer to the process object.
             *
             * @throws omen::error If process creation or initialization fails.
             *
             * @note The launched process is intended to be terminated when
             *       its associated process object is destroyed.
             */
            static std::unique_ptr<process> launch(std::filesystem::path path, bool debug = true);


            /**
             * @brief Attaches to an existing process.
             *
             * Establishes a tracing relationship with the specified process
             * and waits for its initial process event.
             *
             * @param[in] pid Process identifier of the target process.
             *
             * @return Unique pointer to the process object.
             *
             * @throws omen::error If the PID is invalid or attachment fails.
             *
             * @note The attached process is intended to remain alive when
             *       its associated process object is destroyed.
             */
            static std::unique_ptr<process> attach(pid_t pid);
           

            /**
             * @brief Resumes execution of a stopped process.
             *
             * Updates the process state to process_state::running upon
             * successfully resuming execution.
             *
             * @details If a signal stopped the process, it is delivered on resuming,
             *          except for `SIGTRAP`, `SIGINT`, and `SIGSTOP`, which are discarded.
             *
             * @pre The process is in a ptrace-stop.
             *
             * @throws omen::error If process is unable to be resumed.
             */
            void resume();


            /**
             * @brief Waits for a reportable process event.
             *
             * Blocks until the process stops, exits normally, or is terminated
             * by a signal. Creates a corresponding stop_reason object.
             *
             * @details waitpid() blocks until the tracee changes state, then
             *          packs the result into an integer. stop_reason unpacks it:
             *          - `WIFEXITED`: Exited normally, `info` holds the exit code.
             *          - `WIFSIGNALED`: Killed by a signal, `info` holds the signal number.
             *          - `WIFSTOPPED`: Paused, still alive, `info` holds the signal number.
             *
             * @return Decoded stop_reason object for the process event.
             *
             * @throws omen::error If waitpid() fails.
             */
            stop_reason wait_on_signal();


            /**
             * @brief Fetches the registers stored in `user_regs_struct` from the tracee.
             *
             * Uses `PTRACE_GETREGS` to copy the tracee's general-purpose registers and returns
             * the corresponding struct.
             *
             * @return The `user_regs_struct` containing the register values fetched from the tracee.
             *
             * @pre The process is in a ptrace-stop.
             *
             * @throws omen::error If ptrace is unable to fetch the tracee's registers.
             */
            user_regs_struct get_registers() const;


            /**
             * @brief Fetches the registers stored in `user_fpregs_struct` from the tracee.
             *
             * Uses `PTRACE_GETFPREGS` to copy the tracee's floating-point registers and returns
             * the corresponding struct.
             *
             * @return The `user_fpregs_struct` containing the register values fetched from the tracee.
             *
             * @pre The process is in a ptrace-stop.
             *
             * @throws omen::error If ptrace is unable to fetch the tracee's registers.
             */
            user_fpregs_struct get_fp_registers() const;


            /**
             * @brief Sets the tracee's general-purpose register values.
             *
             * Uses `PTRACE_SETREGS` to set the value of the tracee's registers 
             * specified in `user_regs_struct` to those in @p regs.
             *
             * @param[in] regs Register values to write.
             *
             * @pre The process is in a ptrace-stop.
             *
             * @throws omen::error If ptrace is unable to set the tracee's registers.
             *
             * @note Writes every register, so start from a recent get_registers() snapshot.
             */
            void set_registers(const user_regs_struct& regs); 


            /**
             * @brief Sets the tracee's floating-point register values.
             *
             * Uses `PTRACE_SETFPREGS` to set the value of the tracee's registers 
             * specified in `user_fpregs_struct` to those in @p fpregs.
             *
             * @param[in] fpregs Register values to write.
             *
             * @pre The process is in a ptrace-stop.
             *
             * @throws omen::error If ptrace is unable to set the tracee's registers.
             *
             * @note Writes every register, so start from a recent get_fp_registers() snapshot.
             */
            void set_fp_registers(const user_fpregs_struct& fpregs); 

            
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
             *
             * @note This is the last recorded state. It is only updated by resume() and
             *       wait_on_signal(), so the process may have changed state since.
             */
            process_state state() const { return state_; }

        private:

            /**
             * @brief Initializes a process object.
             *
             * @param[in] pid Process identifier of the target process.
             * @param[in] terminate_on_end Whether to terminate the target
             *                             process when this object is destroyed.
             * @param[in] is_attached Whether the debugger is attached to
             *                        the launched process.
             *
             * @note Does not set up the tracing relationship itself.
             *
             * @see omen::process::launch()
             * @see omen::process::attach()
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
