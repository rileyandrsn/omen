/**
 * @file omen.cpp
 *
 * @brief Command-line interface for the OMEN debugger.
 */


#include "commands.hpp"
#include "interrupt.hpp"

#include <libomen/process.hpp>
#include <libomen/error.hpp>

#include <charconv>
#include <csignal>
#include <cstdlib>
#include <editline/readline.h>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <system_error>
#include <vector>


namespace {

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
     * @brief Reads and runs commands until the user quits with `quit` or Ctrl+D.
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
                    if (!handle_command(process, line_str))
                        break;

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
