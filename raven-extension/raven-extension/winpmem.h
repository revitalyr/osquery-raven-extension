#pragma once

#include <winioctl.h>

#define PMEM_DEVICE_NAME L"pmem"
#define PMEM_SERVICE_NAME L"pmem"

// ioctl to get memory ranges from our driver.
#define PMEM_CTRL_IOCTRL CTL_CODE(0x22, 0x101, 0, 3)
#define PMEM_WRITE_ENABLE CTL_CODE(0x22, 0x102, 0, 3)
#define PMEM_INFO_IOCTRL CTL_CODE(0x22, 0x103, 0, 3)

// Available modes
#define PMEM_MODE_IOSPACE 0
#define PMEM_MODE_PHYSICAL 1
#define PMEM_MODE_PTE 2
#define PMEM_MODE_PTE_PCI 3

#define PMEM_MODE_AUTO 99

#pragma pack(push, 1)

struct PHYSICAL_MEMORY_RANGE {
	uint64_t start;
	uint64_t length;
};

struct PmemMemoryInfo {
	uint64_t CR3;
	uint64_t NtBuildNumber;  // Version of this kernel.
	uint64_t KernBase;  // The base of the kernel image.
	uint64_t KDBG;  // The address of KDBG

					// Support up to 32 processors for KPCR.
	uint64_t KPCR[32];

	uint64_t PfnDataBase;
	uint64_t PsLoadedModuleList;
	uint64_t PsActiveProcessHead;

	// The address of the NtBuildNumber integer - this is used to find the kernel
	// base quickly.
	uint64_t NtBuildNumberAddr;

	// As the driver is extended we can add fields here maintaining
	// driver alignment..
	uint64_t Padding[0xfe];

	uint64_t NumberOfRuns;

	// A Null terminated array of ranges.
	PHYSICAL_MEMORY_RANGE Runs[100];
};

#pragma pack(pop)

