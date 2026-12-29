#include "webfuse/provider_filesystem.hpp"
#include "webfuse/provider.hpp"
#include "webfuse/version.hpp"

#include <unistd.h>

#include <getopt.h>
#include <csignal>
#include <cstdlib>

#include <iostream>

namespace
{

enum class command
{
    run,
    show_help,
    show_version
};

class context
{
public:
    context(int argc, char* argv[])
    : base_path(".")
    , url("")
    , cmd(command::run)
    , exit_code()
    {
        char const * const webfuse_token = getenv("WEBFUSE_TOKEN");
        if (nullptr != webfuse_token)
        {
            token = webfuse_token;
        }

        struct option const long_options[] =
        {
            {"path"   , required_argument, nullptr, 'p'},
            {"url"    , required_argument, nullptr, 'u'},
            {"ca-path", required_argument, nullptr, 'a'},
            {"token"  , required_argument, nullptr, 't'},
            {"version", no_argument      , nullptr, 'v'},
            {"help"   , no_argument      , nullptr, 'h'},
            {nullptr  , 0                , nullptr, 0  }
        };

        optind = 0;
        opterr = 0;
        bool finished = false;
        while (!finished)
        {
            int option_index = 0;
            const int c = getopt_long(argc, argv, "p:u:a:t:vh", long_options, &option_index);
            switch (c)
            {
                case -1:
                    finished = true;
                    break;
                case 'p':
                    base_path = optarg;
                    break;
                case 'u':
                    url = optarg;
                    break;
                case 'a':
                    ca_path = optarg;
                    break;
                case 't':
                    token = optarg;
                    break;
                case 'h':
                    cmd = command::show_help;
                    break;
                case 'v':
                    cmd = command::show_version;
                    break;                
                default:
                    std::cerr << "error: unknown option" << std::endl;
                    cmd = command::show_help;
                    exit_code = EXIT_FAILURE;
                    finished = true;
                    break;
            }
        }

        if ((cmd == command::run) && (url.empty()))
        {
            std::cerr << "error: missing url" << std::endl;
            cmd = command::show_help;
            exit_code = EXIT_FAILURE;
        }
    }

    std::string base_path;
    std::string url;
    std::string ca_path;
    std::string token;
    command cmd;
    int exit_code;
};

void print_usage()
{
    std::cout << R"(webfuse2 provider, (c) 2022 by Falk Werner
expose a local directory via webfuse2

Usage:
    webfuse_provider -u <url> [-p <path>] [-a <ca_path>]

Options:
    --url, -u       set url of webfuse2 service
    --path, -p      set path of directory to expose (default: .)
    --ca-path, -a   set path of ca file (default: not set)
    --token, -t     set authentication token (default: see below)
    --version, -v   print version and quit
    --help, -h      print this message and quit

Authentication Token:
    When requested by webfuse server, the authentication token
    is determined as follows:
    - if present, use contents of environment variable WEBFUSE_TOKEN
    - else if specified, use the contents fo the -t option
    - else query user for authentication token

Examples:
    webfuse-provider -u ws://localhost:8080/
    webfuse-provider -u ws://localhost:8080/ -p /some/directory
)";
}

void print_version()
{
    std::cout << webfuse::get_version() << std::endl;
}

static bool shutdown_requested = false;
void on_signal(int _)
{
    (void) _;
    shutdown_requested = true;
}

}



int main(int argc, char* argv[])
{
    context ctx(argc, argv);

    switch (ctx.cmd)
    {
        case command::run:
            try
            {
                signal(SIGINT, &on_signal);
                signal(SIGTERM, &on_signal);

                webfuse::provider_filesystem fs(ctx.base_path, ctx.token);
                webfuse::provider provider(fs, ctx.ca_path);
                provider.set_connection_listener([](bool connected) {
                    if (!connected)
                    {
                        shutdown_requested = true;
                    }
                });
                provider.connect(ctx.url);
                while (!shutdown_requested)
                {
                    provider.service();
                }
            }
            catch (std::exception const & ex)
            {
                std::cerr << "error: " << ex.what() << std::endl;
                ctx.exit_code = EXIT_FAILURE;
            }
            catch (...)
            {
                std::cerr << "error: unspecified error" << std::endl;
                ctx.exit_code = EXIT_FAILURE;
            }
            break;
        case command::show_version:
            print_version();
            break;
        case command::show_help:
            // fall-through
        default:
            print_usage();
            break;
    }

    return ctx.exit_code;
}
