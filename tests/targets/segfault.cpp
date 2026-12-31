/**
 * @file segfault.cpp
 *
 * @brief Target test program that immediately causes a segmentation fault.
 */

int main()
{
    *static_cast<volatile int*>(nullptr) = 1;
}
