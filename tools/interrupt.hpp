/**
 * @file interrupt.hpp
 *
 * @brief Interface for pausing the target with Ctrl+C.
 *
 * Declares the `SIGINT` handler, and the variables it shares with the rest
 * of the program.
 */


#ifndef OMEN_INTERRUPT_HPP
#define OMEN_INTERRUPT_HPP

#include <csignal>


// PID of target while it's running, or 0 if there's nothing to interrupt.
extern volatile std::sig_atomic_t running_pid;

// Whether the terminal sends SIGINT to the target as well as to OMEN.
extern volatile std::sig_atomic_t shares_terminal;

// Set when Ctrl+C is pressed, so main_loop() can differentiate it from Ctrl+D.
extern volatile std::sig_atomic_t interrupted;


/**
 * @brief Pauses the running target when Ctrl+C is pressed.
 *
 * @details The first press stops the target with `SIGINT`. If the target is
 *          still running, a second press stops it with `SIGSTOP`, which can't
 *          be blocked. When no target is running, only `interrupted` is set.
 *
 * @note This is a signal handler, so it must only call async-signal-safe
 *       functions, and must preserve `errno`.
 */
void handle_sigint(int);


#endif
