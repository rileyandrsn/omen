/**
 * @file tests.cpp
 *
 * @brief Catch2 test suite for libomen.
 */


#include <libomen/process.hpp>
#include <libomen/error.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cerrno>
#include <signal.h>
#include <sys/types.h>

using namespace omen;

namespace {

    /**
     * @brief Determines whether a process exists.
     *
     * Uses kill with the signal number 0, which sends no signal
     * to the process, but checks the existence and permissions
     * of a process.
     *
     * @param[in] pid Process identifier to examine.
     *
     * @ return true if process exists, false otherwise.
     */
    bool process_exists(pid_t pid)
    {
        auto ret = kill(pid, 0);
        
        return ret != -1 && errno != ESRCH; ///< ESRCH: The target process or process group does not exist
    }
}


/**
 * @brief Process successfully launches and is determined to exist. 
 *
 * @test Launches the yes Linux program and checks whether it exists. 
 *
 * @see omen::process::launch()
 * @see process_exists()
 */
TEST_CASE("process::launch success", "[process]") {
    auto proc = process::launch("yes");
    REQUIRE(process_exists(proc->pid()));
}


/**
 * @brief Invalid program path causes error exception.
 *
 * @test Checks that launching a process with an invalid path
 *       appropriately throws omen::error.
 *
 * @details The REQUIRE_THROWS_AS macro ensures that the given
 *          expression throws the specified exception.
 *
 * @see omen::launch()
 * @see omen::error()
 */
TEST_CASE("process::launch no such program", "[process]") {
    REQUIRE_THROWS_AS(process::launch("5c4b0ec057d6b27ecd74f3740dfaf4eb"), error);
}

