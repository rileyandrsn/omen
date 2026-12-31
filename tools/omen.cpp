/**
 * @file omen.cpp
 *
 * @brief Command-line interface for the OMEN debugger.
 */



#include <libomen/process.hpp>
#include <libomen/error.hpp>

#include <algorithm>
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
#include <vector>
#include <cstring>


namespace {

    std::string signal_name(int signal) {
        const char* name = sigabbrev_np(signal);
        return name != nullptr ? name : std::to_string(signal);
    }
    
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


    std::unique_ptr<omen::process> attach(int argc, char** argv)
    {
        if (argc == 3 && argv[1] == std::string_view("-p")) {
            pid_t pid = std::atoi(argv[2]);
            return omen::process::attach(pid);
        
        } else {
            const char* program_path = argv[1];
            return omen::process::launch(program_path);
        }
    }


    std::vector<std::string> split(std::string_view str, char delimiter) 
    {
        std::vector<std::string> out{};
        std::stringstream ss {std::string{str}};
        std::string item;

        while (std::getline(ss, item, delimiter)) {
            if (!item.empty()) // skip empty pieces
                out.push_back(item);
        }

        return out;
    }


    bool is_prefix(std::string_view str, std::string_view of) 
    {
        if (str.size() > of.size())
            return false;
        return std::equal(str.begin(), str.end(), of.begin());
    }


    void handle_command(std::unique_ptr<omen::process>& process, std::string_view line)
    {
        auto args = split(line, ' ');
        if (args.empty())
            return;

        auto command = args[0];

        if (is_prefix(command, "continue")) {
            process->resume();
            auto reason = process->wait_on_signal();
            print_stop_reason(*process, reason);
        } else {
            std::cerr << "Unknown command\n";
        }
    }


    void main_loop(std::unique_ptr<omen::process>& process)
    {
        char* line = nullptr;
        while ((line = readline("omen> ")) != nullptr) {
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
    if (argc == 1) {
        std::cerr << "No arguments given\n";
        return -1;
    }

    try {
        auto process = attach(argc, argv);
        main_loop(process);

    } catch (const omen::error& err) {
        std::cout << err.what() << '\n';
    }
}
