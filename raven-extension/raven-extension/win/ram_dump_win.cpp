#include "stdafx.h"

#include <Psapi.h>
#include <tlhelp32.h>
#include <winternl.h>

#include <boost/asio/thread_pool.hpp>
#include <boost/asio/post.hpp>
#include <thread>

#include "winpmem.h"
#include "guards.h"
#include "ram_dump.h"
#include "helpers.h"

std::string GetLastErrorMessage()
{
	DWORD errCode = GetLastError();
	char buffer[MAX_PATH + 1];
	CHAR* err = NULL;
	if (!FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
		NULL, errCode, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US),
		(LPSTR)&err, 0, NULL))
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
			LOG(ERROR) << "Failed to seek in the pmem device: " << GetLastError() << std::endl;
			return false;
		}

		DWORD to_read = (DWORD)std::min(buffer_size, (size_t)(end - start));
		DWORD bytes_read = 0;

		if (!ReadFile(fd, buf.data(), to_read, &bytes_read, NULL) || bytes_read != to_read) {
			LOG(INFO) << "ReadFile(" << to_read << ", " << bytes_read << "), start 0x" << std::hex << start << ", end 0x" << end << " failed: "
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
				LOG(ERROR) << "Memory dump aborted." << std::endl;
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
			GetModuleBaseNameA(hProcess, hMod, szProcessName, sizeof(szProcessName));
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
			if (process_name.empty() || _stricmp(GetProcessName(aProcesses[i]).c_str(), process_name.c_str()) == 0) {
				DumpProcessMemory(aProcesses[i], f);
				if (!process_name.empty())
					return true;
			}
		}
	}

	return true;
}

std::vector<MODULEENTRY32> GetProcessModules(DWORD dwPID)
{
	HANDLE hModuleSnap = INVALID_HANDLE_VALUE;
	std::vector<MODULEENTRY32> modules;
	MODULEENTRY32 me32;
	me32.dwSize = sizeof(MODULEENTRY32);

	hModuleSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, dwPID);
	if (hModuleSnap == INVALID_HANDLE_VALUE) {
		LOG(ERROR) << "CreateToolhelp32Snapshot failed with error:" << GetLastErrorMessage();
		return modules;
	}
	destroy_guard hModuleSnapGuard([&hModuleSnap]() {
		CloseHandle(hModuleSnap);
	});

	for (BOOL res = Module32First(hModuleSnap, &me32); res; res = Module32Next(hModuleSnap, &me32)) {
		modules.push_back(me32);
	}

	std::sort(modules.begin(), modules.end(), [](MODULEENTRY32 const& a, MODULEENTRY32 const& b) -> bool {
		return a.modBaseAddr < b.modBaseAddr;
	});

	for (auto i : modules) {
		LOG(ERROR) << i.szModule << ": 0x" << std::hex << (SIZE_T*)i.modBaseAddr << std::dec << " " << i.modBaseSize;
	}

	return modules;
}

std::vector<std::pair<std::string, std::string>> g_pathKernel2User;

void PrepareKernelPathToUserPath() {
	g_pathKernel2User.clear();
	std::vector<char> temp(512, '\0');
	if (GetLogicalDriveStringsA(temp.size()-1, temp.data())) {
		char szName[MAX_PATH];
		char szDrive[3] = " :";
		auto p = temp.data();

		do {
			*szDrive = *p;

			if (QueryDosDeviceA(szDrive, szName, MAX_PATH)) {
				g_pathKernel2User.push_back(
					std::make_pair(std::string(szName), szDrive));
			}
			while (*p++);
		} while (*p);
	}
}

std::string LookupForModulePath(HANDLE hProcess, void* p, SIZE_T /*size*/)
{
	std::string mod_name;
	char pszFilename[MAX_PATH + 1] = { 0 };
	if (!GetMappedFileNameA(hProcess, p, pszFilename, MAX_PATH)) {
		return mod_name;
	}

	for (auto const& i : g_pathKernel2User) {
		if (strnicmp(i.first.c_str(), pszFilename, std::min(i.first.length(), strlen(pszFilename))) == 0) {
			mod_name = pszFilename;
			mod_name.replace(0, i.first.length(), i.second.c_str());
			break;
		}
	}

	return mod_name;
}

