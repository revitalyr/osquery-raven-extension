#include <sstream>
#include <fstream>
#include <string>
#include <iostream>
#include <cstdlib>
#include <vector>
#include <cassert>
#include <unistd.h>
#include <dirent.h>
#include <strings.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/ptrace.h>
#include <sys/uio.h>
#include <sys/syscall.h>
#include <linux/auxvec.h>
#include <fcntl.h>
#include <pwd.h>

#include <boost/filesystem/operations.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/asio/thread_pool.hpp>
#include <boost/asio/post.hpp>
#include <thread>

#include "ram_dump.h"
#include "guards.h"

void read_mem(int mem_fd, unsigned long long saddr, unsigned long long eaddr, memcb_t const& f) {
    static const int pagesize = getpagesize();
    std::vector<char> buf(pagesize);
    for(auto p = saddr; p < eaddr; p += pagesize) {
        auto seeke = lseek(mem_fd, p, SEEK_SET);
        if (seeke != p) {
            std::cerr << "lseek(0x" << std::hex << p << ")" << " failed with err: " << errno << std::endl;
        } else {
            auto readed = read(mem_fd, buf.data(), pagesize);
            if (readed != pagesize) {
                std::cerr << "read(0x" << std::hex << p << ", " << std::dec << pagesize << ") failed, ret: " << readed << ", err: " << errno << std::endl;
            } else {
                assert(readed == pagesize);
                if (!f((unsigned long long)p, buf.data(), (DWORD) readed)) {
					//LOG(ERROR) << "Process memory dump aborted";
					return ;
				}
            }
        }
    }
}

int getpid(std::string const& ps) {
    int pid = 0;
    FILE* fp = popen(("pidof " + ps).c_str(), "r");
    std::vector<char> buf(1024);
    fread(buf.data(), 1, 1024, fp);
    pclose(fp);
    pid = std::atoi(buf.data());
    //std::cerr << "pid: " << pid << std::endl;
    return pid;
}

bool DumpProcessToCallback(std::string const& process_name, memcb_t const& f) {
    int pid = getpid(process_name);
    int mem_fd = open(("/proc/" + std::to_string(pid) + "/mem").c_str(), O_RDONLY);
    ptrace(PTRACE_ATTACH, pid, NULL, NULL);
    waitpid(pid, NULL, 0);

    std::ifstream inf("/proc/" + std::to_string(pid) + "/maps");
    std::string line;
    while (std::getline(inf, line)) {
        //std::cout << line << std::endl;
        std::string address = line.substr(0, line.find(" "));
        std::string addr1 = address.substr(0, line.find("-"));
        std::string addr2 = address.substr(line.find("-")+1);
        unsigned long long saddr = strtoull(addr1.c_str(), NULL, 16), eaddr = strtoull(addr2.c_str(), NULL, 16);
        //std::cout << std::hex << saddr << "-" << eaddr << "(" << eaddr - saddr << ")" << std::endl;
        read_mem(mem_fd, saddr, eaddr, f);
    }

    close(mem_fd);
    ptrace(PTRACE_DETACH, pid, NULL, NULL);
    return true;
}

bool is_numeric(const char* p) {
    for (; *p; p++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
    }
    return true;
}

static unsigned long long unhex(const char *cp) {
    unsigned long long ull = 0;
    for(;;){
        char c = *cp++;
        if(!( (c >= '0' && c <= '9') ||
              (c >= 'A' && c <= 'F') ||
              (c >= 'a' && c <= 'f') )) break;
        ull = (ull<<4) | (c - (c >= 'a' ? 'a'-10 : c >= 'A' ? 'A'-10 : '0'));
    }
    return ull;
}

std::string f2str(std::string const &fn) {
    if (fs::exists(fn)) {
        std::ifstream f(fn.c_str());
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }
    return std::string();
}

//
// read 16 bytes of auxv
// check [4],[5],[6],[7] bytes, if non-zero - it's 32-bit process
//
// https://unix.stackexchange.com/a/106235/280828
//
bool is_32bit(std::string const& proc_pid) {
    int fd = open((proc_pid + "/auxv").c_str(), O_RDONLY);
    if (fd == -1) {
        LOG(ERROR) << "open(" << proc_pid << "/auxv) failed with error: " << errno;
        return false;
    }
    destroy_guard fd_guard([fd](){
        close(fd);
    });
    char buf[16] = {0};
	auto ret = read(fd, buf, sizeof(buf));
	if (ret != sizeof(buf))
        return false;
    return (buf[4] && buf[5] && buf[6] && buf[7]);
}

