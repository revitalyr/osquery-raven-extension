#pragma once
#include "base_types.h"
#include "library_loader.h"

#ifdef RAVEN_STANDALONE

#if defined(__linux__) || defined(__APPLE__)

#define STR2(x) #x
#define STR(x) STR2(x)

#ifdef __linux__
#define DECLARE_TYPE(name, suffix) \
            ".type _" STR(name) STR(suffix)",@object\n"
#define PREFIX(name, suffix) _ ## name ## suffix
#else
#define DECLARE_TYPE(name, suffix)
#define PREFIX(name, suffix) name ## suffix
#endif

#define INCBIN(name, file) \
    extern "C" const __attribute__((aligned(16))) void* PREFIX(name, _start); \
    extern "C" const void* PREFIX(name, _end); \
    static const size_t name ## _size = (uint8_t*)& PREFIX(name, _end) - (uint8_t*)& PREFIX(name, _start); \
    static void* name ## _ptr = & PREFIX(name, _start); \
    static const char* name ## _fn = STR(file); \
    __asm__(".global _" STR(name) "_start\n" \
            DECLARE_TYPE(name, _start) \
            ".balign 16\n" \
            "_" STR(name) "_start:\n" \
            ".incbin \"" file "\"\n" \
            \
            ".global _" STR(name) "_end\n" \
            DECLARE_TYPE(name, _end) \
            ".balign 1\n" \
            "_" STR(name) "_end:\n" \
            ".byte 0\n" \
    );

std::string write_lib(std::string const& name, void *data, size_t size);
std::string get_file_name(std::string const& name);

#define WRITE_LIB(NAME) \
    write_lib(get_file_name(NAME##_fn), NAME##_ptr, NAME##_size)

#endif // __linux__ || __APPLE__

#endif // RAVEN_STANDALONE

#if defined(_WIN32)

library_loader ExtractSharedLib(std::string const& fn);
bool ReadInChunks(HANDLE hFile, PVOID lpBuffer, DWORD nNumberOfBytesToRead, PDWORD lpNumberOfBytesRead);

#elif defined(__linux__) || defined(__APPLE__)

UINT64 get_disk_size(int hDrive);

#endif

