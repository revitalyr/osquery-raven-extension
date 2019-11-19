#pragma once

#include "base_types.h"

#ifdef LIBRARY_EXPORTS
#ifdef _WIN32
#    define LIBRARY_API __declspec(dllexport)
#else
#    define LIBRARY_API __attribute__((visibility("default")))
#endif
#else
#if defined(_WIN32) && !defined(__MINGW32__)
#    define LIBRARY_API __declspec(dllimport)
#else
#    define LIBRARY_API
#endif
#endif

#ifdef __cplusplus
extern "C"
{
#endif

	typedef enum
	{
		BECMD_START,
		BECMD_DATA,
		BECMD_STOP,
		BECMD_PROGRESS
	} BE_CMD;

	typedef enum
	{
		SM_ZIP = 0x0001,
		SM_GZIP = 0x0002,
		SM_RAR = 0x0004,
		SM_PDF = 0x0008,
		SM_NTFSRESID = 0x0010
	} BE_SEARCH_MODULES;

	typedef struct _SSearchResults
	{
		//do not use any of the pointers after the callback returns:
		void* pUser;
		BE_CMD enCommand;
		const char *name;
		const char *pos;
		size_t hit_index;
		const char *feature;
		long long feature_len;
		const char *context;
		unsigned long contextLen;
		long long arg;
	} SSearchResults;

	typedef void* BE_HANDLE;
	typedef int (*BE_CALLBACK)(SSearchResults* pSearchResult);

	typedef struct _SSearchParams
	{
		BE_CALLBACK fnCallback;
		void* pUser; //user param for above callback
		unsigned long iWindowSize;//search window size in bytes. If zero, 16MB is assumed
		unsigned long iOverlap; //overlap size in bytes. 
		unsigned long iSearchModulesBitmask;//mask of BE_SEARCH_MODULES to turn on
		long long iStartOffset;
	    long long iEndOffset; //if both start and end offsets are zero, entire disk/file is searched
		unsigned long iSizeContextBefore;//size of context before found data 
		unsigned long iSizeContextAfter;//size of context after found data 
	}SSearchParams;

	LIBRARY_API BE_HANDLE BE_CreateFileExtractor(const char* szFilePath, SSearchParams* pSearchParams);
	LIBRARY_API BE_HANDLE BE_CreateDriveExtractor(const char* szDrive, SSearchParams* pSearchParams);
	LIBRARY_API int BE_AddSearchPattern(BE_HANDLE hExtractor, const char* szPattern);
	LIBRARY_API int BE_StartSearch(BE_HANDLE hExtractor);
	LIBRARY_API int BE_StopSearch(BE_HANDLE hExtractor);
	LIBRARY_API void BE_Close(BE_HANDLE hExtractor);

#ifdef __cplusplus
}

#include <string>

class BE_API
{
	BE_HANDLE _handle;

	BE_API(const BE_API &) =delete;
	BE_API& operator=(const BE_API &) =delete;

public:
    enum BE_PATH { FILEPATH, DRIVEPATH }; 
	BE_API()
		: _handle(nullptr)
	{}

	BE_API(BE_PATH p, const char* path, SSearchParams* pSP) 
		: _handle(nullptr)
	{
        if (p == FILEPATH) {
    		_handle = BE_CreateFileExtractor(path, pSP);
        } else if (p == DRIVEPATH) {
    		_handle = BE_CreateDriveExtractor(path, pSP);
        }
	}

	~BE_API()
	{
		if (_handle) {
			BE_Close(_handle);
			_handle = nullptr;
		}
	}

	int AddSearchPattern(const char* szPattern)
	{
		return BE_AddSearchPattern(_handle, szPattern);
	}

	int StartSearch()
	{
		return BE_StartSearch(_handle);
	}

	int StopSearch()
	{
		return BE_StopSearch(_handle);
	}

	// move
	BE_API(BE_API &&that)
	{
		_handle = that._handle;
		that._handle = NULL;
	}

	BE_API& operator=(BE_API &&that)
	{
		if (this != &that)
			std::swap(_handle, that._handle);
		return *this;
	}

	operator bool() const
	{
		return (_handle != nullptr);
	}
};

#endif // __cplusplus
