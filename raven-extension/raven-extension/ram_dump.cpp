#include "stdafx.h"

#include <osquery/sdk.h>
#include <osquery/system.h>

#include "winpmem.h"
#include "guards.h"

bool InstallDriver(FilePath const& winpmem)
{
	SC_HANDLE scm = OpenSCManager(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
	if (!scm) {
		LOG(ERROR) << "Can not open SCM. Are you administrator?";
		return false;
	}
	destroy_guard scm_destroyer([&scm]() {
		CloseServiceHandle(scm);
	});

	// First try to create the service.
	SC_HANDLE service = CreateServiceW(
		scm,
		PMEM_SERVICE_NAME,
		PMEM_SERVICE_NAME,
		SERVICE_ALL_ACCESS,
		SERVICE_KERNEL_DRIVER,
		SERVICE_DEMAND_START,
		SERVICE_ERROR_NORMAL,
		winpmem.wstring().c_str(),
		NULL,
		NULL,
		NULL,
		NULL,
		NULL);

	// Maybe the service is already there - try to open it instead.
	if (GetLastError() == ERROR_SERVICE_EXISTS) {
		service = OpenServiceW(scm, PMEM_SERVICE_NAME,
			SERVICE_ALL_ACCESS);
	}
	if (!service) {
		return false;
	}
	destroy_guard service_destroyer([&service]() {
		CloseServiceHandle(service);
	});

	if (!StartService(service, 0, NULL)) {
		if (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
			LOG(ERROR) << "StartService() failed with error " << GetLastError();
			return false;
		}
	}

	return true;
}

void UninstallDriver()
{
	SC_HANDLE scm = OpenSCManager(NULL, NULL, SC_MANAGER_CREATE_SERVICE);

	if (!scm) {
		return;
	}

	SC_HANDLE service = OpenServiceW(scm, PMEM_SERVICE_NAME, SERVICE_ALL_ACCESS);

	if (service) {
		SERVICE_STATUS ServiceStatus;
		ControlService(service, SERVICE_CONTROL_STOP, &ServiceStatus);
	}

#ifdef NDEBUG
	DeleteService(service);
#endif
	CloseServiceHandle(service);
}

static DWORD _GetSystemArch() {
	SYSTEM_INFO sys_info;
	ZeroMemory(&sys_info, sizeof(sys_info));
	GetNativeSystemInfo(&sys_info);
	return sys_info.wProcessorArchitecture;
}

static bool DumpMemoryToCallback(HANDLE fd, unsigned __int64 start, unsigned __int64 end, std::function<bool(char* mem_data, DWORD mem_bytes)> const& f)
{
	LARGE_INTEGER large_start;
	size_t buffer_size_ = 1 * 1024 * 1024; // 1 Mb
	std::vector<char> buffer_(buffer_size_);

	while (start < end) {
		
		large_start.QuadPart = start;

		if (SetFilePointerEx(fd, large_start, NULL, FILE_BEGIN) == 0xFFFFFFFF) {
			LOG(ERROR) << "Failed to seek in the pmem device";
			return false;
		};

		DWORD to_read = (DWORD) std::min(buffer_size_, (size_t)(end - start));
		DWORD bytes_read = 0;

		if (!ReadFile(fd, buffer_.data(), to_read, &bytes_read, NULL) || bytes_read != to_read) {
			LOG(ERROR) << "Failed to Read memory";
			return false;
		};

		if (!f(buffer_.data(), bytes_read)) {
			LOG(ERROR) << "Memory dump aborted";
			return false;
		};

		start += to_read;
	}

	return true;
}

bool DumpMemoryToCallback(std::function<bool(char* mem_data, DWORD mem_bytes)> const& f)
{
	DWORD size = 0;
	PmemMemoryInfo info = { 0 };

	std::wstring device_urn = std::wstring(L"\\\\.\\") + PMEM_DEVICE_NAME;

	HANDLE fd = CreateFileW(device_urn.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (fd == INVALID_HANDLE_VALUE) {
		LOG(ERROR) << "Can not open device";
		return false;
	}
	destroy_guard fd_dest([&fd]() {
		CloseHandle(fd);
	});

	// Set the acquisition mode.
	DWORD acquisition_mode = (_GetSystemArch() == PROCESSOR_ARCHITECTURE_AMD64) ? PMEM_MODE_PTE : PMEM_MODE_PHYSICAL;

	// Set the acquisition mode.
	if (!DeviceIoControl(fd, PMEM_CTRL_IOCTRL, &acquisition_mode,
		sizeof(acquisition_mode), NULL, 0, &size, NULL))
	{
		LOG(ERROR) << "Failed to set acquisition mode: " << GetLastError();
		return false;
	}

	// Get the memory ranges.
	if (!DeviceIoControl(fd, PMEM_INFO_IOCTRL, NULL, 0, &info, sizeof(info), &size, NULL)) {
		LOG(ERROR) << "Failed to get memory geometry: " << GetLastError();
		return false;
	}

	for (int i = 0; i < info.NumberOfRuns; i++) {
		if (!DumpMemoryToCallback(fd, info.Runs[i].start, info.Runs[i].start + info.Runs[i].length, f)) {
			LOG(ERROR) << "CopyMemoryToFile() failed";
			return false;
		}
	}

	return true;
}
