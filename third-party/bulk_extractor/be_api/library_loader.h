#pragma once
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

class library_loader
{
#ifdef _WIN32
	HMODULE _hmod;
#else 
	void* _hmod;
#endif

	library_loader(library_loader const&) = delete;
	library_loader& operator=(library_loader const&) = delete;

public:
	library_loader(const char* library_name_) :_hmod(nullptr)
	{
		load_library(library_name_);
	}

#ifdef _WIN32
	library_loader(const wchar_t * library_name_) : _hmod(nullptr)
	{
		load_library(library_name_);
	}

	library_loader(HMODULE hmod)
		: _hmod(hmod)
	{}
#endif

	library_loader() : _hmod(nullptr)
	{}

	library_loader(library_loader &&that)
	{
		_hmod = that._hmod;
		that._hmod = nullptr;
	}

	~library_loader()
	{
		reset();
	}

	void reset()
	{
		if (_hmod) {
#ifdef _WIN32
			FreeLibrary(_hmod);
#else
			dlclose(_hmod);
#endif
			_hmod = nullptr;
		}
	}

	library_loader& operator=(library_loader &&that)
	{
		if (this != &that) {
			std::swap(_hmod, that._hmod);
		}
		return *this;
	}

	operator bool() const
	{
		return (_hmod != nullptr);
	}

#ifdef _WIN32
	operator HMODULE()
	{
		return _hmod;
	}

	FARPROC get_proc_address(const char * proc_name_)
	{
		return GetProcAddress(_hmod, proc_name_);
	}

	bool load_library(const wchar_t * library_name_)
	{
		reset();
		_hmod = LoadLibraryW(library_name_);
		return !!(*this);
	}

	bool load_library(const char * library_name_)
	{
		reset();
		_hmod = LoadLibraryA(library_name_);
		return !!(*this);
	}

	std::string get_last_error()
	{
		DWORD errorMessageID = ::GetLastError();
		if (errorMessageID == 0) {
			return std::string();
		}
		LPSTR messageBuffer = nullptr;
		size_t size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			NULL, errorMessageID, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&messageBuffer, 0, NULL);
		std::string message(messageBuffer, size);
		LocalFree(messageBuffer);
		return message;
	}
#else
	void* get_proc_address(const char * proc_name_)
	{
		return dlsym(_hmod, proc_name_);
	}

	bool load_library(const char * library_name_)
	{
		reset();
		_hmod = dlopen(library_name_, RTLD_NOW);
		return (*this);
	}

	std::string get_last_error()
	{
		return dlerror();
	}
#endif
};




