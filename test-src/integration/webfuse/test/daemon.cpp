#include "webfuse/test/daemon.hpp"

#include <limits.h>
#include <unistd.h>
#include <libgen.h>

#include <csignal>
#include <stdexcept>

namespace
{

std::string get_executable_path()
{
    char directory[PATH_MAX] = { '\0' };
    int const rc = readlink("/proc/self/exe", directory, PATH_MAX);
    if (rc < 0)
    {
        throw std::runtime_error("failed to determine webfuse executable path");
    }
    dirname(directory);

    return std::string(directory) + "/webfuse";
}

}

namespace webfuse
{

daemon::daemon(std::string const & mountpoint)
: p({get_executable_path(), "-f", mountpoint})
{

}

daemon::~daemon()
{
    p.kill(SIGINT);
}

}
