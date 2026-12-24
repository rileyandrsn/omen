#include <libomen/process.hpp>
#include <memory>
#include <sys/ptrace.h>
#include <unistd.h>


std::unique_ptr<omen::process> omen::process::launch(std::filesystem::path path) {
    pid_t pid;

    if ((pid = fork()) < 0) {
        // fork failed
    }

    if (pid == 0) {
        if (ptrace(PTRACE_TRACEME, NULL, nullptr, nullptr) < 0) {
            // tracing failed
        }
        
        if (execlp(path.c_str(), path.c_str(), nullptr) < 0) {
            // exec failed
        }
    }

    std::unique_ptr<process> proc (new process(pid, /*terminate_on_end=*/true));
    proc->wait_on_signal();

    return proc;
}


std::unique_ptr<omen::process> omen::process::attach(pid_t pid) {
    
    if (pid == 0) {
        // invalid pid
    }

    if (ptrace(PTRACE_ATTACH, pid, nullptr, nullptr) < 0) {
        // could not attach
    }

    std::unique_ptr<process> proc (new process(pid, /*terminate_on_end=*/false));
    proc->wait_on_signal();

    return proc;
}