/**
 * All of these structs are needed to interface with
 * the NtQueryInformationProcess function, which is leveraged
 * to get the CommandLine data for a process invocation.
 */
typedef NTSTATUS(NTAPI* NtQueryInformationProcessPtr)(
	IN HANDLE ProcessHandle,
	IN unsigned long ProcessInformationClass,
	OUT PVOID ProcessInformation,
	IN ULONG ProcessInformationLength,
	OUT PULONG ReturnLength OPTIONAL);

typedef ULONG(NTAPI* RtlNtStatusToDosErrorPtr)(NTSTATUS Status);

NtQueryInformationProcessPtr kNtQueryInformationProcess = nullptr;

RtlNtStatusToDosErrorPtr kRtlNtStatusToDosError = nullptr;

const unsigned long kMaxPathSize = 0x1000;

bool getProcessCommandLineLegacy(HANDLE proc,
	std::string& out,
	const unsigned long pid) {
	PROCESS_BASIC_INFORMATION pbi;
	unsigned long len{ 0 };
	NTSTATUS status = kNtQueryInformationProcess(
		proc, ProcessBasicInformation, &pbi, sizeof(pbi), &len);

	SetLastError(kRtlNtStatusToDosError(status));
	if (NT_ERROR(status) || !pbi.PebBaseAddress) {
		LOG(ERROR) << "NtQueryInformationProcess failed for " +
			std::to_string(pid) + " with " + std::to_string(status);
		return false;
	}

	size_t bytes_read = 0;
	PEB peb;
	if (!ReadProcessMemory(proc, pbi.PebBaseAddress, &peb, sizeof(peb), &bytes_read)) {
		LOG(ERROR) << "Reading PEB failed for " + std::to_string(pid) +
			" with " + std::to_string(status);
		return false;
	}

	RTL_USER_PROCESS_PARAMETERS upp;
	if (!ReadProcessMemory(proc, peb.ProcessParameters, &upp, sizeof(upp), &bytes_read)) {
		LOG(ERROR) << "Reading USER_PROCESS_PARAMETERS failed for " +
			std::to_string(pid);
		return false;
	}

	std::vector<wchar_t> command_line(kMaxPathSize, 0x0);
	SecureZeroMemory(command_line.data(), kMaxPathSize);
	if (!ReadProcessMemory(proc,
		upp.CommandLine.Buffer,
		command_line.data(),
		upp.CommandLine.Length,
		&bytes_read))
	{
		LOG(ERROR) << "Failed to read command line for " +
			std::to_string(pid);
		return false;
	}
	out = string_utils::from_unicode(command_line.data()).c_str();
	return true;
}

// On windows 8.1 and later, there's an enum for commandline
bool getProcessCommandLine(HANDLE& proc,
	std::string& out,
	const unsigned long pid) {
	if (kNtQueryInformationProcess == nullptr) {
		LOG(ERROR) << "Failed to resolve NtQueryInformationProcess with " +
			std::to_string(GetLastError());
		return false;
	}

	unsigned long size_out = 0;
	PROCESS_BASIC_INFORMATION proc_info;
	SecureZeroMemory(&proc_info, sizeof(PROCESS_BASIC_INFORMATION));

	// See the Process Hacker implementation for more details on the hard coded 60
	// https://github.com/processhacker/processhacker/blob/master/phnt/include/ntpsapi.h#L160
	auto ret = kNtQueryInformationProcess(proc, 60, NULL, 0, &size_out);

	if (ret != (NTSTATUS)0x80000005L/*STATUS_BUFFER_OVERFLOW*/ && ret != (NTSTATUS)0xC0000023L/*STATUS_BUFFER_TOO_SMALL*/ &&
		ret != (NTSTATUS)0xC0000004L/*STATUS_INFO_LENGTH_MISMATCH*/) {
		LOG(ERROR) << "NtQueryInformationProcess failed for " +
			std::to_string(pid) + " with " +
			std::to_string(ret);
		return false;
	}

	std::vector<char> cmdline(size_out, 0x0);
	ret =
		kNtQueryInformationProcess(proc, 60, cmdline.data(), size_out, &size_out);

	if (!NT_SUCCESS(ret)) {
		LOG(ERROR) << "NtQueryInformationProcess failed for " +
			std::to_string(pid) + " with " +
			std::to_string(ret);
		return false;
	}
	auto ustr = reinterpret_cast<PUNICODE_STRING>(cmdline.data());
	out = string_utils::from_unicode(WideString(ustr->Buffer));
	return true;
}

