/**
 * @file run_endlessly.cpp
 *
 * @brief Target test program that loops endlessly.
 */

int main()
{
    volatile int i;
    while (true) i = 67;
}
