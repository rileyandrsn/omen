/**
 * @file run_endlessly.cpp
 *
 * @brief Test target program that loops endlessly.
 */

int main()
{
    volatile int i;
    while (true) i = 67;
}
