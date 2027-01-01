/**
 * @file register.cpp
 *
 * @brief Implementation of register lookup, reading, writing, and formatting.
 */


#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <libomen/register.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/user.h>


namespace {

    /**
     * @brief A named bit of a flags register.
     */
    struct flag_info {
        unsigned int bit; ///< Position of the flag within the register.
        std::string_view name; ///< Name to display when the flag is set.
    };


    constexpr flag_info eflags_flags[] = {
        {0, "CF"}, {2, "PF"}, {4, "AF"}, {6, "ZF"}, {7, "SF"}, {8, "TF"},
        {9, "IF"}, {10, "DF"}, {11, "OF"}, {14, "NT"}, {16, "RF"}, {17, "VM"},
        {18, "AC"}, {19, "VIF"}, {20, "VIP"}, {21, "ID"},
    };


    constexpr flag_info mxcsr_flags[] = {
        {0, "IE"}, {1, "DE"}, {2, "ZE"}, {3, "OE"}, {4, "UE"}, {5, "PE"},
        {6, "DAZ"}, {7, "IM"}, {8, "DM"}, {9, "ZM"}, {10, "OM"}, {11, "UM"},
        {12, "PM"}, {15, "FZ"},
    };


    /**
     * @brief Formats a value in hexadecimal.
     *
     * @param[in] value Value to format.
     * @param[in] digits Minimum number of digits, padded with zeros.
     *
     * @return Value with a `0x` prefix.
     */
    std::string to_hex(std::uint64_t value, int digits = 1)
    {
        std::ostringstream out;
        out << "0x" << std::hex << std::setfill('0') << std::setw(digits) << value;
        return out.str();
    }


    /**
     * @brief Formats a 128-bit value in hexadecimal.
     *
     * @param[in] high Upper 64 bits.
     * @param[in] low Lower 64 bits.
     *
     * @return Value with a `0x` prefix, without leading zeros.
     */
    std::string to_hex128(std::uint64_t high, std::uint64_t low)
    {
        if (high == 0)
            return to_hex(low);

        return to_hex(high) + to_hex(low, 16).substr(2); // Drop the second `0x`.
    }


    /**
     * @brief Lines up a register's name and two forms of its value in columns.
     *
     * @param[in] name Name of the register.
     * @param[in] first First form of the value.
     * @param[in] second Second form of the value.
     *
     * @return The line, without a newline.
     */
    std::string format_columns(std::string_view name, const std::string& first, const std::string& second)
    {
        std::ostringstream out;
        out << std::left << std::setw(15) << name
            << std::setw(19) << first << ' ' << second;
        return out.str();
    }


    /**
     * @brief Lists the names of the flags that are set.
     *
     * @param[in] value Value of the flags register.
     * @param[in] flags Every flag to look for, in display order.
     *
     * @return Names between brackets, such as `[ ZF IF ]`.
     */
    template <std::size_t N>
    std::string format_flags(std::uint64_t value, const flag_info (&flags)[N])
    {
        std::string out = "[ ";

        for (const auto& flag : flags) {
            if ((value >> flag.bit) & 1) {
                out += flag.name;
                out += ' ';
            }
        }

        return out + ']';
    }


    /**
     * @brief Formats an 80-bit x87 value as a decimal number.
     *
     * @param[in] bytes The register's raw bytes, lowest byte first.
     *
     * @return The number, or GDB's text for values that aren't numbers.
     */
    std::string format_x87(const std::array<std::byte, 16>& bytes)
    {
        std::uint64_t mantissa = 0;
        std::uint16_t sign_exponent = 0;
        std::memcpy(&mantissa, bytes.data(), 8);
        std::memcpy(&sign_exponent, bytes.data() + 8, 2);

        const bool negative = (sign_exponent & 0x8000) != 0;
        const unsigned int exponent = sign_exponent & 0x7fff;

        // The top mantissa bit must be set, unless the exponent is 0.
        const bool top_bit = (mantissa >> 63) != 0;
        if (top_bit != (exponent != 0))
            return "<invalid float value>";

        // With the largest exponent, only the top bit set means infinity.
        if (exponent == 0x7fff && mantissa != 1ULL << 63)
            return std::string{negative ? "-" : ""} + "nan(" + to_hex(mantissa) + ')';

        long double value = 0;
        std::memcpy(&value, bytes.data(), 10);

        std::ostringstream out;
        out << std::setprecision(21) << value; // 21 digits identify any 80-bit value.
        return out.str();
    }


    /**
     * @brief Formats a vector register as a list of equally sized elements.
     *
     * @details More than ten equal elements in a row are shown once with a count.
     *
     * @param[in] bytes The register's raw bytes, lowest byte first.
     * @param[in] size Size of an element in bytes, at most 8.
     *
     * @return Elements between braces, such as `{0x1, 0x0}`.
     */
    std::string format_elements(const std::array<std::byte, 16>& bytes, std::size_t size)
    {
        const auto element = [&](std::size_t offset) {
            std::uint64_t value = 0;
            std::memcpy(&value, bytes.data() + offset, size);
            return value;
        };

        constexpr std::size_t max_repeats = 10;
        std::string out = "{";
        std::size_t offset = 0;

        while (offset < bytes.size()) {
            const auto value = element(offset);

            std::size_t count = 1;
            while (offset + count * size < bytes.size() && element(offset + count * size) == value)
                ++count;

            if (offset != 0)
                out += ", ";
            out += to_hex(value);

            if (count > max_repeats) {
                out += " <repeats " + std::to_string(count) + " times>";
                offset += count * size;
            } else {
                offset += size;
            }
        }

        return out + '}';
    }


