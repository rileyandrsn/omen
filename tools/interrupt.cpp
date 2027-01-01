/**
 * @file interrupt.cpp
 *
 * @brief Implements signal handling and defines signal-related variables.
 */


#include "interrupt.hpp"

#include <cerrno>
#include <csignal>


volatile std::sig_atomic_t running_pid = 0;
volatile std::sig_atomic_t shares_terminal = 0;
volatile std::sig_atomic_t interrupted = 0;


void handle_sigint(int)
{
    // kill() may change errno, which the main code may be about to read.
    int saved_errno = errno;

    if (running_pid != 0) {
        if (interrupted)
            kill(running_pid, SIGSTOP); // Second Ctrl+C: Force a stop.
        else if (!shares_terminal)
            kill(running_pid, SIGINT);
    }

    interrupted = 1;
    errno = saved_errno;
}
