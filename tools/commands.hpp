/**
 * @file commands.hpp
 *
 * @brief Interface for running the commands entered at the OMEN prompt.
 */


#ifndef OMEN_COMMANDS_HPP
#define OMEN_COMMANDS_HPP

#include <libomen/process.hpp>

#include <memory>
#include <string_view>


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
bool is_prefix(std::string_view str, std::string_view of);


/**
 * @brief Runs a command entered at the prompt.
 *
 * @details Commands can be shortened to any prefix, such as `c` for `continue`.
 *          Blank lines are ignored.
 *
 * @param[in,out] process Process being debugged.
 * @param[in] line Command and its arguments, separated by spaces.
 *
 * @return false if the user asked to quit, true otherwise.
 *
 * @throws omen::error If the command fails.
 */
bool handle_command(std::unique_ptr<omen::process>& process, std::string_view line);


#endif
