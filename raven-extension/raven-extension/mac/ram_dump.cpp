#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>
#include <iostream>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/vm_map.h>
#include <IOKit/kext/KextManager.h>
#include <boost/filesystem.hpp>
#include "guards.h"
#include "ram_dump.h"
#include "pmem_common.h"

#define MINIMUM_PMEM_API_VERSION 2

namespace fs = boost::filesystem;
using FilePath = fs::path;

FilePath g_unpackedPath;

bool InstallDriver(FilePath const& path)
{
    // unpack zip
    FilePath bundle(path);
    bundle.replace_extension();

    std::string cmd = "/usr/bin/unzip -o -d " + path.parent_path().string() + " " + path.string() +
        " && chown -R root:wheel " + bundle.string();

    int ret = system(cmd.c_str());
    if (ret != 0) {
        LOG(ERROR) << "system(" << cmd << ") failed with status " << ret;
        return false;
    }

    g_unpackedPath = bundle;

    CFStringRef km_path = CFStringCreateWithCString(kCFAllocatorDefault, bundle.c_str(),
                                                    kCFStringEncodingUTF8);
    CFURLRef km_url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, km_path,
                                                    kCFURLPOSIXPathStyle, true);
    OSReturn status  = KextManagerLoadKextWithURL(km_url, NULL);
    return (status == kOSReturnSuccess);
}

void UninstallDriver()
{
    CFStringRef pmem_id = CFStringCreateWithCString(kCFAllocatorDefault, "com.google.MacPmem",
                                                    kCFStringEncodingUTF8);
    OSReturn status  = KextManagerUnloadKextWithIdentifier(pmem_id);
    if (status != kOSReturnSuccess) {
        LOG(ERROR) << "KextManagerUnloadKextWithIdentifier() failed with status " << status;
    }

    if (!g_unpackedPath.empty()) {
        std::string cmd = "/bin/rm -rf " + g_unpackedPath.string();

        int ret = system(cmd.c_str());
        if (ret != 0) {
            LOG(ERROR) << "system(" << cmd << ") failed with status " << ret;
        }
    }
}

class PmemMetadata {
protected:
    std::vector<uint8_t> buf_;

public:
    explicit PmemMetadata() {}

    int LoadMetadata();
    pmem_meta_t *get_meta();
    size_t get_meta_size();
    std::vector<pmem_meta_record_t> get_records();

    bool efi_readable(EFI_MEMORY_TYPE type) {
        return (type == EfiLoaderCode ||
                type == EfiLoaderData ||
                type == EfiBootServicesCode ||
                type == EfiBootServicesData ||
                type == EfiRuntimeServicesCode ||
                type == EfiRuntimeServicesData ||
                type == EfiConventionalMemory ||
                type == EfiACPIReclaimMemory ||
                type == EfiACPIMemoryNVS ||
                type == EfiPalCode);
    }
};

int PmemMetadata::LoadMetadata() {

    size_t metalen = buf_.size();
    pmem_meta_t *meta = get_meta();

    // Get the required size of the meta struct (it varies).
    int error = sysctlbyname(PMEM_SYSCTL_NAME, 0, &metalen, 0, 0);
    if (error == -1) {
        return -1;
    }

    // Allocate the required number of bytes.
    buf_.resize(metalen);
    meta = get_meta();

    error = sysctlbyname(PMEM_SYSCTL_NAME, meta, &metalen, 0, 0);
    // We need at least one struct full of data.
    if (error == 0 && metalen > sizeof(pmem_meta_t)) {
        return 0;
    }

    if (meta->pmem_api_version != MINIMUM_PMEM_API_VERSION) {
        LOG(ERROR) << "Pmem driver version incompatible. Reported " << meta->pmem_api_version << " required: "
            << static_cast<int>(MINIMUM_PMEM_API_VERSION);
        return -1;
    }

    return 0;
}

pmem_meta_t *PmemMetadata::get_meta() {
    return reinterpret_cast<pmem_meta_t *>(&buf_[0]);
}

