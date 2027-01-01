/**
 * @file register.cpp
 *
 * @brief Implementation of register lookup and reading.
 */


#include <array>
#include <cstddef>
#include <cstring>
#include <libomen/register.hpp>
#include <string_view>
#include <sys/user.h>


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
