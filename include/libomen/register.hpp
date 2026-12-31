/**
 * @file register.hpp
 *
 * @brief Defines the names of the x86-64 registers and where
 *        to find their values.
 *
 * Declares register_info (a register's name and its field in 
 * `user_regs_struct`), and registers, the table of all 27 registers.
 */

#ifndef OMEN_REGISTER_HPP
#define OMEN_REGISTER_HPP

#include <iterator>
#include <string_view>
#include <sys/user.h>

namespace omen {

    /**
     * @brief Describes a single register.
     *
     * Pairs a register's name with its field in `user_regs_struct`.
     * It doesn't hold the register's value, which comes from a
     * snapshot of the target process.
     *
     * @see omen::process::get_registers()
     */
    struct register_info {
        std::string_view reg_name; ///< The name of the register to display.
        unsigned long long user_regs_struct::*field; ///< Which field of `user_regs_struct` it refers to.
    };


    /**
     * @brief All registers stored in `user_regs_struct`.
     *
     * @note `rflags` uses the `eflags` field, which is Linux's name for it.
     */
    inline constexpr register_info registers[] = {

        // General-purpose registers.
        {"rax", &user_regs_struct::rax},
        {"rdi", &user_regs_struct::rdi},
        {"rsi", &user_regs_struct::rsi},
        {"rdx", &user_regs_struct::rdx},
        {"rcx", &user_regs_struct::rcx},
        {"r8", &user_regs_struct::r8},
        {"r9", &user_regs_struct::r9},
        {"r10", &user_regs_struct::r10},
        {"r11", &user_regs_struct::r11},
        {"r12", &user_regs_struct::r12},
        {"r13", &user_regs_struct::r13},
        {"r14", &user_regs_struct::r14},
        {"r15", &user_regs_struct::r15},
        {"rbx", &user_regs_struct::rbx},
        {"rbp", &user_regs_struct::rbp}, // Base pointer register.
        {"rsp", &user_regs_struct::rsp}, // Stack pointer register.

        // Instruction pointer and flags.
        {"rip", &user_regs_struct::rip}, // Instruction pointer register.
        {"rflags", &user_regs_struct::eflags}, // CPU flags register.
        
        // Segment registers.
        {"cs", &user_regs_struct::cs}, // Code segment register.
        {"ds", &user_regs_struct::ds}, // Data segment register.
        {"ss", &user_regs_struct::ss}, // Stack segment register.
        {"es", &user_regs_struct::es}, // Extra segment register.
        {"fs", &user_regs_struct::fs}, // General-purpose segment register.
        {"fs_base", &user_regs_struct::fs_base}, // Base address for `fs` register.
        {"gs", &user_regs_struct::gs}, // General-purpose segment register.
        {"gs_base", &user_regs_struct::gs_base}, // Base address for `gs` register.
        
        // Syscall number, saved by Linux before `rax` is overwritten with the result.
        {"orig_rax", &user_regs_struct::orig_rax},
    };

    static_assert(std::size(registers) == 27);
}


#endif
