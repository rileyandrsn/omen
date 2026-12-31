/**
 * @file register.hpp
 *
 * @brief Defines the names of the x86-64 registers and where
 *        to find their values.
 *
 * Declares register_info (a register's name, its field in
 * `user_regs_struct`, and which bits of that field it covers), and
 * registers, the table of all 27 registers and their 52 subregisters.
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
     * Pairs a register's name with its field in `user_regs_struct`, and
     * the bits of that field it covers. A subregister, such as `eax`, uses
     * the same field as the full register it belongs to.
     *
     * It doesn't hold the register's value, which comes from a
     * snapshot of the target process.
     *
     * @see omen::process::get_registers()
     */
    struct register_info {
        std::string_view reg_name; ///< The name of the register to display.
        unsigned long long user_regs_struct::*field; ///< Which field of `user_regs_struct` it refers to.
        unsigned int bits; ///< Width of the register in bits.
        unsigned int shift; ///< Position of its lowest bit within the field.
    };


    /**
     * @brief All registers stored in `user_regs_struct` and their subregisters.
     *
     * @note `rflags` uses the `eflags` field, which is Linux's name for it.
     *       `orig_rax` isn't a hardware register. Linux uses it to save the
     *       system call number.
     */
    inline constexpr register_info registers[] = {

        // General-purpose registers and their subregisters.
        {"rax", &user_regs_struct::rax, 64, 0},
        {"eax", &user_regs_struct::rax, 32, 0},
        {"ax", &user_regs_struct::rax, 16, 0},
        {"ah", &user_regs_struct::rax, 8, 8},
        {"al", &user_regs_struct::rax, 8, 0},

        {"rdi", &user_regs_struct::rdi, 64, 0},
        {"edi", &user_regs_struct::rdi, 32, 0},
        {"di", &user_regs_struct::rdi, 16, 0},
        {"dil", &user_regs_struct::rdi, 8, 0},

        {"rsi", &user_regs_struct::rsi, 64, 0},
        {"esi", &user_regs_struct::rsi, 32, 0},
        {"si", &user_regs_struct::rsi, 16, 0},
        {"sil", &user_regs_struct::rsi, 8, 0},

        {"rdx", &user_regs_struct::rdx, 64, 0},
        {"edx", &user_regs_struct::rdx, 32, 0},
        {"dx", &user_regs_struct::rdx, 16, 0},
        {"dh", &user_regs_struct::rdx, 8, 8},
        {"dl", &user_regs_struct::rdx, 8, 0},

        {"rcx", &user_regs_struct::rcx, 64, 0},
        {"ecx", &user_regs_struct::rcx, 32, 0},
        {"cx", &user_regs_struct::rcx, 16, 0},
        {"ch", &user_regs_struct::rcx, 8, 8},
        {"cl", &user_regs_struct::rcx, 8, 0},

        {"r8", &user_regs_struct::r8, 64, 0},
        {"r8d", &user_regs_struct::r8, 32, 0},
        {"r8w", &user_regs_struct::r8, 16, 0},
        {"r8b", &user_regs_struct::r8, 8, 0},

        {"r9", &user_regs_struct::r9, 64, 0},
        {"r9d", &user_regs_struct::r9, 32, 0},
        {"r9w", &user_regs_struct::r9, 16, 0},
        {"r9b", &user_regs_struct::r9, 8, 0},

        {"r10", &user_regs_struct::r10, 64, 0},
        {"r10d", &user_regs_struct::r10, 32, 0},
        {"r10w", &user_regs_struct::r10, 16, 0},
        {"r10b", &user_regs_struct::r10, 8, 0},

        {"r11", &user_regs_struct::r11, 64, 0},
        {"r11d", &user_regs_struct::r11, 32, 0},
        {"r11w", &user_regs_struct::r11, 16, 0},
        {"r11b", &user_regs_struct::r11, 8, 0},

        {"r12", &user_regs_struct::r12, 64, 0},
        {"r12d", &user_regs_struct::r12, 32, 0},
        {"r12w", &user_regs_struct::r12, 16, 0},
        {"r12b", &user_regs_struct::r12, 8, 0},

        {"r13", &user_regs_struct::r13, 64, 0},
        {"r13d", &user_regs_struct::r13, 32, 0},
        {"r13w", &user_regs_struct::r13, 16, 0},
        {"r13b", &user_regs_struct::r13, 8, 0},

        {"r14", &user_regs_struct::r14, 64, 0},
        {"r14d", &user_regs_struct::r14, 32, 0},
        {"r14w", &user_regs_struct::r14, 16, 0},
        {"r14b", &user_regs_struct::r14, 8, 0},

        {"r15", &user_regs_struct::r15, 64, 0},
        {"r15d", &user_regs_struct::r15, 32, 0},
        {"r15w", &user_regs_struct::r15, 16, 0},
        {"r15b", &user_regs_struct::r15, 8, 0},

        {"rbx", &user_regs_struct::rbx, 64, 0},
        {"ebx", &user_regs_struct::rbx, 32, 0},
        {"bx", &user_regs_struct::rbx, 16, 0},
        {"bh", &user_regs_struct::rbx, 8, 8},
        {"bl", &user_regs_struct::rbx, 8, 0},

        {"rbp", &user_regs_struct::rbp, 64, 0}, // Base pointer register.
        {"ebp", &user_regs_struct::rbp, 32, 0},
        {"bp", &user_regs_struct::rbp, 16, 0},
        {"bpl", &user_regs_struct::rbp, 8, 0},

        {"rsp", &user_regs_struct::rsp, 64, 0}, // Stack pointer register.
        {"esp", &user_regs_struct::rsp, 32, 0},
        {"sp", &user_regs_struct::rsp, 16, 0},
        {"spl", &user_regs_struct::rsp, 8, 0},

        // Instruction pointer and flags.
        {"rip", &user_regs_struct::rip, 64, 0}, // Instruction pointer register.
        {"eip", &user_regs_struct::rip, 32, 0},
        {"ip", &user_regs_struct::rip, 16, 0},
        {"pc", &user_regs_struct::rip, 64, 0}, // Alias for `rip` register.

        {"rflags", &user_regs_struct::eflags, 64, 0}, // CPU flags register.
        {"eflags", &user_regs_struct::eflags, 32, 0},
        {"flags", &user_regs_struct::eflags, 16, 0},

        // Segment registers.
        {"cs", &user_regs_struct::cs, 16, 0}, // Code segment register.
        {"ds", &user_regs_struct::ds, 16, 0}, // Data segment register.
        {"ss", &user_regs_struct::ss, 16, 0}, // Stack segment register.
        {"es", &user_regs_struct::es, 16, 0}, // Extra segment register.
        {"fs", &user_regs_struct::fs, 16, 0}, // General-purpose segment register.
        {"fs_base", &user_regs_struct::fs_base, 64, 0}, // Base address for `fs` register.
        {"gs", &user_regs_struct::gs, 16, 0}, // General-purpose segment register.
        {"gs_base", &user_regs_struct::gs_base, 64, 0}, // Base address for `gs` register.

        // Syscall number, saved by Linux before `rax` is overwritten with the result.
        {"orig_rax", &user_regs_struct::orig_rax, 64, 0},
    };

    static_assert(std::size(registers) == 84);
}


#endif
