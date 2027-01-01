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
#include <charconv>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/user.h>
#include <system_error>
#include <unistd.h>
#include <vector>


namespace {

    /**
     * @brief The first word of a command, split into its name and format.
     *
     * Both parts refer to the original text, so they can't outlive it.
     */
    struct command_word {
        std::string_view name; ///< Name of the command, such as `p` in `p/x`.
        std::string_view format; ///< Text after the `/`, or empty if there is none.
    };


    /**
     * @brief A value that the user typed or named in a command.
     */
    struct value {
        std::uint64_t bits; ///< The value itself. Bits above its width are 0.
        unsigned int width; ///< Width of the value in bits.
    };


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
     * @brief Turns text typed by the user into the value it stands for.
     *
     * @details Accepts a register, such as `$rax`, or a whole number. As in GDB,
     *          numbers are decimal unless they start with `0x` (hexadecimal) or
     *          `0` (octal), and are 32 bits wide unless they need 64.
     *
     * @param[in] regs Snapshot of the general-purpose registers.
     * @param[in] text Text to evaluate.
     *
     * @return The value and its width.
     * @retval std::nullopt The text isn't a known register or a valid number.
     */
    std::optional<value> evaluate(const user_regs_struct& regs, std::string_view text)
    {
        if (text.empty())
            return std::nullopt;

        if (text.front() == '$') {
            text.remove_prefix(1);

            if (const auto* info = omen::find_register(text))
                return value{omen::read_register(regs, *info), info->bits};

            return std::nullopt;
        }

        const bool negative = text.front() == '-';
        if (negative)
            text.remove_prefix(1);

        int base = 10;
        if (is_prefix("0x", text) || is_prefix("0X", text)) {
            base = 16;
            text.remove_prefix(2); // std::from_chars() doesn't accept the `0x`.
        } else if (is_prefix("0", text)) {
            base = 8;
        }

        std::uint64_t number = 0;
        const char* end = text.data() + text.size();
        const auto [parsed_to, status] = std::from_chars(text.data(), end, number, base);

        // The whole text must be a number, so that "12abc" isn't read as 12.
        if (status != std::errc{} || parsed_to != end)
            return std::nullopt;

        const unsigned int width = number <= std::numeric_limits<std::int32_t>::max() ? 32 : 64;

        if (negative)
            number = 0 - number;

        if (width == 32)
            number &= 0xffffffff; // Negating also sets the upper 32 bits.

        return value{number, width};
    }


    /**
     * @brief Widens a value to 64 bits, keeping its sign.
     *
     * @param[in] val Value to widen.
     *
     * @return The value as a signed number, such as -1 for an 8-bit `0xff`.
     */
    std::int64_t sign_extend(const value& val)
    {
        // Move the value's sign bit to bit 63, then shift back to copy it down.
        const auto unused_bits = 64 - val.width;
        return static_cast<std::int64_t>(val.bits << unused_bits) >> unused_bits;
    }


    /**
     * @brief Turns a value into text, as GDB's `print` does.
     *
     * @param[in] val Value to format.
     * @param[in] format `x` for hexadecimal, `d` for signed decimal, or `u` for
     *                   unsigned decimal. Signed decimal if empty.
     *
     * @return Text of the value.
     * @retval std::nullopt The format isn't supported.
     */
    std::optional<std::string> format_value(const value& val, std::string_view format)
    {
        if (format.empty() || format == "d")
            return std::to_string(sign_extend(val));

        if (format == "u")
            return std::to_string(val.bits);

        if (format == "x") {
            std::ostringstream out;
            out << "0x" << std::hex << val.bits;
            return out.str();
        }

        return std::nullopt;
    }


    /**
     * @brief Splits the first word of a command into its name and format.
     *
     * @param[in] word Word to split, such as `p/x`.
     *
     * @return Name and format. The name is empty if nothing comes before the `/`.
     */
    command_word parse_command_word(std::string_view word)
    {
        command_word cmd_word;
        cmd_word.name = word;
        
        auto idx_of_delimiter = word.find('/');

        if (idx_of_delimiter != std::string_view::npos) {
            cmd_word.name = word.substr(0, idx_of_delimiter);
            cmd_word.format = word.substr(idx_of_delimiter+1);
        }

        return cmd_word;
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
     * @brief Handles `print`, which prints the value of a register or number.
     *
     * @param[in] process Process being debugged.
     * @param[in] format Format to print the value in, or empty for the default.
     * @param[in] args Words of the whole command. The value is the second.
     *
     * @throws omen::error If the registers can't be read.
     *
     * @see evaluate()
     * @see format_value()
     */
    void handle_print(const omen::process& process, const std::string_view format, const std::vector<std::string>& args)
    {
        if (args.size() < 2) {
            std::cerr << "Usage: print[/FORMAT] VALUE\n";
            return;
        }

        const auto val = evaluate(process.get_registers(), args[1]);

        if (!val) {
            std::cerr << "Invalid value: " << args[1] << '\n';
            return;
        }

        const auto text = format_value(*val, format);

        if (!text) {
            std::cerr << "Undefined output format \"" << format << "\"\n";
            return;
        }

        std::cout << *text << '\n';
    }


    /**
     * @brief Handles `set`, which changes the value of a register.
     *
     * @details Spaces around the `=` are optional. The new value can be a number
     *          or another register.
     *
     * @param[in,out] process Process being debugged.
     * @param[in] line The whole command, such as `set $rax = 5`.
     *
     * @throws omen::error If the registers can't be read or written.
     *
     * @see evaluate()
     */
    void handle_set(omen::process& process, const std::string_view line)
    {
        constexpr auto usage = "Usage: set $REGISTER = VALUE\n";
        const auto idx_of_equals = line.find('=');

        if (idx_of_equals == std::string_view::npos) {
            std::cerr << usage;
            return;
        }

        const auto left = split(line.substr(0, idx_of_equals), ' '); // "set" and the register.
        const auto right = split(line.substr(idx_of_equals + 1), ' '); // The new value.

        if (left.size() != 2 || right.size() != 1 || left[1].front() != '$') {
            std::cerr << usage;
            return;
        }

        const auto* info = omen::find_register(left[1].substr(1)); // Skip the `$`.

        if (info == nullptr) {
            std::cerr << "Invalid register: " << left[1] << '\n';
            return;
        }

        auto regs = process.get_registers();
        const auto val = evaluate(regs, right[0]);

        if (!val) {
            std::cerr << "Invalid value: " << right[0] << '\n';
            return;
        }

        // Without this, setting a 64-bit register to -1 would only fill its lower half.
        const auto new_value = static_cast<std::uint64_t>(sign_extend(*val));

        omen::write_register(regs, *info, new_value);
        process.set_registers(regs);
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

    const auto command = parse_command_word(args[0]);
    
    if (command.name.empty()) {
        std::cerr << "Unknown command\n";

    } else if (is_prefix(command.name, "quit")) {
        return false;

    } else if (is_prefix(command.name, "continue")) {
        continue_process(*process);

    } else if (is_prefix(command.name, "info")) {
        handle_info(*process, args);

    } else if (is_prefix(command.name, "print")) {
        handle_print(*process, command.format, args);

    } else if (is_prefix(command.name, "set")) {
        handle_set(*process, line);

    } else {
        std::cerr << "Unknown command\n";
    }

    return true;
}
