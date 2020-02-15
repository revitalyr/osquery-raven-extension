//bin_obj.h
#pragma once

#include "base_types.h"

#ifndef STR
#define STR2(x) #x
#define STR(x) STR2(x)
#endif

#if defined(__MINGW32__)
	#define DECLARE_TYPE(name, suffix)
	#ifdef __MINGW64__
		#define PREFIX(name, suffix) _ ## name ## suffix
	#else
		#define PREFIX(name, suffix) name ## suffix
	#endif
	#define GLOBAL ".globl"
    #define BALIGN ".balign"
#elif defined(__linux__)
	#define DECLARE_TYPE(name, suffix) \
		".type _" STR(name) STR(suffix)",@object\n"
    #define PREFIX(name, suffix) _ ## name ## suffix
	#define GLOBAL ".global"
    #define BALIGN ".balign"
#else
	#define DECLARE_TYPE(name, suffix)
	#define PREFIX(name, suffix) name ## suffix
	#define GLOBAL ".global"
    #define BALIGN ".align"
#endif

#define RAVEN_INC_BIN_RES_EXTERN(name) \
    extern "C" const __attribute__((aligned(16))) void* PREFIX(name, _start); \
    extern "C" const void* PREFIX(name, _end); \
    extern size_t name ## _size; \
    extern void* name ## _ptr;

#define RAVEN_INC_BIN_RES(name, file) \
    extern "C" const __attribute__((aligned(16))) void* PREFIX(name, _start); \
    extern "C" const void* PREFIX(name, _end); \
    __asm__(GLOBAL " _" STR(name) "_start\n" \
            DECLARE_TYPE(name, _start) \
            BALIGN " 16\n" \
            "_" STR(name) "_start:\n" \
            ".incbin \"" file "\"\n" \
            \
            GLOBAL " _" STR(name) "_end\n" \
            DECLARE_TYPE(name, _end) \
            BALIGN " 1\n" \
            "_" STR(name) "_end:\n" \
            ".byte 0\n" \
    ); \
    size_t name ## _size = (uint8_t*)& PREFIX(name, _end) - (uint8_t*)& PREFIX(name, _start); \
    void* name ## _ptr = & PREFIX(name, _start);

bool		res_to_file(AnsiString const& res_name, std::function<bool(void* buf, size_t size)> store_func);