bool genProcessUserTokenInfo(HANDLE& proc, std::string& user) {
	// Get the process UID and GID from its SID
	HANDLE tok = nullptr;
	std::vector<char> tok_user(sizeof(TOKEN_USER), 0x0);

	auto ret = OpenProcessToken(proc, TOKEN_READ, &tok);
	destroy_guard tok_guard([&tok]() {
		if (tok != nullptr) {
			CloseHandle(tok);
		}
	});
	long elevated = 0;
	if (ret != 0 && tok != nullptr) {
		unsigned long tokOwnerBuffLen;
		ret = GetTokenInformation(tok, TokenUser, nullptr, 0, &tokOwnerBuffLen);
		if (ret == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
			tok_user.resize(tokOwnerBuffLen);
			ret = GetTokenInformation(
				tok, TokenUser, tok_user.data(), tokOwnerBuffLen, &tokOwnerBuffLen);
		}
		SID_NAME_USE sidNameUse = SidTypeUnknown;
		DWORD cchName(0), cchDomain(0);
		ret = LookupAccountSidA(NULL, reinterpret_cast<TOKEN_USER*>(tok_user.data())->User.Sid, NULL, &cchName, NULL, &cchDomain, &sidNameUse);
		if (ret == 0 && GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
			LOG(INFO) << "LookupAccountSidA failed with error: " << GetLastError();
			return false;
		}
		std::vector<char> cName(cchName, '\0');
		std::vector<char> cDomain(cchDomain, '\0');
		ret = LookupAccountSidA(NULL, reinterpret_cast<TOKEN_USER*>(tok_user.data())->User.Sid, cName.data(), &cchName, cDomain.data(), &cchDomain, &sidNameUse);
		if (ret == 0) {
			LOG(INFO) << "LookupAccountSidA failed with error: " << GetLastError();
			return false;
		}

		user = std::string(cDomain.data()) + std::string("\\") + std::string(cName.data());

		// Check if the process is using an elevated token
		TOKEN_ELEVATION elevation;
		DWORD cb_size = sizeof(TOKEN_ELEVATION);
		if (GetTokenInformation(tok,
			TokenElevation,
			&elevation,
			sizeof(TOKEN_ELEVATION),
			&cb_size))
		{
			elevated = elevation.TokenIsElevated;
		}
	}
	return (elevated > 0);
}

std::string getProcessPath(HANDLE& proc)
{
	std::string path;
	auto out = kMaxPathSize;
	std::vector<WCHAR> wpath(kMaxPathSize, 0x0);
	SecureZeroMemory(wpath.data(), kMaxPathSize);
	auto ret = QueryFullProcessImageNameW(proc, 0, wpath.data(), &out);
	if (ret) {
		path = string_utils::from_unicode(WideString(wpath.data()));
	}
	return path;
}

std::string getProcessPath(DWORD pid) {
	HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
	if (hProcess != NULL) {
		destroy_guard process_close([&hProcess]() {
			CloseHandle(hProcess);
		});
		return getProcessPath(hProcess);
	}
	return "";
}

