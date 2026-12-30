#include "webfuse/provider_filesystem.hpp"

#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>

#include <filesystem>
#include <stdexcept>

namespace webfuse
{

provider_filesystem::provider_filesystem(std::string const & base_path, std::string const & token)
: base_path_(std::filesystem::canonical(base_path).string())
, token_(token)
{
    struct stat info;
    int const rc = stat(base_path_.c_str(), &info);
    if ((rc != 0) || (!S_ISDIR(info.st_mode)))
    {
        throw std::runtime_error("path is not a directory");
    }
}

provider_filesystem::~provider_filesystem()
{

}

int provider_filesystem::access(std::string const & path, int mode)
{
    auto const full_path = get_target_path(path);

    auto const result = ::access(full_path.c_str(), mode);
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::getattr(std::string const & path, struct stat * attr)
{
    auto const full_path = get_full_path(path);

    auto const result = lstat(full_path.c_str(), attr);
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::readlink(std::string const & path, std::string & out)
{
    auto const full_path = get_full_path(path);

    char buffer[PATH_MAX];
    int const result = ::readlink(full_path.c_str(), buffer, PATH_MAX);
    if ((0 <= result) && (result < PATH_MAX))
    {
        buffer[result] = '\0';
        out = buffer;
    }

    return (result >= 0) ? 0 : -errno;
}

int provider_filesystem::symlink(std::string const & from, std::string const & to)
{
    auto const full_from = ('/' == from.at(0)) ? get_full_path(from) : from;
    auto const full_to = get_full_path(to);

    int const result = ::symlink(full_from.c_str(), full_to.c_str());
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::link(std::string const & old_path, std::string const & new_path)
{
    auto const from = get_full_path(old_path);
    auto const to = get_full_path(new_path);

    int const result = ::link(from.c_str(), to.c_str());
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::rename(std::string const & old_path, std::string const & new_path, int flags)
{
    auto const full_old = get_full_path(old_path);
    auto const full_new = get_full_path(new_path);

    int const result = ::renameat2(-1, full_old.c_str(), -1, full_new.c_str(), flags);
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::chmod(std::string const & path, mode_t mode)
{
    auto const full_path = get_target_path(path);

    int const result = ::chmod(full_path.c_str(), mode);
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::chown(std::string const & path, uid_t uid, gid_t gid)
{
    auto const full_path = get_target_path(path);

    int const result = ::chown(full_path.c_str(), uid, gid);
    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::truncate(std::string const & path, uint64_t size, uint64_t handle)
{
    auto const full_path = get_target_path(path);

    int result = 0;
    if (handle == webfuse::invalid_handle)
    {
        result = ::truncate(full_path.c_str(), size);
    }
    else
    {
        result = ::ftruncate(static_cast<int>(handle), size);
    }

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::fsync(std::string const & path, bool is_datasync, uint64_t handle)
{
    int result = 0;
    if (handle != webfuse::invalid_handle)
    {
        if (!is_datasync)
        {
            result = ::fsync(static_cast<int>(handle));
        }
        else
        {
            result = ::fdatasync(static_cast<int>(handle));
        }
    }
    // we do not sync files, which are not open

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::utimens(std::string const &path, struct timespec const tv[2], uint64_t handle)
{
    int result = 0;
    if (handle == webfuse::invalid_handle)
    {
        auto const full_path = get_target_path(path);
        result = ::utimensat(-1, full_path.c_str(), tv, 0);
    }
    else
    {
        result = ::futimens(static_cast<int>(handle), tv);
    }

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::open(std::string const & path, int flags, uint64_t & handle)
{
    auto const full_path = get_target_path(path);
    int const fd = ::open(full_path.c_str(), flags);
    if (0 <= fd)
    {
        handle = static_cast<int>(fd);
    }
    
    return (0 <= fd) ? 0 : -errno;
}

int provider_filesystem::mknod(std::string const & path, mode_t mode, dev_t rdev)
{
    auto const full_path = get_full_path(path);
    int const result = ::mknod(full_path.c_str(), mode, rdev);

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::create(std::string const & path, mode_t mode, uint64_t & handle)
{
    auto const full_path = get_target_path(path);
    int const fd = ::creat(full_path.c_str(), mode);
    if (0 <= fd)
    {
        handle = static_cast<int>(fd);
    }
    
    return (0 <= fd) ? 0 : -errno;
}

int provider_filesystem::release(std::string const & path, uint64_t handle)
{
    int result = 0;
    if (handle != webfuse::invalid_handle)
    {
        result = ::close(static_cast<int>(handle));
    }

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::unlink(std::string const & path)
{
    auto const full_path = get_full_path(path);
    int const result = ::unlink(full_path.c_str());

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::read(std::string const & path, char * buffer, size_t buffer_size, uint64_t offset, uint64_t handle)
{
    int result = -1;
    if (handle != webfuse::invalid_handle)
    {
        auto const full_path = get_target_path(path);
        int fd = ::open(full_path.c_str(), O_RDONLY);
        if (0 <= fd)
        {
            result = ::pread(fd, buffer, buffer_size, offset);
            ::close(fd);
        }
    }
    else
    {
        result = ::pread(static_cast<int>(handle), buffer, buffer_size, offset);
    }

    return (result >= 0) ? result : -errno;
}

int provider_filesystem::write(std::string const & path, char const * buffer, size_t buffer_size, uint64_t offset, uint64_t handle)
{
    int result = -1;
    if (handle == webfuse::invalid_handle)
    {
        auto const full_path = get_target_path(path);
        int fd = ::open(full_path.c_str(), O_WRONLY);
        if (0 <= fd)
        {
            result = ::pwrite(fd, buffer, buffer_size, offset);
            ::close(fd);
        }
    }
    else
    {
        result = ::pwrite(static_cast<int>(handle), buffer, buffer_size, offset);

    }

    return (result >= 0) ? result : -errno;
}

int provider_filesystem::mkdir(std::string const & path, mode_t mode)
{
    auto const full_path = get_full_path(path);
    int const result = ::mkdir(full_path.c_str(), mode);

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::readdir(std::string const & path, std::vector<std::string> & entries)
{
    auto const full_path = get_target_path(path);

    int result = 0;
    DIR * directory = opendir(full_path.c_str());
    if (NULL != directory)
    {
        dirent * entry = ::readdir(directory);
        while (entry != nullptr)
        {
            entries.push_back(std::string(entry->d_name));
            entry = ::readdir(directory);
        }
        closedir(directory);
    }
    else
    {
        result = -errno;
    }

    return result;
}

int provider_filesystem::rmdir(std::string const & path)
{
    auto const full_path = get_full_path(path);
    int const result = ::rmdir(full_path.c_str());

    return (result == 0) ? 0 : -errno;
}

int provider_filesystem::statfs(std::string const & path, struct statvfs * statistics)
{
    auto const full_path = get_target_path(path);
    int const result = ::statvfs(full_path.c_str(), statistics);

    return (result == 0) ? 0 : -errno;
}

std::string provider_filesystem::get_credentials()
{
    return  (!token_.empty()) ? token_ : getpass("credentials: ");
}


std::string provider_filesystem::get_full_path(std::string const & path)
{
    std::filesystem::path const full_path(base_path_ + path);
    auto const name = full_path.filename();
    if ((path.empty()) || (path == "/")) { return base_path_; }
    if ((name.empty()) || (name == ".") || (name == "..")) { return ""; }

    std::error_code error;
    auto const parent = std::filesystem::canonical(full_path.parent_path(), error);
    return ((!error) && (is_inside(parent.string()))) ? (parent / name).string() : "";
}

// for calls that follow a link in the last component
std::string provider_filesystem::get_target_path(std::string const & path)
{
    auto const full_path = get_full_path(path);
    std::error_code error;
    if (!std::filesystem::is_symlink(std::filesystem::symlink_status(full_path, error))) { return full_path; }

    auto const target = std::filesystem::canonical(full_path, error);
    return ((!error) && (is_inside(target.string()))) ? target.string() : "";
}

bool provider_filesystem::is_inside(std::string const & full_path) const
{
    return (base_path_ == "/") || (full_path == base_path_) ||
        (full_path.compare(0, base_path_.size() + 1, base_path_ + "/") == 0);
}

}