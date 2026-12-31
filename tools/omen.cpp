/**
 * @file omen.cpp
 *
 * @brief Command-line interface for the OMEN debugger.
 */


#include <libomen/process.hpp>
#include <libomen/error.hpp>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <unistd.h>
#include <string_view>
#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <editline/readline.h>
#include <string>
#include <system_error>
#include <vector>
#include <cstring>
#include <csignal>
#include <cerrno>


namespace {

    // PID of target while it's running, or 0 if there's nothing to interrupt.
    volatile std::sig_atomic_t running_pid = 0;

    // Whether the terminal sends SIGINT to the target as well as to OMEN.
    volatile std::sig_atomic_t shares_terminal = 0;

    // Set when Ctrl+C is pressed, so main_loop() can differentiate it from Ctrl+D.
    volatile std::sig_atomic_t interrupted = 0;


    /**
     * @brief Pauses the running target when Ctrl+C is pressed.
     *
     * @details The first press stops the target with `SIGINT`. If the target is
     *          still running, a second press stops it with `SIGSTOP`, which can't
     *          be blocked. When no target is running, only `interrupted` is set.
     *
     * @note This is a signal handler, so it must only call async-signal-safe
     *       functions, and must preserve `errno`.
     */
    void handle_sigint(int) 
    {
        // kill() may change errno, which the main code may be about to read.
        int saved_errno = errno; 

        if (running_pid != 0) {
            if (interrupted)
                kill(running_pid, SIGSTOP); // Second Ctrl+C: Force a stop.
            else if (!shares_terminal)
                kill(running_pid, SIGINT);
        }

        interrupted = 1;
        errno = saved_errno;
    }


    /**
     * @brief Retrieves the abbreviated name of a signal.
     *
     * @param[in] signal Signal number.
     *
     * @return Name without the `SIG` prefix, such as `SEGV`, or the signal number
     *         as text if the signal has no name.
     */
    std::string signal_name(int signal) {
        const char* name = sigabbrev_np(signal);
        return name != nullptr ? name : std::to_string(signal);
    }
    

    /**
     * @brief Prints why a process stopped, exited, or was terminated.
     *
     * @param[in] process Process that the event belongs to.
     * @param[in] reason Decoded process event.
     */
    void print_stop_reason(const omen::process& process, omen::stop_reason reason)
    {
        std::cout << "Process " << process.pid() << ' ';

        switch(reason.reason) {
        
            case omen::process_state::exited:
                std::cout << "exited with status " << static_cast<int>(reason.info);
                break;

            case omen::process_state::terminated:
                std::cout << "terminated with signal " << signal_name(reason.info);
                break;

            case omen::process_state::stopped:
                std::cout << "stopped with signal " << signal_name(reason.info);
                break;

            default:
                break;
        }
        std::cout << std::endl;
    }


    /**
     * @brief Splits a string into the pieces between delimiters.
     *
     * @param[in] str String to split.
     * @param[in] delimiter Character that separates the pieces.
     *
     * @return Pieces in order, without empty ones.
     */
    std::vector<std::string> split(std::string_view str, char delimiter) 
    {
        std::vector<std::string> out{};
        std::stringstream ss {std::string{str}};
        std::string item;

        while (std::getline(ss, item, delimiter)) {
            if (!item.empty()) // Skip empty pieces.
                out.push_back(item);
        }

        return out;
    }


    /**
     * @brief Determines whether one string is a prefix of another.
     *
     * @param[in] str Possible prefix.
     * @param[in] of String to compare against.
     *
     * @return true if @p of starts with @p str, false otherwise.
     *
     * @note An empty string is a prefix of every string.
     */
    bool is_prefix(std::string_view str, std::string_view of) 
    {
        if (str.size() > of.size())
            return false;
        return std::equal(str.begin(), str.end(), of.begin());
    }


    /**
     * @brief Prints the command-line usage of OMEN.
     *
     * @param[in,out] out Stream to print to.
     */
    void print_usage(std::ostream& out)
    {
        out << "Usage:\n"
            << "  omen <program>    Launch a program and debug it\n"
            << "  omen -p <pid>     Attach to a running process\n"
            << "  omen -h, --help   Show this message\n"
            << "\n"
            << "While the target is running, press Ctrl+C to pause it. If it doesn't\n"
            << "stop, press Ctrl+C again to force it.\n";
    }


