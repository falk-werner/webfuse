#include "webfuse/util/authenticator.hpp"

#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

// closefrom was introduced in glibc 2.34
#if  __GLIBC__ <= 2 && __GLIBC_MINOR__ < 34
namespace
{

void closefrom(int fd)
{
    int const max_fd = sysconf(_SC_OPEN_MAX);
    for(int i = fd; i < max_fd; i++)
    {
        close(i);
    }
}

}
#endif

namespace webfuse
{

authenticator::authenticator(std::string const & app)
: app_(app)
{

}

bool authenticator::authenticate(std::string const & token)
{
    bool result = false;

    int fds[2];
    int const rc = pipe(fds);
    if (0 != rc)
    {
        return false;
    }

    pid_t const pid = fork();

    if (pid == 0)
    {
        // child

        close(STDIN_FILENO);
        dup2(fds[0], STDIN_FILENO);

        // prepare file descriptors
        closefrom(1);
        open("/dev/null", O_WRONLY);
        dup2(STDOUT_FILENO, STDERR_FILENO);

        execl(app_.c_str(), app_.c_str(), nullptr);
        exit(EXIT_FAILURE);
    }
    else if (pid > 0)
    {
        auto const written = write(fds[1], reinterpret_cast<void const*>(token.c_str()), token.size());
        close(fds[1]);

        // parent
        int exit_status = EXIT_FAILURE;

        int status = 0;
        int const rc = waitpid(pid, &status, 0);
        if (rc == pid)
        {
            exit_status = WEXITSTATUS(status);
        }

        close(fds[0]);
        if (written == token.size())
        {
            result = (exit_status == EXIT_SUCCESS);
        }
        else
        {
            // NOTE: we fail, if the token is not transferred completly to
            //       the authenticator. Maybe we at least try to write the
            //       missing bytes. However, a to is not expected to be
            //       very large, so it should be processed with a single
            //       write.
            result = false;
        }
    }

    return result;
}


}