// Extracting records from the pmem_meta_t struct is pretty tricky
// since it is a variable length struct. We just copy them into a
// vector so we can iterate over them easier.
std::vector<pmem_meta_record_t> PmemMetadata::get_records() {
    std::vector<pmem_meta_record_t> result;
    pmem_meta_t *meta = get_meta();
    size_t meta_size = get_meta_size();
    size_t meta_index = meta->records_offset;

    for (int i=0; i< meta->record_count; i++) {
        // Cast the record and watch out for overflow.
        if (meta_index + sizeof(pmem_meta_record_t) > meta_size)
            break;

        pmem_meta_record_t *record = reinterpret_cast<pmem_meta_record_t *>
        (reinterpret_cast<char *>(meta) + meta_index);

        result.push_back(*record);
        meta_index += record->size;
    }

    return result;
}

size_t PmemMetadata::get_meta_size() {
    return buf_.size();
};

static bool DumpMemoryToCallback(int mem_fd, unsigned long long start, unsigned long long end, memcb_t const& f)
{
    const size_t buffer_size = 10 * 1024 * 1024; // 10 Mb
    std::vector<uint8_t> buffer(buffer_size);
    while (start < end) {
        off_t off = start;
        if (lseek(mem_fd, off, SEEK_SET) == -1) {
            LOG(ERROR) << "lseek() failed with error " << errno;
            return false;
        }
        size_t to_read = (size_t) std::min<size_t>(buffer_size, end - start);
        ssize_t readed = read(mem_fd, buffer.data(), to_read);
        if (readed == -1 || readed != to_read) {
            LOG(ERROR) << "read() failed with error " << errno;
            return false;
        }

        if (!f(start, buffer.data(), readed)) {
            LOG(ERROR) << "Memory dump aborted";
            return false;
        }
        start += to_read;
    }
    return true;
}

bool DumpMemoryToCallback(memcb_t const& f)
{
    int mem_fd = open("/dev/pmem", O_RDONLY);
    if (mem_fd == -1) {
        LOG(ERROR) << "open() failed with error " << errno;
        return false;
    }
	destroy_guard fd_dest([&mem_fd]() {
        close(mem_fd);
    });

    PmemMetadata metadata;
    metadata.LoadMetadata();

    size_t total_len = 0;
    for (auto record: metadata.get_records()) {
        if (record.type == pmem_efi_range_type && metadata.efi_readable(record.efi_range.efi_type)) {
            if (!DumpMemoryToCallback(mem_fd, record.efi_range.start, record.efi_range.start + record.efi_range.length, f)) {
                LOG(ERROR) << "DumpRecordToCallback failed";
                return false;
            }
            total_len += record.efi_range.length;
        }
    }

    return true;
}

int getpid(std::string const& ps) {
    int pid = 0;
    FILE* fp = popen(("pgrep " + ps).c_str(), "r");
    std::vector<char> buf(1024);
    fread(buf.data(), 1, 1024, fp);
    pclose(fp);
    pid = std::atoi(buf.data());
    std::cerr << "pid: " << pid << std::endl;
    return pid;
}

bool DumpProcessToCallback(std::string const& process_name, memcb_t const& f) {
    int pid = getpid(process_name);

    task_t task = 0;
    kern_return_t kret = task_for_pid(mach_task_self(), pid, &task);
    if (kret != KERN_SUCCESS) {
        LOG(ERROR) << "task_for_pid failed: " << mach_error_string(kret);
        return false;
    }

    mach_vm_address_t addr = 1;
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object_name;

    while (1) {
        kret = mach_vm_region(task, &addr, &size, VM_REGION_BASIC_INFO, (vm_region_info_t) &info, &count, &object_name);
        if (kret != KERN_SUCCESS) {
            //LOG(ERROR) << "mach_vm_region failed with error: " << kret << " - " << mach_error_string(kret);
            break;
        } else {
            pointer_t data;
            uint32_t data_count;
            kret = vm_read(task, addr, size, &data, &data_count);
            if (kret) {
                //LOG(ERROR) << "Unable to read target task's memory at 0x" << std::hex << addr << " (" << std::dec << size << "): " << kret << " - " << mach_error_string(kret);
            } else {
                if (size != data_count) {
                    printf("wrong size: %u != %u\n", size, data_count);
                }
                if (!f((unsigned long long)addr, (void*) data, (DWORD) data_count)) {
                    //LOG(ERROR) << "Process memory dump aborted";
                    return false;
                }
                kret = vm_deallocate(mach_task_self(), data, data_count);
                if (kret) {
                    printf("vm_deallocate %p %u failed with error: 0x%x\n", data, data_count, kret);
                }
            }
        }
        addr += size;
    }
    return true;
}
