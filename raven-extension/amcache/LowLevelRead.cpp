//LowLevelRead.cpp
#define WINVER			0x0A00
#define _WIN32_WINNT	0x0A00
#define _AMD64_
#define NTSTRSAFE_NO_UNICODE_STRING_FUNCTIONS

#include <winternl.h>
#include <Winreg.h>

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include "Utils.h"

//ntdef.h
#define InitializeObjectAttributes( p, n, a, r, s ) { \
    (p)->Length = sizeof( OBJECT_ATTRIBUTES );          \
    (p)->RootDirectory = r;                             \
    (p)->Attributes = a;                                \
    (p)->ObjectName = n;                                \
    (p)->SecurityDescriptor = s;                        \
    (p)->SecurityQualityOfService = NULL;               \
    }

//ntifs.h
__kernel_entry NTSYSCALLAPI
NTSTATUS
NTAPI
NtReadFile(
	_In_ HANDLE FileHandle,
	_In_opt_ HANDLE Event,
	_In_opt_ PIO_APC_ROUTINE ApcRoutine,
	_In_opt_ PVOID ApcContext,
	_Out_ PIO_STATUS_BLOCK IoStatusBlock,
	_Out_writes_bytes_(Length) PVOID Buffer,
	_In_ ULONG Length,
	_In_opt_ PLARGE_INTEGER ByteOffset,
	_In_opt_ PULONG Key
);

//https://github.com/processhacker/processhacker/blob/master/phnt/include/ntregapi.h
NTSYSCALLAPI
NTSTATUS(NTAPI NtLoadKeyEx) (
	_In_ POBJECT_ATTRIBUTES TargetKey,
	_In_ POBJECT_ATTRIBUTES SourceFile,
	/*_In_*/ ULONG Flags,
	_In_opt_ HANDLE TrustClassKey,
	_In_opt_ HANDLE Event,
	_In_opt_ ACCESS_MASK DesiredAccess,
	_Out_opt_ PHANDLE RootHandle,
	_Out_opt_ PIO_STATUS_BLOCK IoStatus
	);

#define init_unicode_string(us_ptr, wide_str) { (us_ptr)->Length = \
												(us_ptr)->MaximumLength = USHORT(wide_str.length() * sizeof(wchar_t));	\
												(us_ptr)->Buffer = PWSTR(wide_str.c_str()); }

struct ObjectAttributes {
	OBJECT_ATTRIBUTES	_oa;
	UNICODE_STRING		_us;
	WideString			_data;
	ObjectAttributes(WideString const& data)
		: _data{ data }
	{
		init_unicode_string(&_us, _data);
		InitializeObjectAttributes(&_oa, &_us, OBJ_CASE_INSENSITIVE, 0, 0);
	}
};

using	boost::dll::load_mode::search_system_folders;
using	NtReadFile_t = decltype(NtReadFile);
using	NtOpenFile_t = decltype(NtOpenFile);
using	NtLoadKeyEx_t = decltype(NtLoadKeyEx);
using	NtClose_t = decltype(NtClose);
using	NtReadFile_fn = boost::function <NtReadFile_t>;
using	NtOpenFile_fn = boost::function <NtOpenFile_t>;
using	NtLoadKeyEx_fn = boost::function <NtLoadKeyEx_t>;
using	NtClose_fn = boost::function <NtClose_t>;


struct NtFile {
	static NtOpenFile_fn	NtOpenFile;
	static NtClose_fn		NtClose;

	HANDLE				_fh;
	IO_STATUS_BLOCK		_iosb{ 0 };

	NtFile(WideString const& path) {
		ObjectAttributes	oa_path(path);
		ACCESS_MASK			desired_access = STANDARD_RIGHTS_READ | SYNCHRONIZE;
		ULONG				share_access = FILE_SHARE_READ;
		ULONG				open_options = FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT;

		if (auto status = NtOpenFile(&_fh, desired_access, &oa_path._oa, &_iosb, share_access, open_options)) {
			throw std::runtime_error(status_2_string("NtFile cntr", status));
		}
	}
	~NtFile() {
		NtClose(_fh);
	}
};

#define STATIC_NT_FILE( name )	\
	name##_fn NtFile::name = boost::dll::import<name##_t>("ntdll.dll", #name, search_system_folders)

STATIC_NT_FILE(NtOpenFile);
STATIC_NT_FILE(NtClose);

enum class LoadKeyFlags
{
	None = 0,
	AppKey = 0x10,
	Exclusive = 0x20,
	Unknown800 = 0x800,
	ReadOnly = 0x2000,
};

int main(int argc, char* argv[]) {
	int			ret_code = 3;
	WideString	path = (argc > 1 ? boost::locale::conv::utf_to_utf<wchar_t>(argv[1])
		: LR"(C:\WINDOWS\appcompat\Programs\Amcache.hve)");
	auto		NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", search_system_folders);

	try {
		{
			NtFile	file{ LR"(\??\)" + path };
		}

		HANDLE              keyHandle;
		IO_STATUS_BLOCK		iosb;
		ObjectAttributes	target_key(LR"(\Registry\A\)");
		ObjectAttributes	source_file(LR"(\??\)" + path);
		ACCESS_MASK         desired_access =  FILE_READ_DATA
											| GENERIC_READ
											| KEY_QUERY_VALUE
											| KEY_ENUMERATE_SUB_KEYS
											| KEY_READ;
		ULONG               flags =	  static_cast<ULONG>(LoadKeyFlags::AppKey)
									| static_cast<ULONG>(LoadKeyFlags::ReadOnly);

		if (auto status = NtLoadKeyEx(	&target_key._oa,	//TargetKey
										&source_file._oa,	//SourceFile
										flags,				//Flags
										nullptr,			//TrustClassKey
										nullptr,			//Event
										desired_access,		//DesiredAccess
										&keyHandle,			//RootHandle
										&iosb))				//IoStatus
		{
			throw std::runtime_error(status_2_string("NtLoadKeyEx", status));
		}

		std::cout << "Ok" << std::endl;
		ret_code = 0;
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}

	return ret_code;
}