    /**
     * @brief Converts a command-line argument to a PID.
     *
     * @param[in] str Argument to convert.
     *
     * @return Process identifier, which is always positive.
     *
     * @throws omen::error If @p str isn't entirely a positive number, or is too large.
     */
    pid_t parse_pid(std::string_view str)
    {
        pid_t pid = 0;
        const char* end = str.data() + str.size();
        auto [parsed_to, status] = std::from_chars(str.data(), end, pid);

        // The whole argument must be a number, so that "12abc" isn't read as 12.
        if (status != std::errc{} || parsed_to != end || pid <= 0) {
            omen::error::send("Invalid PID: " + std::string{str});
        }

        return pid;
    }


    /**
     * @brief Launches or attaches to the target described by the command-line arguments.
     *
     * @param[in] args Command-line arguments, without the program name.
     *
     * @return Unique pointer to the process object, or nullptr if the arguments
     *         don't match a supported usage.
     *
     * @throws omen::error If the PID is invalid, or launching or attaching fails.
     *
     * @see omen::process::launch()
     * @see omen::process::attach()
     */
    std::unique_ptr<omen::process> open_target(const std::vector<std::string>& args)
    {
        if (args.size() == 2 && args[0] == "-p") {
            return omen::process::attach(parse_pid(args[1]));
        }

        if (args.size() == 1 && !is_prefix("-", args[0])) {
            return omen::process::launch(args[0]);
        }

        return nullptr;
    }


    /**
     * @brief Determines whether a stop is caused by a signal that programs receive
     *        in normal use.
     *
     * @param[in] reason Decoded process event.
     *
     * @return true if the target should be resumed without returning to the prompt,
     *         false otherwise.
     */
    bool is_routine_stop(const omen::stop_reason& reason)
    {
        if (reason.reason != omen::process_state::stopped)
            return false;

        return reason.info == SIGCHLD || reason.info == SIGWINCH || reason.info == SIGURG;
    }


    /**
     * @brief Runs a command entered at the prompt.
     *
     * @details Commands can be shortened to any prefix, such as `c` for `continue`.
     *          Blank lines are ignored.
     *
     * @param[in,out] process Process being debugged.
     * @param[in] line Command and its arguments, separated by spaces.
     *
     * @throws omen::error If the command fails.
     */
    void handle_command(std::unique_ptr<omen::process>& process, std::string_view line)
    {
        auto args = split(line, ' ');
        if (args.empty())
            return;

        auto command = args[0];

        if (is_prefix(command, "continue")) {
            // The terminal already sends SIGINT to targets in OMEN's process group.
            shares_terminal = getpgid(process->pid()) == getpgrp();
            running_pid = process->pid();

            process->resume();
            auto reason = process->wait_on_signal();

            // Deliver routine signals and resume, instead of returning to the prompt.
            while (is_routine_stop(reason)) {
                process->resume();
                reason = process->wait_on_signal();
            }

            running_pid = 0;

            print_stop_reason(*process, reason);
        } else {
            std::cerr << "Unknown command\n";
        }
    }


    /**
     * @brief Reads and runs commands until the user quits with Ctrl+D.
     *
     * @details An empty line repeats the last command. If a command fails, its error
     *          is printed and the session continues.
     *
     * @param[in,out] process Process being debugged.
     */
    void main_loop(std::unique_ptr<omen::process>& process)
    {
        while (true) {
            interrupted = 0;
            running_pid = 0;
            char* line = readline("omen> ");

            if (line == nullptr) {
                if (interrupted) { // Ctrl+C: shows a new prompt.
                    std::cout << std::endl;
                    continue;
                }
                break; // Ctrl+D: quit.
            }

            std::string line_str;

            if (line == std::string_view("")) {
                free(line);
                if (history_length > 0) {
                    line_str = history_list()[history_length - 1]->line;
                }
            } else {
                line_str = line;
                add_history(line);
                free(line);
            }

            if (!line_str.empty()) {
                try {
                    handle_command(process, line_str);

                } catch (const omen::error& err) {
                    std::cout << err.what() << '\n';
                }
            }
        }
    }
}


int main(int argc, char **argv) 
{
    const std::vector<std::string> args(argv + 1, argv + argc);

    if (args.size() == 1 && (args[0] == "-h" || args[0] == "--help")) {
        print_usage(std::cout);
        return EXIT_SUCCESS;
    }

    try {
        auto process = open_target(args);

        if (process == nullptr) {
            print_usage(std::cerr);
            return EXIT_FAILURE;
        }

        struct sigaction action {};
        action.sa_handler = handle_sigint;
        action.sa_flags = SA_RESTART; // Without this, Ctrl+C makes waitpid() fail with EINTR.
        sigaction(SIGINT, &action, nullptr);

        main_loop(process);

    } catch (const omen::error& err) {
        std::cerr << err.what() << '\n';
        return EXIT_FAILURE;
    }
}
