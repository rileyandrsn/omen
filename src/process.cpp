/**
 * @file process.cpp
 *
 * @brief Implements the process and stop_reason interfaces.
 *
 * Implements process creation, attachment, execution control,
 * and lifecycle management.
 */


#include <libomen/process.hpp>
#include <libomen/error.hpp>
#include <libomen/pipe.hpp>

#include <cstdlib>
#include <memory>
#include <sys/ptrace.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstring>
#include <csignal>


namespace {

    void exit_with_perror(omen::pipe& channel, std::string const& prefix)
    {
        auto message = prefix + ": " + std::strerror(errno);

        channel.write(reinterpret_cast<std::byte*>(message.data()), message.size());

        _exit(-1); // Skip the parent's cleanup: this only runs in the forked child.
    }
}


omen::process::~process() 
{   
    // The PID may have been reused once the process has ended, so don't signal it.
    if (state_ == process_state::exited || state_ == process_state::terminated)
        return;


    if (pid_ != 0) {
        int status;

        // OMEN launched this process, so kill it without letting it run again.
        if (terminate_on_end_) {
            kill(pid_, SIGKILL);
            waitpid(pid_, &status, 0);
            return;
        }

        if(is_attached_) { 
            if (state_ == process_state::running) {
                kill(pid_, SIGSTOP);

                // If waitpid() fails, status is never set, so it must not be read.
                if (waitpid(pid_, &status, 0) < 0)
                    return;

                // Process ended before it could be stopped, and waitpid just reaped it.
                if (WIFEXITED(status) || WIFSIGNALED(status))
                    return;
            }

            // PTRACE_DETACH only works on a stopped process.
            ptrace(PTRACE_DETACH, pid_, nullptr,
                   static_cast<long>(pending_signal_));

            kill(pid_, SIGCONT);
        }
    }
}


std::unique_ptr<omen::process> omen::process::launch(std::filesystem::path path, bool debug) 
{

    pipe channel(/*close_on_exec=*/true);

    pid_t pid;

    if ((pid = fork()) < 0) {
        error::send_errno("fork failed");
    }

    if (pid == 0) {
        channel.close_read(); // Child process will not use read end of the pipe.

        // With debug = false, the child skips PTRACE_TRACEME and just runs.
        // The tests use this to get a process to attach to.
        if (debug && ptrace(PTRACE_TRACEME, NULL, nullptr, nullptr) < 0) {
            exit_with_perror(channel, "Tracing failed"); 
        }
       
        // execlp() enables searching PATH for a target program.
        if (execlp(path.c_str(), path.c_str(), nullptr) < 0) {
            exit_with_perror(channel, "exec failed");
        }

    }

    channel.close_write(); // Parent process will not use write end of the pipe.
    auto data = channel.read();
    channel.close_read();

    if (data.size() > 0) {
        waitpid(pid, nullptr, 0);
        auto chars = reinterpret_cast<char*>(data.data());
        error::send(std::string(chars, chars + data.size()));
    }

    std::unique_ptr<process> proc (new process(pid, /*terminate_on_end=*/true, debug));

    // Because the child previously called PTRACE_TRACEME, a successful
    // execlp() results in a SIGTRAP. Wait for the tracee's stop event
    // before performing debugging operations.
    if (debug) {
        proc->wait_on_signal();

        // If OMEN dies without running ~process(), we have the
        // kernel kill the tracee with PTRACE_O_EXITKILL.
        if (ptrace(PTRACE_SETOPTIONS, pid, nullptr,
                    static_cast<long>(PTRACE_O_EXITKILL)) < 0) {
            error::send_errno("Could not set ptrace options");
        }
    }
    return proc;
}


std::unique_ptr<omen::process> omen::process::attach(pid_t pid) 
{
    
    if (pid == 0) {
        error::send("Invalid PID");
    }

    if (ptrace(PTRACE_ATTACH, pid, nullptr, nullptr) < 0) {
        error::send_errno("Could not attach");
    }

    // terminate_on_end is passed as false because OMEN didn't start this process.
    std::unique_ptr<process> proc (new process(pid, /*terminate_on_end=*/false, /*attached=*/true));
    
    // PTRACE_ATTACH sends SIGSTOP. Wait for the tracee's stop event before
    // performing debugging operations.
    proc->wait_on_signal();

    return proc;
}


void omen::process::resume()
{
    if (ptrace(PTRACE_CONT,
                pid_,
                nullptr,
                static_cast<long>(pending_signal_)) < 0) {
        error::send_errno("Could not resume");
    }

    pending_signal_ = 0;
    
    // Update the tracked state only after PTRACE_CONT successfully
    // resumes the tracee to avoid inconsistent state on failure.
    state_ = process_state::running;
}


omen::stop_reason::stop_reason(int wait_status)
{
    if (WIFEXITED(wait_status)) {
        reason = process_state::exited;
        info = WEXITSTATUS(wait_status);

    } else if (WIFSIGNALED(wait_status)) {
        reason = process_state::terminated;
        info = WTERMSIG(wait_status);

    } else if (WIFSTOPPED(wait_status)) {
        reason = process_state::stopped;
        info = WSTOPSIG(wait_status);
    }
}


omen::stop_reason omen::process::wait_on_signal()
{
    int wait_status;
    int options = 0;

    if (waitpid(pid_, &wait_status, options) < 0) {
        error::send_errno("waitpid failed");
    }

    stop_reason reason(wait_status);
    state_ = reason.reason;

    // wait_on_signal() learns which signal arrived, but resume() needs it later, so
    // the process must remember it.
    // Don't forward SIGTRAP, which is caused by debugging, or SIGINT and SIGSTOP,
    // which are used to pause the target.
    bool forward = reason.reason == process_state::stopped 
        && reason.info != SIGTRAP 
        && reason.info != SIGINT
        && reason.info != SIGSTOP;

    pending_signal_ = forward ? reason.info : 0;

    return reason;

}


user_regs_struct omen::process::get_registers() const
{
    user_regs_struct regs;

    if (ptrace(PTRACE_GETREGS, pid_, nullptr, &regs) < 0) {
        error::send_errno("Unable to fetch registers");
    }

    return regs;
}


user_fpregs_struct omen::process::get_fp_registers() const
{
    user_fpregs_struct fpregs;

    if (ptrace(PTRACE_GETFPREGS, pid_, nullptr, &fpregs) < 0) {
        error::send_errno("Unable to fetch floating-point registers");
    }

    return fpregs;
}


void omen::process::set_registers(const user_regs_struct& regs)
{
    if (ptrace(PTRACE_SETREGS, pid_, nullptr, &regs) < 0) {
        error::send_errno("Unable to set registers");
    }
}


void omen::process::set_fp_registers(const user_fpregs_struct& fpregs)
{
    if (ptrace(PTRACE_SETFPREGS, pid_, nullptr, &fpregs) < 0) {
        error::send_errno("Unable to set floating-point registers");
    }
}