void fill_proc_info(std::string const& proc_pid, virtual_info& vi) {
    // process_path
    char buf[PATH_MAX] = {'\0'};
    if (readlink((proc_pid + "/exe").c_str(), buf, PATH_MAX) == -1) {
        // read comm name then
        auto pn = f2str((proc_pid + "/comm").c_str());
        if (pn.length()) {
            vi.process_path = pn.substr(0, pn.length()-1);
        }
    } else {
        vi.process_path = buf;
    }
    // cmd_line
    auto cmdline = f2str(proc_pid + "/cmdline");
    if (cmdline.length()) {
        std::replace(cmdline.begin(), cmdline.end()-1, '\0', ' ');
        vi.cmd_line = cmdline;
    }
    // parent_process_name
    auto stat = f2str(proc_pid + "/stat");
    if (stat.length()) {
        std::vector<std::string> strs;
        boost::split(strs, stat, boost::is_any_of(" "));
        if (strs.size() >= 4) {
            auto ppn = f2str("/proc/" + strs[3] + "/comm");
            vi.parent_process_name = ppn.substr(0, ppn.length()-1);
        }
    }
    // user
    auto status = f2str(proc_pid + "/status");
    if (status.length()) {
        std::vector<std::string> strs;
        boost::split(strs, status, boost::is_any_of("\n"));
        if (strs.size() >= 9) {
            unsigned long real_uid = 0;
            sscanf(strs[8].c_str(), "Uid:\t%lu", &real_uid);
            auto *p = getpwuid(real_uid);
            if (p) {
                vi.user = p->pw_name;
            }
            // is_elevated
            vi.is_elevated = (real_uid == 0);
        }
    }
    // x86_64
    vi.x86_64 = !is_32bit(proc_pid);
}

inline long vm_read(pid_t pid, void* laddr, void *raddr, size_t len) {
    struct iovec local[1];
    local[0].iov_base = laddr;
    local[0].iov_len = len;

    struct iovec remote[1];
    remote[0].iov_base = raddr;
    remote[0].iov_len = len;

    unsigned long lcount = 1;
    unsigned long rcount = 1;
    unsigned long flags = 0;

    return syscall(SYS_process_vm_readv, pid, local, lcount, remote, rcount, flags);
}

bool DumpProcessToCallback2(std::string const& process_name, memcb2_t const& f) {

    boost::asio::thread_pool pool(std::thread::hardware_concurrency());

    for(fs::directory_iterator p("/proc"), end; p != end; ++p) {
        std::string proc_pid_full = p->path().string();
        std::string proc_pid_fn = p->path().filename().string();
        std::string proc_pid_name = f2str(proc_pid_full + "/comm");
        if (is_numeric(proc_pid_fn.c_str()) &&
            (process_name.empty() || (proc_pid_name.length() && strncasecmp(process_name.c_str(), proc_pid_name.c_str(),
             std::min(process_name.length(), proc_pid_name.length()-1)) == 0)))
        {
            auto pid = atoi(proc_pid_fn.c_str());
            if (pid == getpid()) {
                // skip self
                continue;
            }
			boost::asio::post(pool, [proc_pid_full, proc_pid_fn, proc_pid_name, pid, f] {
                virtual_info vi = {0};
                vi.process_name = proc_pid_name.substr(0, proc_pid_name.length()-1);
                vi.pid = pid;
                fill_proc_info(proc_pid_full, vi);
                //LOG(INFO) << vi.pid << " " << vi.process_name;
                std::string maps_path = proc_pid_full + "/maps";
                std::ifstream maps_fs(maps_path, std::ios_base::binary);
                if (!maps_fs) {
                    LOG(ERROR) << "open(" << maps_path << ") failed with error: " << errno;
                    return;
                }

                std::vector<char> buf(READ_BUF_SIZE);
                std::string line;
                while (std::getline(maps_fs, line)) {
                    //LOG(INFO) << "readed(" << proc_pid_fn << "): " << line;
                    auto n1 = line.find_first_of(" ");
                    if (n1 == line.npos) {
                        continue;
                    }
                    // 55f835607000-55f835634000
                    unsigned long long addr_start = 0, addr_end = 0;
                    {
                        auto s = line.substr(0, n1);
                        auto n = s.find_first_of('-');
                        if (n == std::string::npos) {
                            continue;
                        }
                        char *addr_str = s.data();
                        addr_str[n] = '\0';
                        addr_start = unhex(addr_str);
                        addr_end   = unhex(addr_str + n + 1);
                    }
                    // /usr/lib/x86_64-linux-gnu/ld-2.30.so
                    std::string desc;
                    {
                        auto n2 = line.rfind(' ');
                        if (n2 == line.npos) {
                            continue;
                        }
                        if (line[n2+1] == '/' || line[n2+1] == '[') {
                            desc = line.substr(n2+1);
                        }
                    }
                    //LOG(INFO) << std::hex << "0x" << addr_start << "-0x" << addr_end << std::dec << " " << desc;
                    vi.module_path = desc;

                    auto addr = addr_start;
                    size_t to_read = addr_end - addr_start;
                    while (to_read) {
                        // read mem
                        auto sz = std::min(buf.size(), to_read);
                        auto nread = vm_read((pid_t) pid, buf.data(), (void*) addr, sz);
                        if (nread == -1) {
                            //LOG(ERROR) << "process_vm_read(" << vi.pid << ", 0x" << std::hex << addr << std::dec << ", " << sz << ") failed with error: " << errno;
                            break;
                        }

                        if (!f(addr_start, buf.data(), (DWORD) nread, vi)) {
                            LOG(ERROR) << "Process memory dump aborted";
                            return;
                        }
                        addr += nread;
                        to_read -= nread;
                    }
                }
            });
        }
    }
	pool.join();
	return true;
}
