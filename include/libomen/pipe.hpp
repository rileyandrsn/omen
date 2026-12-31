/**
 * @file pipe.hpp
 *
 * @brief Provides a wrapper around UNIX pipes for IPC.
 */


#ifndef OMEN_PIPE_HPP
#define OMEN_PIPE_HPP

#include <cstddef>
#include <vector>


namespace omen {


    class pipe {

        public:

            pipe(const pipe&) = delete;
            pipe& operator=(const pipe&) = delete;

            /**
             * @brief Pipe constructor.
             *
             * Creates a new pipe via pipe2(). When @p close_on_exec is set, `O_CLOEXEC`
             * is passed to the underlying pipe2() call.
             *
             * @param[in] close_on_exec Determines whether the pipe should automatically
             *                          close if the process calls exec.
             *
             * @throws omen::error If pipe creation fails.
             */
            explicit pipe(bool close_on_exec);


            /**
             * @brief Pipe destructor.
             *
             * Closes the read and write end of the pipe by closing their file descriptors.
             */
            ~pipe();



            /**
             * @brief Retrieves the reader file descriptor of the pipe.
             *
             * @return The read file descriptor, or -1 if it was closed or released.
             *
             * @note The pipe keeps ownership, so the caller must not close it.
             */
            int get_read() const { return fds_[read_fd]; }


            /**
             * @brief Retrieves the writer file descriptor of the pipe.
             *
             * @return The write file descriptor, or -1 if it was closed or released.
             *
             * @note The pipe keeps ownership, so the caller must not close it.
             */
            int get_write() const { return fds_[write_fd]; }


            /**
             * @brief Releases ownership of the read end without closing it.
             *
             * @return The read file descriptor, or -1 if none is held.
             *
             * @note The caller becomes responsible for closing it.
             */
            int release_read();


            /**
             * @brief Releases ownership of the write end without closing it.
             *
             * @return The write file descriptor, or -1 if none is held.
             *
             * @note The caller becomes responsible for closing it. Readers will not
             *       see end-of-file until every copy of the write end is closed.
             */
            int release_write();


            /**
             * @brief Closes the read file descriptor.
             */
            void close_read();


            /**
             * @brief Closes the write file descriptor.
             */
            void close_write();


            /**
             * @brief Reads available data from the pipe.
             *
             * Performs a single read request of up to 1024 bytes from the pipe's
             * read end. Blocks if the pipe is empty, a write end is still open, and
             * the descriptor is in blocking mode (default).
             *
             * @pre The read end of the pipe is open.
             *
             * @return Read bytes, which may only be part of what the writer sent.
             *         Empty if the end-of-file was reached.
             *
             * @throws omen::error If the underlying read call fails.
             */
            std::vector<std::byte> read();


            /**
             * @brief Writes data to the pipe.
             *
             * Performs a write request of bytes size from the specified pointer
             * to the write end of the pipe. In blocking mode (default), blocks
             * while there is not enough room in the pipe.
             *
             * @pre The write end of the pipe is open.
             * @pre @p from points to at least @p bytes readable bytes.
             *
             * @param[in] from Pointer to the first byte to write.
             * @param[in] bytes Number of bytes to write from @p from.
             *
             * @throws omen::error If the underlying write call fails.
             *
             * @note Short and interrupted writes are retried until all bytes are written.
             *       Writing to a pipe with no open read end raises `SIGPIPE`, which
             *       terminates the process by default.
             */
            void write(std::byte* from, std::size_t bytes);


        private:

            static constexpr unsigned read_fd = 0; ///< Read file descriptor.

            static constexpr unsigned write_fd = 1; ///< Write file descriptor.

            int fds_[2]; ///< Stores the read and write file descriptors.
    };


}


#endif
