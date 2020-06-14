#include <sstream>
#include <fstream>
#include <string>
#include <iostream>
#include <cstdlib>
#include <vector>
#include <cassert>
#include <unistd.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/ptrace.h>

#include "ram_dump.h"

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

bool DumpProcessToCallback2(std::string const& process_name, memcb2_t const& f) {
	// TODO
	return false;
}
