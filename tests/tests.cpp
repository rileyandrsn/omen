/**
 * @file tests.cpp
 *
 * @brief Catch2 test suite for libomen.
 */


#include <libomen/process.hpp>
#include <libomen/pipe.hpp>
#include <libomen/error.hpp>
#include <libomen/register.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <signal.h>
#include <string>
#include <string_view>
#include <thread>
#include <sys/types.h>
#include <fstream>

using namespace omen;

namespace {

    /**
     * @brief Determines whether a process exists.
     *
     * Uses kill() with the signal number 0, which sends no signal
     * to the process, but checks the existence and permissions
     * of a process.
     *
     * @param[in] pid Process identifier to examine.
     *
     * @return true if process exists, false otherwise.
     */
    bool process_exists(pid_t pid)
    {
        auto ret = kill(pid, 0);
        
        return ret == 0 || errno == EPERM;
    }


    /**
     * @brief Retrieves a process's status.
     *
     * Accesses the given process @p pid in the procfs and parses
     * the `stat` file to retrieve the process's execution status.
     *
     * @param[in] pid Process identifier to examine.
     *
     * @return The execution state of the process.
     * @retval \0 The process no longer exists.
     * @retval R Running.
     * @retval S Sleeping in an interruptible wait.
     * @retval D Waiting in uninterruptible disk sleep.
     * @retval Z Zombie.
     * @retval T Stopped on signal, or trace stopped (before Linux 2.6.33).
     * @retval t Tracing stop (Linux 2.6.33+).
     * @retval W Paging (before Linux 2.6.0).
     * @retval X Dead (Linux 2.6.0+).
     * @retval x Dead (Linux 2.6.33 - 3.13).
     * @retval K Wakekill (Linux 2.6.33 - 3.13).
     * @retval W Waking (Linux 2.6.33 - 3.13).
     * @retval P Parked (Linux 3.9 - 3.13).
     */
    char get_process_status(pid_t pid)
    {
        std::ifstream stat("/proc/" + std::to_string(pid) + "/stat"); // "/proc/<pid>/stat".

        std::string data;
        std::getline(stat, data);

        auto idx_of_last_parenthesis = data.rfind(')');
        if (idx_of_last_parenthesis == std::string::npos)
            return '\0'; // The process no longer exists.

        auto idx_of_status_indicator = idx_of_last_parenthesis + 2;

        return data[idx_of_status_indicator];
    }