void DumpProcessMemory2(PROCESSENTRY32 const& pe32, memcb2_t const& f)
{
	HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe32.th32ProcessID);
	if (hProcess != NULL) {
		destroy_guard process_close([&hProcess]() {
			CloseHandle(hProcess);
		});

		MEMORY_BASIC_INFORMATION info;
		virtual_info vi;
		vi.process_name = FROM_TCHAR(pe32.szExeFile);
		vi.pid = pe32.th32ProcessID;

		if (kNtQueryInformationProcess == nullptr) {
			// GetModuleHandle doesn't increment a reference, no need to track
			// handle
			kNtQueryInformationProcess =
				reinterpret_cast<NtQueryInformationProcessPtr>(GetProcAddress(
					GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess"));

			kRtlNtStatusToDosError =
				reinterpret_cast<RtlNtStatusToDosErrorPtr>(GetProcAddress(
					GetModuleHandleA("ntdll.dll"), "RtlNtStatusToDosError"));
		}

		std::string cmd{ "" };
		auto s = getProcessCommandLine(hProcess, cmd, static_cast<unsigned long>(pe32.th32ProcessID));
		if (!s) {
			s = getProcessCommandLineLegacy(hProcess, cmd, static_cast<unsigned long>(pe32.th32ProcessID));
		}

		vi.cmd_line = cmd;
		vi.is_elevated = genProcessUserTokenInfo(hProcess, vi.user);
		vi.process_path = getProcessPath(hProcess);

		{
			BOOL wow64Process = FALSE;
			IsWow64Process(hProcess, &wow64Process);
			vi.x86_64 = !wow64Process;
		}

		vi.parent_process_name = fs::path(getProcessPath(pe32.th32ParentProcessID)).filename().string();

		std::vector<char> buf(READ_BUF_SIZE, 0);
		for (unsigned char* region_base = NULL;
			VirtualQueryEx(hProcess, region_base, &info, sizeof(info)) == sizeof(info);
			region_base += info.RegionSize)
		{
			//LOG(ERROR) << "0x" << std::hex << (SIZE_T) p << std::dec << " " << info.RegionSize << " " << std::hex << info.Type << " " << info.Protect;
			if (info.State == MEM_COMMIT &&
				!(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
			{
				auto addr = region_base;
				auto to_read = info.RegionSize;
				while (to_read) {
					auto sz = std::min(buf.size(), to_read);
					SIZE_T bytes_read = 0;
					if (ReadProcessMemory(hProcess, addr, &buf[0], sz, &bytes_read)) {
						vi.module_path = LookupForModulePath(hProcess, addr, bytes_read);
						if (!f((unsigned __int64)addr, buf.data(), (DWORD)bytes_read, vi)) {
							LOG(ERROR) << "Process memory dump aborted";
							return;
						}
						addr += bytes_read;
						to_read -= bytes_read;
					} else {
						LOG(ERROR) << "ReadProcessMemory has failed. Error: " << GetLastErrorMessage();
						addr += sz;
						to_read -= sz;
					}
				}
			}
		}
	}
	else {
		LOG(ERROR) << "OpenProcess has failed (processID=" << pe32.th32ProcessID << "). Error: " << GetLastErrorMessage();
	}
}

bool DumpProcessToCallback2(std::string const& process_name, memcb2_t const& f)
{
	HANDLE hProcessSnap;
	HANDLE hProcess;
	PROCESSENTRY32 pe32;

	boost::asio::thread_pool pool(std::thread::hardware_concurrency());

	hProcessSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hProcessSnap == INVALID_HANDLE_VALUE) {
		LOG(ERROR) << "CreateToolhelp32Snapshot failed with error:" << GetLastErrorMessage();
		return false;
	}
	destroy_guard hProcessSnapGuard([&hProcessSnap]() {
		CloseHandle(hProcessSnap);
	});

	PrepareKernelPathToUserPath();

	pe32.dwSize = sizeof(PROCESSENTRY32);
	if (!Process32First(hProcessSnap, &pe32)) {
		LOG(ERROR) << "Process32First failed with error:" << GetLastErrorMessage();
		return false;
	}

	do {
		if (pe32.th32ProcessID > 4 /* skip System processes */ &&
			pe32.th32ProcessID != GetCurrentProcessId() &&
			(process_name.empty() || _tcsicmp(TO_TCHAR(process_name.c_str()), pe32.szExeFile) == 0))
		{
			//auto modules = GetProcessModules(pe32.th32ProcessID);
			boost::asio::post(pool, [pe32, f] {
				DumpProcessMemory2(pe32, f);
			});
		}
	} while (Process32Next(hProcessSnap, &pe32));

	pool.join();

	return true;
}