#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "Utils.h"

#ifdef RAVEN_STANDALONE

#if defined(__linux__) || defined(__APPLE__)

std::string write_lib(std::string const& name, void *data, size_t size)
{
    std::string t = "/tmp/" + name;
    int fd = open(t.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC, 0755);
    if (fd == -1) {
        return "";
    }
    auto ret = write(fd, data, size);
    close(fd);
    assert(ret == size);
	return t;
}

std::string get_file_name(std::string const& name)
{
    size_t i = name.rfind("/");
    assert(i != name.npos);
    return name.substr(i+1, name.length()-i-2);
}

#endif // __linux__ || __APPLE__

#endif // RAVEN_STANDALONE