    /**
     * @brief Waits until the run_endlessly target has finished starting.
     *
     * @details launch() can return just before the target has finished starting.
     *          Attaching at that moment stops the target an extra time, so tests
     *          must wait before attaching. The target renames itself to `ready`
     *          at the start of main(), which can be read from the procfs.
     *
     * @param[in] pid Process identifier of the target.
     *
     * @return true if the target started, false if it didn't within 5 seconds.
     */
    bool wait_until_started(pid_t pid)
    {
        for (int attempt = 0; attempt < 5000; ++attempt) {
            std::ifstream comm("/proc/" + std::to_string(pid) + "/comm"); // "/proc/<pid>/comm".

            std::string name;
            std::getline(comm, name);

            if (name == "ready")
                return true;

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return false;
    }

}


/**
 * @brief Process successfully launches and is determined to exist.
 *
 * @test Launches the `yes` Linux program and checks whether it exists.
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
 * @details The `REQUIRE_THROWS_AS` macro ensures that the given
 *          expression throws the specified exception.
 *
 * @see omen::process::launch()
 * @see omen::error
 */
TEST_CASE("process::launch no such program", "[process]") {
    REQUIRE_THROWS_AS(process::launch("5c4b0ec057d6b27ecd74f3740dfaf4eb"), error);
}


/**
 * @brief Process attachment must cause process to go into tracing stop.
 *
 * @test Checks that the attached process is in a tracing stop state.
 *
 * @details Attaching to a process with `PTRACE_ATTACH` makes the caller send it a
 *          `SIGSTOP` signal, so the process should have a `t` (tracing stop) status.
 *
 * @see omen::process::launch()
 * @see omen::process::attach()
 * @see get_process_status()
 */
TEST_CASE("process::attach success", "[process]") {

    // We want to attach to the process explicitly so we pass false to the
    // debug argument.
    auto target = process::launch("targets/run_endlessly", false);
    REQUIRE(wait_until_started(target->pid()));

    auto proc = process::attach(target->pid());

    REQUIRE(get_process_status(target->pid()) == 't');
}


/**
 * @brief Invalid PIDs passed to be attached should fail.
 *
 * @test Checks passing an invalid PID to attach should cause an exception.
 *
 * @details The `REQUIRE_THROWS_AS` macro ensures that the given
 *          expression throws the specified exception.
 *
 * @see omen::process::attach()
 * @see omen::error
 */
TEST_CASE("process::attach invalid PID", "[process]") {
    REQUIRE_THROWS_AS(process::attach(0), error);
}


/**
 * @brief Processes should be able to be resumed.
 *
 * Tests whether a process is correctly resumed in the case of both process launch
 * and process attachment.
 *
 * @test Checks that resuming a process appropriately resumes execution.
 *
 * @details When a process is resumed, it should be in either of two states:
 *          - `R` (running).
 *          - `S` (sleeping).
 *
 * @see omen::process::launch()
 * @see omen::process::attach()
 * @see omen::process::resume()
 */
TEST_CASE("process::resume success", "[process]") {
{
    auto proc = process::launch("targets/run_endlessly");
    proc->resume();

    auto status = get_process_status(proc->pid());
    auto success = status == 'R' || status == 'S';
    
    REQUIRE(success);
} {
    auto target = process::launch("targets/run_endlessly", false);
    REQUIRE(wait_until_started(target->pid()));

    auto proc = process::attach(target->pid());
    proc->resume();

    auto status = get_process_status(proc->pid());
    auto success = status == 'R' || status == 'S';
    
    REQUIRE(success);
}}


/**
 * @brief Terminated processes should be unable to be resumed.
 *
 * @test Launches a process, resumes it, waits for it to terminate,
 *       then attempts to resume to ensure an exception is thrown.
 *
 * @details The `REQUIRE_THROWS_AS` macro ensures that the given
 *          expression throws the specified exception.
 *
 * @see omen::process::launch()
 * @see omen::error
 */
TEST_CASE("process::resume already terminated", "[process]") {
    auto proc = process::launch("targets/end_immediately");
    proc->resume();

    proc->wait_on_signal(); // Wait for process to terminate.

    REQUIRE_THROWS_AS(proc->resume(), error);
}


/**
 * @brief Signals that stop a process should be delivered when it is resumed.
 *
 * @test Launches a process that causes a segmentation fault, checks that it
 *       stops with `SIGSEGV`, then resumes it and checks that `SIGSEGV`
 *       terminates it.
 *
 * @details A traced process stops before a signal is delivered to it. If the
 *          signal is not passed on when resuming, the faulting instruction is
 *          executed again and the process stops with `SIGSEGV` indefinitely.
 *
 * @see omen::process::launch()
 * @see omen::process::resume()
 * @see omen::process::wait_on_signal()
 */
TEST_CASE("process::resume delivers pending signal", "[process]") {
    auto proc = process::launch("targets/segfault");

    proc->resume();
    auto first = proc->wait_on_signal(); // Stopped before SIGSEGV is delivered.

    REQUIRE(first.reason == process_state::stopped);
    REQUIRE(first.info == SIGSEGV);

    proc->resume();
    auto second = proc->wait_on_signal(); // SIGSEGV is delivered.

    REQUIRE(second.reason == process_state::terminated);
    REQUIRE(second.info == SIGSEGV);
}


/**
 * @brief Data written to a pipe should be read back unchanged.
 *
 * @test Writes a message to a pipe, closes the write end, then checks that
 *       the same message is read back, followed by end-of-file.
 *
 * @details Once the write end is closed and the pipe is empty, read() returns
 *          an empty vector. process::launch() relies on this to determine
 *          that the target program was executed successfully.
 *
 * @see omen::pipe::write()
 * @see omen::pipe::read()
 */
TEST_CASE("pipe::write then pipe::read", "[pipe]") {
    omen::pipe channel(/*close_on_exec=*/true);
    std::string message = "Hello, OMEN!";

    channel.write(reinterpret_cast<std::byte*>(message.data()), message.size());
    channel.close_write(); // Without this, the second read would block.

    auto data = channel.read();
    std::string received(reinterpret_cast<char*>(data.data()), data.size());

    REQUIRE(received == message);
    REQUIRE(channel.read().empty());
}


/**
 * @brief Registers should be able to be fetched from a process.
 *
 * @test Launches a process and tests that its instruction pointer
 *       and stack pointer are nonzero, indicating valid register values.
 *
 * @see omen::process::launch()
 * @see omen::process::get_registers()
 */
TEST_CASE("process::get_registers success", "[process]") {
    auto proc = process::launch("targets/run_endlessly");
    auto regs = proc->get_registers();

    REQUIRE(regs.rip != 0);
    REQUIRE(regs.rsp != 0);
}

/**
 * @brief Floating-point registers should be able to be fetched from a process.
 *
 * @test Launches a process and tests that `mxcsr` holds `0x1f80`, the value
 *       Linux gives it when a program starts.
 *
 * @see omen::process::launch()
 * @see omen::process::get_fp_registers()
 */
TEST_CASE("process::get_fp_registers success", "[process]") {
    auto proc = process::launch("targets/run_endlessly");
    auto fpregs = proc->get_fp_registers();

    REQUIRE(fpregs.mxcsr == 0x1f80);
}


/**
 * @brief Registers should be able to be changed in a process.
 *
 * @test Launches a process, writes new values to `rax` and `r15`, then fetches
 *       the registers again and tests that both changed, and that `rip` and
 *       `rsp` didn't.
 *
 * @see omen::process::launch()
 * @see omen::process::get_registers()
 * @see omen::process::set_registers()
 */
TEST_CASE("process::set_registers success", "[process]") {
    auto proc = process::launch("targets/run_endlessly");
    const auto original = proc->get_registers();

    auto regs = original;
    regs.rax = 0x1122334455667788;
    regs.r15 = 0x99;
    proc->set_registers(regs);

    const auto updated = proc->get_registers();
    REQUIRE(updated.rax == 0x1122334455667788);
    REQUIRE(updated.r15 == 0x99);
    REQUIRE(updated.rip == original.rip);
    REQUIRE(updated.rsp == original.rsp);
}


/**
 * @brief Floating-point registers should be able to be changed in a process.
 *
 * @test Launches a process, writes a double to `xmm1`, then fetches the
 *       registers again and tests that it changed, and that `mxcsr` didn't.
 *
 * @see omen::process::launch()
 * @see omen::process::get_fp_registers()
 * @see omen::process::set_fp_registers()
 */
TEST_CASE("process::set_fp_registers success", "[process]") {
    auto proc = process::launch("targets/run_endlessly");
    const auto original = proc->get_fp_registers();
    const double expected = 1.5;

    // Each element is 4 bytes, so xmm1 starts at element 4.
    auto fpregs = original;
    std::memcpy(&fpregs.xmm_space[4], &expected, sizeof(expected));
    proc->set_fp_registers(fpregs);

    const auto updated = proc->get_fp_registers();
    double number = 0;
    std::memcpy(&number, &updated.xmm_space[4], sizeof(number));
    REQUIRE(number == expected);
    REQUIRE(updated.mxcsr == original.mxcsr);
}


/**
 * @brief Registers should be found by name in their own table.
 *
 * @test Tests that each lookup function finds its own registers, and returns
 *       nullptr for unknown names and for registers in the other table.
 *
 * @see omen::find_register()
 * @see omen::find_fp_register()
 */
TEST_CASE("find_register and find_fp_register", "[register]") {
    const auto* info = find_register("rax");
    REQUIRE(info != nullptr);
    REQUIRE(info->reg_name == "rax");

    const auto* fpinfo = find_fp_register("xmm0");
    REQUIRE(fpinfo != nullptr);
    REQUIRE(fpinfo->reg_name == "xmm0");

    REQUIRE(find_register("banana") == nullptr);
    REQUIRE(find_register("xmm0") == nullptr);

    REQUIRE(find_fp_register("banana") == nullptr);
    REQUIRE(find_fp_register("rax") == nullptr);
}


/**
 * @brief Reading a register should return only the bits it covers.
 *
 * @test Sets `rax` in a made-up snapshot, then tests the value of `rax`
 *       and each of its subregisters.
 *
 * @see omen::read_register()
 */
TEST_CASE("read_register reads subregisters", "[register]") {
    user_regs_struct regs {};
    regs.rax = 0x1122334455667788;

    REQUIRE(read_register(regs, *find_register("rax")) == 0x1122334455667788);
    REQUIRE(read_register(regs, *find_register("eax")) == 0x55667788);
    REQUIRE(read_register(regs, *find_register("ax")) == 0x7788);
    REQUIRE(read_register(regs, *find_register("ah")) == 0x77);
    REQUIRE(read_register(regs, *find_register("al")) == 0x88);
}


/**
 * @brief Reading a floating-point register should return its raw bytes.
 *
 * @test Stores a double in `xmm1` and a value in `mxcsr` in a made-up snapshot,
 *       then tests that both are read back, with unused bytes set to 0.
 *
 * @see omen::read_fp_register()
 */
TEST_CASE("read_fp_register reads raw bytes", "[register]") {
    user_fpregs_struct fpregs {};
    const double expected = 1.5;

    // Each element is 4 bytes, so xmm1 starts at element 4.
    std::memcpy(&fpregs.xmm_space[4], &expected, sizeof(expected));
    fpregs.mxcsr = 0x1f80;
    fpregs.mxcr_mask = 0xffff; // Comes right after mxcsr, and must not be included.

    const auto xmm1 = read_fp_register(fpregs, *find_fp_register("xmm1"));
    double number = 0;
    std::memcpy(&number, xmm1.data(), sizeof(number));
    REQUIRE(number == expected);

    const auto mxcsr = read_fp_register(fpregs, *find_fp_register("mxcsr"));
    std::uint64_t value = 0;
    std::memcpy(&value, mxcsr.data(), sizeof(value));
    REQUIRE(value == 0x1f80);
}


/**
 * @brief Writing a register should change only the bits it covers.
 *
 * @test Writes to `rax` and each of its subregisters in a made-up snapshot,
 *       then tests the whole of `rax` each time, and that `r8` and `rcx`,
 *       its neighbors in the snapshot, didn't change.
 *
 * @see omen::write_register()
 */
TEST_CASE("write_register changes only its own bits", "[register]") {
    user_regs_struct regs {};
    regs.r8 = 0x88;
    regs.rcx = 0x99;

    // Sets rax to a known value, writes to the named register, and returns rax.
    const auto write_and_get_rax = [&regs](std::string_view name, std::uint64_t value) {
        regs.rax = 0x1122334455667788;
        write_register(regs, *find_register(name), value);
        return regs.rax;
    };

    REQUIRE(write_and_get_rax("rax", 0xff) == 0xff);
    REQUIRE(write_and_get_rax("eax", 0xff) == 0x11223344000000ff);
    REQUIRE(write_and_get_rax("ax", 0xff) == 0x11223344556600ff);
    REQUIRE(write_and_get_rax("ah", 0xff) == 0x112233445566ff88);
    REQUIRE(write_and_get_rax("al", 0xff) == 0x11223344556677ff);

    // Bits that don't fit are ignored.
    REQUIRE(write_and_get_rax("al", 0x1234) == 0x1122334455667734);

    REQUIRE(regs.r8 == 0x88);
    REQUIRE(regs.rcx == 0x99);
}


/**
 * @brief Writing a floating-point register should change only its own bytes.
 *
 * @test Writes to `xmm1` and `mxcsr` in a made-up snapshot, then tests that
 *       both can be read back, and that the registers next to them didn't change.
 *
 * @see omen::write_fp_register()
 * @see omen::read_fp_register()
 */
TEST_CASE("write_fp_register changes only its own bytes", "[register]") {
    user_fpregs_struct fpregs {};
    fpregs.mxcr_mask = 0xffff;

    std::array<std::byte, 16> value {};
    value.fill(std::byte {0xab});

    const auto& xmm1 = *find_fp_register("xmm1");
    write_fp_register(fpregs, xmm1, value);
    REQUIRE(read_fp_register(fpregs, xmm1) == value);

    // The last element of xmm0, and the first of xmm2.
    REQUIRE(fpregs.xmm_space[3] == 0);
    REQUIRE(fpregs.xmm_space[8] == 0);

    // mxcsr is only 4 bytes, so the other 12 bytes of the value are ignored.
    write_fp_register(fpregs, *find_fp_register("mxcsr"), value);
    REQUIRE(fpregs.mxcsr == 0xabababab);
    REQUIRE(fpregs.mxcr_mask == 0xffff);
}
