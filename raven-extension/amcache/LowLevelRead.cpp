//LowLevelRead.cpp
#define NTSTRSAFE_NO_UNICODE_STRING_FUNCTIONS

#include <Winreg.h>
#include <ShlObj_core.h>

#include <fstream>

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include "Utils.h"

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

using	boost::dll::load_mode::search_system_folders;
using	NtReadFile_t = decltype(NtReadFile);
using	NtOpenFile_t = decltype(NtOpenFile);
using	NtLoadKeyEx_t = decltype(NtLoadKeyEx);
using	NtClose_t = decltype(NtClose);
using	NtReadFile_fn = boost::function <NtReadFile_t>;
using	NtOpenFile_fn = boost::function <NtOpenFile_t>;
using	NtLoadKeyEx_fn = boost::function <NtLoadKeyEx_t>;
using	NtClose_fn = boost::function <NtClose_t>;

inline WideString  ansi_2_wide(AnsiString const& s) {
	return boost::locale::conv::utf_to_utf<wchar_t>(s);
}

inline AnsiString  wide_2_ansi(WideString const& s) {
	return boost::locale::conv::utf_to_utf<char>(s);
}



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

#define MAX_KEY_LENGTH 255
#define MAX_VALUE_NAME 16383

int main(int argc, char* argv[]) {
	int			ret_code = 3;
	WideString	path = (argc > 1? boost::locale::conv::utf_to_utf<wchar_t>(argv[1])
								: LR"(C:\WINDOWS\appcompat\Programs\Amcache.hve)");
	auto		NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", search_system_folders);

	if (!IsUserAnAdmin()) {
		std::cerr << "!IsUserAnAdmin()\n";
		return ret_code;
	}

	try {
		{
//			NtFile	file{ LR"(\??\)" + path };
			std::wifstream	file{ path };
			if (!file.is_open())
				throw std::runtime_error("could not open " + wide_2_ansi(path));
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

		HKEY		hkey = static_cast<HKEY>(keyHandle);
		TCHAR		achClass[MAX_PATH] = { 0 };		// buffer for class name 
		DWORD		cchClassName = array_size(achClass);// size of class string 
		DWORD		cSubKeys = 0;					// number of subkeys 
		DWORD		cbMaxSubKey;					// longest subkey size 
		DWORD		cchMaxClass;					// longest class string 
		DWORD		cValues;						// number of values for key 
		DWORD		cchMaxValue;					// longest value name 
		DWORD		cbMaxValueData;					// longest value data 
		DWORD		cbSecurityDescriptor;			// size of security descriptor 
		FILETIME	ftLastWriteTime;				// last write time 
		auto		retCode = RegQueryInfoKey(
							hkey,					// key handle 
							achClass,				// buffer for class name 
							&cchClassName,			// size of class string 
							nullptr,				// reserved 
							&cSubKeys,				// number of subkeys 
							&cbMaxSubKey,			// longest subkey size 
							&cchMaxClass,			// longest class string 
							&cValues,				// number of values for this key 
							&cchMaxValue,			// longest value name 
							&cbMaxValueData,		// longest value data 
							&cbSecurityDescriptor,	// security descriptor 
							&ftLastWriteTime);		// last write time 

		#define	NV( x ) L#x << " = '" << x << "'"  << std::endl
		std::wcout << NV(retCode) << NV(achClass) << NV(cchClassName) << NV(cSubKeys) << NV(cbMaxSubKey) << NV(cchMaxClass) << NV(cValues) << NV(cchMaxValue) << NV(cbMaxValueData) << NV(cbSecurityDescriptor) << NV(ftLastWriteTime) << std::endl;

		for (DWORD i = 0; i < cSubKeys; i++) {
			TCHAR	achKey[MAX_KEY_LENGTH];
			DWORD	cbName = array_size(achKey);

			if ((retCode = RegEnumKeyEx(hkey, i, achKey, &cbName, nullptr, nullptr, nullptr, &ftLastWriteTime)) == 0)
				std::wcout << NV(i) << NV(achKey) << NV(cbName) << NV(ftLastWriteTime);
			else
				std::cerr << status_2_string("RegEnumKeyEx", retCode) << std::endl;
		}

		std::wcout << std::endl;

		for (DWORD i = 0; i < cValues; i++) {
			TCHAR	achValue[MAX_VALUE_NAME] = { 0 };
			DWORD	cchValue = array_size(achValue);
			DWORD	type;

			if ((retCode = RegEnumValue(hkey, i, achValue, &cchValue, nullptr, &type, nullptr, nullptr)) == 0)
				std::wcout << NV(i) << NV(achValue) << NV(cchValue);
			else
				std::cerr << status_2_string("RegEnumValue", retCode) << std::endl;
		}

		std::cout << "Ok" << std::endl;
		ret_code = retCode;
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}

	return ret_code;
}
