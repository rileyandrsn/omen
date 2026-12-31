/**
 * @file pipe.cpp
 *
 * @brief Implements an RAII wrapper around UNIX pipes.
 */


#include "libomen/error.hpp"
#include <cerrno>
#include <cstddef>
#include <libomen/pipe.hpp>

#include <utility>
#include <unistd.h>
#include <fcntl.h>
#include <vector>


omen::pipe::pipe(bool close_on_exec)
{

    // O_CLOEXEC is passed to pipe2() if close_on_exec is true
    // to ensure that the pipe is closed when we call execlp().
    if (pipe2(fds_, close_on_exec ? O_CLOEXEC : 0) < 0) {
        error::send_errno("Pipe creation failed");
    }
}


omen::pipe::~pipe()
{   // Destructor closes both the read and write end of the pipe.
    close_read();
    close_write();
}


int omen::pipe::release_read() 
{
    return std::exchange(fds_[read_fd], -1);
}


int omen::pipe::release_write()
{
    return std::exchange(fds_[write_fd], -1);
}


void omen::pipe::close_read()
{
    if (fds_[read_fd] != -1) {
        close(fds_[read_fd]);
        fds_[read_fd] = -1;
    }
}


void omen::pipe::close_write()
{
    if (fds_[write_fd] != -1) {
        close(fds_[write_fd]);
        fds_[write_fd] = -1;
    }
}


std::vector<std::byte> omen::pipe::read()
{
    char buf[1024];
    int chars_read;

    while ((chars_read = ::read(fds_[read_fd], buf, sizeof(buf))) < 0) {
        if (errno == EINTR)
            continue;

        error::send_errno("Unable to read from pipe");
    }

    auto bytes = reinterpret_cast<std::byte*>(buf);

    return std::vector<std::byte>(bytes, bytes + chars_read);
}


void omen::pipe::write(std::byte* from, std::size_t bytes)
{
    while (bytes > 0) {
        auto written = ::write(fds_[write_fd], from, bytes);

        if (written < 0) {
            if (errno == EINTR)
                continue;

            error::send_errno("Unable to write to pipe");
        }

        from += written;
        bytes -= written;
    }
}
