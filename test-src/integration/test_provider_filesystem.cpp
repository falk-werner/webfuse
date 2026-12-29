#include "webfuse/provider_filesystem.hpp"
#include "webfuse/test/tempdir.hpp"

#include <fcntl.h>
 #include <sys/stat.h>
 #include <unistd.h>

#include <gtest/gtest.h>

using webfuse::tempdir;
using webfuse::provider_filesystem;

namespace
{

void create_file(std::string const & path)
{
    int const fd = open(path.c_str(), O_WRONLY | O_CREAT, 0755);
    ASSERT_NE(-1, fd);
    close(fd);
}

}

TEST(provider_filesystem, access_file)
{
    tempdir temp;

    create_file(temp.name() + "/some.file");
    provider_filesystem fs(temp.name(), "");

    int rc = fs.access("/some.file", F_OK);
    ASSERT_EQ(0, rc);
}

TEST(provider_filesystem, cannot_access_file_outside_path)
{
    tempdir temp;

    create_file(temp.name() + "/some.file");

    auto const & base_path = temp.name() + "/base";
    mkdir(base_path.c_str(), 0775);

    provider_filesystem fs(base_path, "");

    int rc = fs.access("/../some.file", F_OK);
    ASSERT_NE(0, rc);
}