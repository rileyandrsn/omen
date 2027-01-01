/**
 * @file register.hpp
 *
 * @brief Defines the names of the x86-64 registers and where
 *        to find their values.
 *
 * Declares register_info and fp_register_info, which describe where a
 * register's value is stored, and the registers and fp_registers tables,
 * which list every register OMEN can read.
 */

#ifndef OMEN_REGISTER_HPP
#define OMEN_REGISTER_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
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
     * @brief Describes a single floating-point register.
     *
     * Pairs a register's name with its offset in `user_fpregs_struct`, and
     * the width of the register in bits.
     *
     * @see omen::process::get_fp_registers()
     */
    struct fp_register_info {
        std::string_view reg_name; ///< The name of the register to display.
        std::size_t byte_offset; ///< Bytes from the start of `user_fpregs_struct`.
        unsigned int bits; ///< Width of the register in bits.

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
        {"r8l", &user_regs_struct::r8, 8, 0}, // Alias for `r8b`.

        {"r9", &user_regs_struct::r9, 64, 0},
        {"r9d", &user_regs_struct::r9, 32, 0},
        {"r9w", &user_regs_struct::r9, 16, 0},
        {"r9b", &user_regs_struct::r9, 8, 0},
        {"r9l", &user_regs_struct::r9, 8, 0}, // Alias for `r9b`.

        {"r10", &user_regs_struct::r10, 64, 0},
        {"r10d", &user_regs_struct::r10, 32, 0},
        {"r10w", &user_regs_struct::r10, 16, 0},
        {"r10b", &user_regs_struct::r10, 8, 0},
        {"r10l", &user_regs_struct::r10, 8, 0}, // Alias for `r10b`.

        {"r11", &user_regs_struct::r11, 64, 0},
        {"r11d", &user_regs_struct::r11, 32, 0},
        {"r11w", &user_regs_struct::r11, 16, 0},
        {"r11b", &user_regs_struct::r11, 8, 0},
        {"r11l", &user_regs_struct::r11, 8, 0}, // Alias for `r11b`.

        {"r12", &user_regs_struct::r12, 64, 0},
        {"r12d", &user_regs_struct::r12, 32, 0},
        {"r12w", &user_regs_struct::r12, 16, 0},
        {"r12b", &user_regs_struct::r12, 8, 0},
        {"r12l", &user_regs_struct::r12, 8, 0}, // Alias for `r12b`.

        {"r13", &user_regs_struct::r13, 64, 0},
        {"r13d", &user_regs_struct::r13, 32, 0},
        {"r13w", &user_regs_struct::r13, 16, 0},
        {"r13b", &user_regs_struct::r13, 8, 0},
        {"r13l", &user_regs_struct::r13, 8, 0}, // Alias for `r13b`.

        {"r14", &user_regs_struct::r14, 64, 0},
        {"r14d", &user_regs_struct::r14, 32, 0},
        {"r14w", &user_regs_struct::r14, 16, 0},
        {"r14b", &user_regs_struct::r14, 8, 0},
        {"r14l", &user_regs_struct::r14, 8, 0}, // Alias for `r14b`.

        {"r15", &user_regs_struct::r15, 64, 0},
        {"r15d", &user_regs_struct::r15, 32, 0},
        {"r15w", &user_regs_struct::r15, 16, 0},
        {"r15b", &user_regs_struct::r15, 8, 0},
        {"r15l", &user_regs_struct::r15, 8, 0}, // Alias for `r15b`.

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
        {"sp", &user_regs_struct::rsp, 64, 0}, // Alias for `rsp`, as in GDB.
        {"spl", &user_regs_struct::rsp, 8, 0},

        // Instruction pointer and flags.
        {"rip", &user_regs_struct::rip, 64, 0}, // Instruction pointer register.
        {"eip", &user_regs_struct::rip, 32, 0},
        {"ip", &user_regs_struct::rip, 16, 0},
        {"pc", &user_regs_struct::rip, 64, 0}, // Alias for `rip` register.

        {"rflags", &user_regs_struct::eflags, 64, 0}, // CPU flags register.
        {"eflags", &user_regs_struct::eflags, 32, 0},
        {"ps", &user_regs_struct::eflags, 32, 0}, // Alias for `eflags`.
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

    static_assert(std::size(registers) == 93);


    /**
     * @brief Floating-point and vector registers stored in `user_fpregs_struct`.
     *
     * @note Each `st` register is 80 bits wide, but is stored in a 16-byte slot.
     *       `fcw`, `fsw`, `fip`, and `fdp` use the `cwd`, `swd`, `rip`, and `rdp`
     *       fields, which are Linux's names for them.
     */
    inline constexpr fp_register_info fp_registers[] = {

        // ST0-ST7: eight 80-bit x87 registers.
        {"st0", offsetof(user_fpregs_struct, st_space) + 16 * 0, 80},
        {"st1", offsetof(user_fpregs_struct, st_space) + 16 * 1, 80},
        {"st2", offsetof(user_fpregs_struct, st_space) + 16 * 2, 80},
        {"st3", offsetof(user_fpregs_struct, st_space) + 16 * 3, 80},
        {"st4", offsetof(user_fpregs_struct, st_space) + 16 * 4, 80},
        {"st5", offsetof(user_fpregs_struct, st_space) + 16 * 5, 80},
        {"st6", offsetof(user_fpregs_struct, st_space) + 16 * 6, 80},
        {"st7", offsetof(user_fpregs_struct, st_space) + 16 * 7, 80},

        // XMM0-XMM15: sixteen 128-bit SSE registers.
        {"xmm0", offsetof(user_fpregs_struct, xmm_space) + 16 * 0, 128},
        {"xmm1", offsetof(user_fpregs_struct, xmm_space) + 16 * 1, 128},
        {"xmm2", offsetof(user_fpregs_struct, xmm_space) + 16 * 2, 128},
        {"xmm3", offsetof(user_fpregs_struct, xmm_space) + 16 * 3, 128},
        {"xmm4", offsetof(user_fpregs_struct, xmm_space) + 16 * 4, 128},
        {"xmm5", offsetof(user_fpregs_struct, xmm_space) + 16 * 5, 128},
        {"xmm6", offsetof(user_fpregs_struct, xmm_space) + 16 * 6, 128},
        {"xmm7", offsetof(user_fpregs_struct, xmm_space) + 16 * 7, 128},
        {"xmm8", offsetof(user_fpregs_struct, xmm_space) + 16 * 8, 128},
        {"xmm9", offsetof(user_fpregs_struct, xmm_space) + 16 * 9, 128},
        {"xmm10", offsetof(user_fpregs_struct, xmm_space) + 16 * 10, 128},
        {"xmm11", offsetof(user_fpregs_struct, xmm_space) + 16 * 11, 128},
        {"xmm12", offsetof(user_fpregs_struct, xmm_space) + 16 * 12, 128},
        {"xmm13", offsetof(user_fpregs_struct, xmm_space) + 16 * 13, 128},
        {"xmm14", offsetof(user_fpregs_struct, xmm_space) + 16 * 14, 128},
        {"xmm15", offsetof(user_fpregs_struct, xmm_space) + 16 * 15, 128},

        // SSE control and status register.
        {"mxcsr", offsetof(user_fpregs_struct, mxcsr), 32},

        // x87 control and status registers.
        {"fcw", offsetof(user_fpregs_struct, cwd), 16}, // Control word.
        {"fctrl", offsetof(user_fpregs_struct, cwd), 16}, // Alias for `fcw`.

        {"fsw", offsetof(user_fpregs_struct, swd), 16}, // Status word.
        {"fstat", offsetof(user_fpregs_struct, swd), 16}, // Alias for `fsw`.

        {"ftw", offsetof(user_fpregs_struct, ftw), 16}, // Tag word, one bit per register in use.
        {"fop", offsetof(user_fpregs_struct, fop), 16}, // Opcode of the last x87 instruction.

        {"fip", offsetof(user_fpregs_struct, rip), 64}, // Address of the last x87 instruction.
        {"fioff", offsetof(user_fpregs_struct, rip), 32}, // Low half of `fip`.
        {"fiseg", offsetof(user_fpregs_struct, rip) + 4, 32}, // High half of `fip`.

        {"fdp", offsetof(user_fpregs_struct, rdp), 64}, // Address of its memory operand.
        {"fooff", offsetof(user_fpregs_struct, rdp), 32}, // Low half of `fdp`.
        {"foseg", offsetof(user_fpregs_struct, rdp) + 4, 32}, // High half of `fdp`.
    };

    static_assert(std::size(fp_registers) == 37);


    /**
     * @brief Names a set of registers that are displayed together.
     *
     * Holds only the names of its members, because they can come from both
     * the `registers` and `fp_registers` tables.
     */
    struct register_group {
        std::string_view group_name; ///< Name of the group, such as "general".
        const std::string_view* members; ///< First name in the group's list.
        std::size_t member_count; ///< Number of names in the list.
    };


    /**
     * @brief Names of the registers in the `general` group, in GDB's order.
     *
     * @note GDB also includes `k0`-`k7`, which OMEN can't read yet.
     */
    inline constexpr std::string_view general_register_group[] = {
        "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp",
        "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
        "rip", "eflags", "cs", "ss", "ds", "es", "fs", "gs",
        "fs_base", "gs_base",
    };

    static_assert(std::size(general_register_group) == 26);


    /**
     * @brief Names of the registers in the `float` group, in GDB's order.
     *
     * @note GDB also includes `ftag`, which OMEN doesn't support yet.
     */
    inline constexpr std::string_view float_register_group[] = {
        "st0", "st1", "st2", "st3", "st4", "st5", "st6", "st7",
        "fctrl", "fstat", "fiseg", "fioff", "foseg", "fooff", "fop",
    };

    static_assert(std::size(float_register_group) == 15);


    /**
     * @brief Names of the registers in the `system` group.
     */
    inline constexpr std::string_view system_register_group[] = {
        "orig_rax",
    };

    static_assert(std::size(system_register_group) == 1);


    /**
     * @brief Names of the registers in the `vector` and `sse` groups, in GDB's order.
     *
     * @note On CPUs with AVX, GDB's `vector` group has the wider `ymm` or `zmm`
     *       registers instead of `xmm`. OMEN can't read those yet.
     */
    inline constexpr std::string_view vector_register_group[] = {
        "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
        "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15",
        "mxcsr",
    };

    static_assert(std::size(vector_register_group) == 17);


    /**
     * @brief Names of the registers in the `all` group, in GDB's order.
     *
     * @details Contains the `general`, `float`, and `vector` groups, but not
     *          `system`. GDB puts `fs_base` and `gs_base` last.
     */
    inline constexpr std::string_view all_register_group[] = {
        "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", "rsp",
        "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
        "rip", "eflags", "cs", "ss", "ds", "es", "fs", "gs",

        "st0", "st1", "st2", "st3", "st4", "st5", "st6", "st7",
        "fctrl", "fstat", "fiseg", "fioff", "foseg", "fooff", "fop",

        "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
        "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15",
        "mxcsr",

        "fs_base", "gs_base",
    };

    static_assert(std::size(all_register_group)
        == std::size(general_register_group)
         + std::size(float_register_group)
         + std::size(vector_register_group));


    /**
     * @brief Every register group OMEN can display, with GDB's names.
     */
    inline constexpr register_group register_groups[] = {
        {"general", general_register_group, std::size(general_register_group)},
        {"float", float_register_group, std::size(float_register_group)},
        {"system", system_register_group, std::size(system_register_group)},
        {"vector", vector_register_group, std::size(vector_register_group)},
        {"all", all_register_group, std::size(all_register_group)},
        {"sse", vector_register_group, std::size(vector_register_group)}, // Same registers as `vector`.
    };

    static_assert(std::size(register_groups) == 6);


    /**
     * @brief Finds a register in the `registers` table by name.
     *
     * @param[in] name Name of the register, such as "rax". Case-sensitive.
     *
     * @return Pointer to the register's entry in the table.
     * @retval nullptr No register has that name.
     * 
     * @note Floating-point registers are in `fp_registers`, which this doesn't search.
     */
    const register_info* find_register(std::string_view name);


    /**
     * @brief Finds a register in the `fp_registers` table by name.
     *
     * @param[in] name Name of the register, such as "xmm0". Case-sensitive.
     *
     * @return Pointer to the register's entry in the table.
     * @retval nullptr No register has that name.
     * 
     * @note General-purpose registers are in `registers`, which this doesn't search.
     */
    const fp_register_info* find_fp_register(std::string_view name);


    /**
     * @brief Finds a register group in the `register_groups` table by name.
     *
     * @param[in] name Name of the register group, such as "general". Case-sensitive.
     *
     * @return Pointer to the register group's entry in the table.
     * @retval nullptr No register group has that name.
     *
     * @note Register groups use GDB-style naming, such as "float".
     */
    const register_group* find_register_group(std::string_view name);


    /**
     * @brief Reads a register's value from a snapshot.
     *
     * @param[in] regs Snapshot of the general-purpose registers.
     * @param[in] info The register's entry in the `registers` table.
     *
     * @return Value held by the register.
     */
    std::uint64_t read_register(const user_regs_struct& regs, const register_info& info);
   

    /**
     * @brief Reads a floating-point register's value from a snapshot.
     *
     * @param[in] fpregs Snapshot of the floating-point registers.
     * @param[in] fpinfo The register's entry in the `fp_registers` table.
     *
     * @return The register's raw bytes, lowest byte first. Unused bytes are 0.
     */
    std::array<std::byte, 16> read_fp_register(const user_fpregs_struct& fpregs, const fp_register_info& fpinfo);


    /**
     * @brief Writes a register's value to a snapshot.
     *
     * @param[in,out] regs Snapshot of the general-purpose registers.
     * @param[in] info The register's entry in the `registers` table.
     * @param[in] value The value the register should be set to. Bits that
     *                  don't fit in the register are ignored.
     *
     * @note Only changes the snapshot. Use omen::process::set_registers() to
     *       send it to the process.
     *
     * @see omen::process::set_registers()
     */
    void write_register(user_regs_struct& regs, const register_info& info, std::uint64_t value);
    

    /**
     * @brief Writes a floating-point register's value to a snapshot.
     *
     * @param[in,out] fpregs Snapshot of the floating-point registers.
     * @param[in] fpinfo The register's entry in the `fp_registers` table.
     * @param[in] value The value the register should be set to. Bits that
     *                  don't fit in the register are ignored.
     *
     * @note Only changes the snapshot. Use omen::process::set_fp_registers() to
     *       send it to the process.
     *
     * @see omen::process::set_fp_registers()
     */
    void write_fp_register(user_fpregs_struct& fpregs, const fp_register_info& fpinfo, const std::array<std::byte, 16>& value);


    /**
     * @brief Formats a register's name and value as GDB's `info registers` does.
     *
     * @details Shows the value in hexadecimal, then as a signed decimal.
     *          `rip`, `rsp`, and `rbp` hold addresses, so they repeat the
     *          hexadecimal value instead. `eflags` lists the flags that are set.
     *
     * @param[in] regs Snapshot of the general-purpose registers.
     * @param[in] info The register's entry in the `registers` table.
     *
     * @return One line of text, without a newline.
     */
    std::string format_register(const user_regs_struct& regs, const register_info& info);


    /**
     * @brief Formats a floating-point register's name and value as GDB's
     *        `info registers` does.
     *
     * @details Shows `st` registers as a decimal number and their raw bits,
     *          `xmm` registers as every type of element they can hold, and
     *          `mxcsr` as the flags that are set. The others are shown in
     *          hexadecimal, then decimal.
     *
     * @param[in] fpregs Snapshot of the floating-point registers.
     * @param[in] info The register's entry in the `fp_registers` table.
     *
     * @return One line of text, without a newline.
     */
    std::string format_fp_register(const user_fpregs_struct& fpregs, const fp_register_info& info);
}


#endif