    /**
     * @brief Formats a vector register as every type of element it can hold.
     *
     * @param[in] bytes The register's raw bytes, lowest byte first.
     *
     * @return Each view of the register, in GDB's order and with its names.
     */
    std::string format_vector(const std::array<std::byte, 16>& bytes)
    {
        std::uint64_t low = 0;
        std::uint64_t high = 0;
        std::memcpy(&low, bytes.data(), 8);
        std::memcpy(&high, bytes.data() + 8, 8);

        return "{v8_bfloat16 = " + format_elements(bytes, 2)
            + ", v8_half = " + format_elements(bytes, 2)
            + ", v4_float = " + format_elements(bytes, 4)
            + ", v2_double = " + format_elements(bytes, 8)
            + ", v16_int8 = " + format_elements(bytes, 1)
            + ", v8_int16 = " + format_elements(bytes, 2)
            + ", v4_int32 = " + format_elements(bytes, 4)
            + ", v2_int64 = " + format_elements(bytes, 8)
            + ", uint128 = " + to_hex128(high, low) + '}';
    }
}


const omen::register_info* omen::find_register(const std::string_view name)
{
    for (const omen::register_info& reg : omen::registers) {
        if (reg.reg_name == name)
            return &reg; 
    }

    return nullptr;
}


const omen::fp_register_info* omen::find_fp_register(const std::string_view name)
{
    for (const omen::fp_register_info& fpreg : omen::fp_registers) {
        if (fpreg.reg_name == name)
            return &fpreg;
    }

    return nullptr;
}


const omen::register_group* omen::find_register_group(std::string_view name)
{
    for (const omen::register_group& reggrp : omen::register_groups) {
        if (reggrp.group_name == name)
            return &reggrp;
    }

    return nullptr;
}


std::uint64_t omen::read_register(const user_regs_struct& regs, const omen::register_info& info)
{
    const std::uint64_t value = regs.*info.field >> info.shift;

    // Shifting by 64 is undefined behavior, and a full register needs no mask.
    if (info.bits == 64)
        return value;

    return value & ((1ULL << info.bits) - 1);
}


std::array<std::byte, 16> omen::read_fp_register(const user_fpregs_struct& fpregs, const omen::fp_register_info& fpinfo)
{
    std::array<std::byte, 16> value {};
    const auto* start = reinterpret_cast<const std::byte*>(&fpregs) + fpinfo.byte_offset;

    std::memcpy(value.data(), start, fpinfo.bits / 8);

    return value;
}


void omen::write_register(user_regs_struct& regs, const omen::register_info& info, const std::uint64_t value)
{
    auto* dest = reinterpret_cast<std::byte*>(&(regs.*info.field)) + (info.shift / 8);
    std::memcpy(dest, &value, info.bits / 8);
}


void omen::write_fp_register(user_fpregs_struct& fpregs, const omen::fp_register_info& fpinfo, const std::array<std::byte, 16>& value)
{
    auto* dest = reinterpret_cast<std::byte*>(&fpregs) + fpinfo.byte_offset;
    std::memcpy(dest, value.data(), fpinfo.bits / 8);
}


std::string omen::format_register(const user_regs_struct& regs, const omen::register_info& info)
{
    const auto value = omen::read_register(regs, info);
    const auto hex = to_hex(value);

    if (info.field == &user_regs_struct::eflags)
        return format_columns(info.reg_name, hex, format_flags(value, eflags_flags));

    const bool holds_address = info.bits == 64
        && (info.field == &user_regs_struct::rip
            || info.field == &user_regs_struct::rsp
            || info.field == &user_regs_struct::rbp);

    if (holds_address)
        return format_columns(info.reg_name, hex, hex);

    // Move the register's sign bit to bit 63, then shift back to copy it down.
    const auto unused_bits = 64 - info.bits;
    const auto signed_value = static_cast<std::int64_t>(value << unused_bits) >> unused_bits;

    return format_columns(info.reg_name, hex, std::to_string(signed_value));
}


std::string omen::format_fp_register(const user_fpregs_struct& fpregs, const omen::fp_register_info& info)
{
    const auto bytes = omen::read_fp_register(fpregs, info);

    std::uint64_t low = 0;
    std::uint64_t high = 0;
    std::memcpy(&low, bytes.data(), 8);
    std::memcpy(&high, bytes.data() + 8, 8);

    if (info.bits == 80) {
        const auto raw = to_hex(high, 4) + to_hex(low, 16).substr(2); // Drop the second `0x`.
        return format_columns(info.reg_name, format_x87(bytes), "(raw " + raw + ')');
    }

    if (info.bits == 128) {
        std::ostringstream out;
        out << std::left << std::setw(15) << info.reg_name << format_vector(bytes);
        return out.str();
    }

    const auto hex = to_hex(low);

    if (info.byte_offset == offsetof(user_fpregs_struct, mxcsr))
        return format_columns(info.reg_name, hex, format_flags(low, mxcsr_flags));

    if (info.bits == 64) // `fip` and `fdp` hold addresses.
        return format_columns(info.reg_name, hex, hex);

    // GDB treats these as signed 32-bit values, so 16-bit ones are never negative.
    return format_columns(info.reg_name, hex, std::to_string(static_cast<std::int32_t>(low)));
}
