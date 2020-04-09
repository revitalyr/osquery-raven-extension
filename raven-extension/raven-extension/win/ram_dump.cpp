#include "stdafx.h"

#include <Psapi.h>

#include "winpmem.h"
#include "guards.h"
#include "ram_dump.h"

std::string GetLastErrorMessage()
{
	DWORD errCode = GetLastError();
	char buffer[MAX_PATH + 1];
	TCHAR* err = NULL;
	if (!FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
		NULL, errCode, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US),
		(LPTSTR)&err, 0, NULL))
	{
		return "";
	}
	strncpy(buffer, err, MAX_PATH);
	LocalFree(err);
	return "(" + std::to_string(errCode) + ") " + std::string(buffer);
}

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
		LOG(ERROR) << "CreateService() failed with error " << GetLastErrorMessage();
		return false;
	}
	destroy_guard service_destroyer([&service]() {
		CloseServiceHandle(service);
	});

	if (!StartService(service, 0, NULL)) {
		if (GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
			LOG(ERROR) << "StartService() failed with error " << GetLastErrorMessage();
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
	destroy_guard scm_destroyer([&scm]() {
		CloseServiceHandle(scm);
	});

	SC_HANDLE service = OpenServiceW(scm, PMEM_SERVICE_NAME, SERVICE_ALL_ACCESS);

	if (service) {
		SERVICE_STATUS ServiceStatus;
		if (!ControlService(service, SERVICE_CONTROL_STOP, &ServiceStatus)) {
			LOG(ERROR) << "ControlService() failed with error " << GetLastErrorMessage();
		}

		if (!DeleteService(service)) {
			LOG(ERROR) << "DeleteService() failed with error " << GetLastErrorMessage();
		}

		CloseServiceHandle(service);
	}
}

DWORD g_dwPageSize = 0;

static DWORD _GetSystemArch() {
	SYSTEM_INFO sys_info;
	ZeroMemory(&sys_info, sizeof(sys_info));
	GetNativeSystemInfo(&sys_info);
	g_dwPageSize = sys_info.dwPageSize;
	return sys_info.wProcessorArchitecture;
}

static bool DumpMemoryToCallback(HANDLE fd, unsigned __int64 start, unsigned __int64 end, memcb_t const& cb)
{
	LARGE_INTEGER large_start;
	const auto buffer_size_orig{ 32 * 1024 * 1024 }; // 32 Mb
	size_t buffer_size = buffer_size_orig;
	size_t bytes_read_wo_errors = 0;
	std::vector<char> buf(buffer_size, '\0');

	while (start < end) {

		large_start.QuadPart = start;

		if (!SetFilePointerEx(fd, large_start, NULL, FILE_BEGIN)) {
			LOG(ERROR) << L"Failed to seek in the pmem device: " << GetLastError() << std::endl;;
			return false;
		}

		DWORD to_read = (DWORD)std::min(buffer_size, (size_t)(end - start));
		DWORD bytes_read = 0;

		if (!ReadFile(fd, buf.data(), to_read, &bytes_read, NULL) || bytes_read != to_read) {
			LOG(ERROR) << L"ReadFile(" << to_read << L", " << bytes_read << L"), start 0x" << std::hex << start << ", end 0x" << end << " failed: "
				<< GetLastError() << std::dec << std::endl;
			bytes_read_wo_errors = 0;
			// if large buffer failed, switch to smallest possible
			if (buffer_size != g_dwPageSize) {
				buffer_size = g_dwPageSize;
				continue; // reread
			}
		}
		else {
			if (!cb(start, buf.data(), bytes_read)) {
				LOG(ERROR) << L"Memory dump aborted." << std::endl;;
				return false;
			}
			bytes_read_wo_errors += bytes_read;
		}

		// if we read a lot of data without errors
		if (buffer_size != buffer_size_orig &&
			bytes_read_wo_errors >= buffer_size_orig)
		{
			// restore large buffer
			buffer_size = buffer_size_orig;
		}

		start += to_read;
	}

	return true;
}

bool DumpMemoryToCallback(memcb_t const& cb)
{
	DWORD size = 0;
	PmemMemoryInfo info = { 0 };

	std::wstring device_urn = std::wstring(L"\\\\.\\") + PMEM_DEVICE_NAME;

	HANDLE fd = CreateFileW(device_urn.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (fd == INVALID_HANDLE_VALUE) {
		LOG(ERROR) << "Can not open device: " << GetLastErrorMessage();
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
		LOG(ERROR) << "Failed to set acquisition mode: " << GetLastErrorMessage();
		return false;
	}

	// Get the memory ranges.
	if (!DeviceIoControl(fd, PMEM_INFO_IOCTRL, NULL, 0, &info, sizeof(info), &size, NULL)) {
		LOG(ERROR) << "Failed to get memory geometry: " << GetLastErrorMessage();
		return false;
	}

	for (int i = 0; i < info.NumberOfRuns; i++) {
		if (!DumpMemoryToCallback(fd, info.Runs[i].start, info.Runs[i].start + info.Runs[i].length, cb)) {
			LOG(ERROR) << "CopyMemoryToFile() failed";
			return false;
		}
	}

	return true;
}

#ifdef DUMP_PROCESS
std::string GetProcessName(DWORD processID)
{
	char szProcessName[MAX_PATH] = "";
	HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processID);

	if (hProcess != NULL) {

		destroy_guard process_close([&hProcess]() {
			CloseHandle(hProcess);
		});

		HMODULE hMod;
		DWORD cbNeeded;
		if (EnumProcessModules(hProcess, &hMod, sizeof(hMod), &cbNeeded)) {
			GetModuleBaseName(hProcess, hMod, szProcessName, sizeof(szProcessName) / sizeof(TCHAR));
		}
	}
	return szProcessName;
}

void DumpProcessMemory(DWORD processID, memcb_t const& f)
{
	HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processID);
	if (hProcess != NULL) {
		destroy_guard process_close([&hProcess]() {
			CloseHandle(hProcess);
		});

		unsigned char* p = NULL;
		MEMORY_BASIC_INFORMATION info;

		for (p = NULL;
			VirtualQueryEx(hProcess, p, &info, sizeof(info)) == sizeof(info);
			p += info.RegionSize)
		{
			if (info.State == MEM_COMMIT &&
				(info.Type == MEM_MAPPED || info.Type == MEM_PRIVATE) &&
				!(info.Protect & 0x100))	//all pages that fail have protection bit PAGE_GUARD set (https://stackoverflow.com/questions/12122323/readprocessmemory-fails-on-some-pages-getlasterror-299)
			{
				std::vector<char> buffer;
				SIZE_T bytes_read;

				buffer.resize(info.RegionSize);
				if (ReadProcessMemory(hProcess, p, &buffer[0], info.RegionSize, &bytes_read)) {
					buffer.resize(bytes_read);
					if (!f((unsigned __int64)p, buffer.data(), (DWORD)buffer.size())) {
						LOG(ERROR) << "Process memory dump aborted";
						return;
					}
				}
				else {
					LOG(ERROR) << "ReadProcessMemory has failed. Error: " << GetLastErrorMessage();
				}
			}
		}
	}
	else {
		LOG(ERROR) << "OpenProcess has failed (processID=" << processID << "). Error: " << GetLastErrorMessage();
	}
}

bool DumpProcessToCallback(std::string const& process_name, memcb_t const& f)
{
	DWORD aProcesses[1024], cbNeeded, cProcesses;
	unsigned int i;

	if (!EnumProcesses(aProcesses, sizeof(aProcesses), &cbNeeded)) {
		return false;
	}

	cProcesses = cbNeeded / sizeof(DWORD);

	for (i = 0; i < cProcesses; i++) {
		if (aProcesses[i] != 0) {
			if (_stricmp(GetProcessName(aProcesses[i]).c_str(), process_name.c_str()) == 0) {
				DumpProcessMemory(aProcesses[i], f);
				return true;
			}
		}
	}

	return false;
}

#endif
