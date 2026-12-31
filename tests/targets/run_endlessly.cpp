/**
 * @file run_endlessly.cpp
 *
 * @brief Target test program that loops endlessly.
 */

#include <sys/prctl.h>

int main()
{
    prctl(PR_SET_NAME, "ready"); // Tells the tests that startup has finished.

    volatile int i;
    while (true) i = 67;
}
