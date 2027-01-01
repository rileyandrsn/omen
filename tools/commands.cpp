/**
 * @file commands.cpp
 *
 * @brief Implementation of the commands entered at the OMEN prompt.
 */


#include "commands.hpp"
#include "interrupt.hpp"

#include <libomen/process.hpp>
#include <libomen/register.hpp>

#include <algorithm>
#include <csignal>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>


namespace {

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
     * @brief Resumes the target, and waits until it stops or ends.
     *
     * @details Routine signals are delivered without returning to the prompt.
     *          Prints why the target stopped or ended.
     *
     * @param[in,out] process Process being debugged.
     *
     * @throws omen::error If the process can't be resumed or waited for.
     */
    void continue_process(omen::process& process)
    {
        // The terminal already sends SIGINT to targets in OMEN's process group.
        shares_terminal = getpgid(process.pid()) == getpgrp();
        running_pid = process.pid();

        process.resume();
        auto reason = process.wait_on_signal();

        // Deliver routine signals and resume, instead of returning to the prompt.
        while (is_routine_stop(reason)) {
            process.resume();
            reason = process.wait_on_signal();
        }

        running_pid = 0;
        print_stop_reason(process, reason);
    }


    /**
     * @brief Prints a register's name and value.
     *
     * @param[in] regs Snapshot of the general-purpose registers.
     * @param[in] fpregs Snapshot of the floating-point registers.
     * @param[in] name Name of the register, from either register table.
     *
     * @return true if the register was printed, false if no register has that name.
     */
    bool print_register(const user_regs_struct& regs, const user_fpregs_struct& fpregs, std::string_view name)
    {
        if (const auto* info = omen::find_register(name)) {
            std::cout << omen::format_register(regs, *info) << '\n';
            return true;
        }

        if (const auto* fpinfo = omen::find_fp_register(name)) {
            std::cout << omen::format_fp_register(fpregs, *fpinfo) << '\n';
            return true;
        }

        return false;
    }


    /**
     * @brief Prints the name and value of every register in a group.
     *
     * @param[in] regs Snapshot of the general-purpose registers.
     * @param[in] fpregs Snapshot of the floating-point registers.
     * @param[in] group The group's entry in the `register_groups` table.
     */
    void print_register_group(const user_regs_struct& regs, const user_fpregs_struct& fpregs, const omen::register_group& group)
    {
        for (std::size_t i = 0; i < group.member_count; ++i)
            print_register(regs, fpregs, group.members[i]);
    }


    /**
     * @brief Handles `info registers`, which prints registers and their values.
     *
     * @details Prints the `general` group if no names are given. Stops at the
     *          first name that isn't a register or a register group. Names may
     *          start with `$`, as in GDB.
     *
     * @param[in] process Process being debugged.
     * @param[in] args Words of the whole command. Names start at the third.
     *
     * @throws omen::error If the registers can't be read.
     */
    void handle_info_registers(const omen::process& process, const std::vector<std::string>& args)
    {
        const auto regs = process.get_registers();
        const auto fpregs = process.get_fp_registers();

        if (args.size() == 2) {
            print_register_group(regs, fpregs, *omen::find_register_group("general"));
            return;
        }

        for (std::size_t i = 2; i < args.size(); ++i) {
            std::string_view arg = args[i];

            if (arg.front() == '$') // split() never returns empty words.
                arg.remove_prefix(1);

            if (print_register(regs, fpregs, arg))
                continue;

            if (const auto* group = omen::find_register_group(arg)) {
                print_register_group(regs, fpregs, *group);
            } else {
                std::cerr << "Invalid register or register group: "
                          << arg << '\n';
                return;
            }
        }
    }


    /**
     * @brief Handles `info`, which passes the command on to its subcommand.
     *
     * @param[in] process Process being debugged.
     * @param[in] args Words of the whole command. The subcommand is the second.
     *
     * @throws omen::error If the subcommand fails.
     */
    void handle_info(const omen::process& process, const std::vector<std::string>& args)
    {
        if (args.size() < 2) {
            // print_info_help();
            return;
        }

        const auto& subcommand = args[1];

        if (is_prefix(subcommand, "registers")) {
            handle_info_registers(process, args);
        } else {
            std::cerr << "Undefined info command: \"" << subcommand << "\". Try \"help info\".\n";
        }
    }
}


bool is_prefix(std::string_view str, std::string_view of)
{
    if (str.size() > of.size())
        return false;

    return std::equal(str.begin(), str.end(), of.begin());
}


bool handle_command(std::unique_ptr<omen::process>& process, std::string_view line)
{
    auto args = split(line, ' ');
    if (args.empty())
        return true;

    const auto command = args[0];

    if (is_prefix(command, "quit")) {
        return false;

    } else if (is_prefix(command, "continue")) {
        continue_process(*process);

    } else if (is_prefix(command, "info")) {
        handle_info(*process, args);
    } else {
        std::cerr << "Unknown command\n";
    }

    return true;
}
