/**
 * @file error.hpp
 *
 * @brief Custom runtime exception type.
 *
 * Provides interfaces for reporting application-level errors and
 * system errors through errno.
 */


#ifndef OMEN_ERROR_HPP
#define OMEN_ERROR_HPP

#include <cerrno>
#include <stdexcept>
#include <cstring>
#include <string>

namespace omen {


    /**
     * @brief Defines omen::error, an exception derived from std::runtime_error.
     *
     * Errors are thrown through send(), which takes a message, or
     * send_errno(), which appends the strerror text for an errno to a prefix.
     */
    class error: public std::runtime_error {

    public:
    
        /**
         * @brief Throws an OMEN runtime error.
         *
         * @param[in] what Descriptive error message.
         *
         * @throws omen::error Always.
         */
        [[noreturn]]
        static void send(const std::string& what) { throw error(what); }


        /**
         * @brief Throws an OMEN error containing the reported errno message.
         *
         * @param[in] prefix Descriptive error message prepended to the errno message.
         *
         * @throws omen::error Always.
         *
         * @note Call immediately after a failed operation that set an errno.
         */
        [[noreturn]]
        static void send_errno(const std::string& prefix) {
            throw error(prefix + ": " + std::strerror(errno)); 
        }

    private:

        error(const std::string& what) : std::runtime_error(what) {}

    };
}

#endif
