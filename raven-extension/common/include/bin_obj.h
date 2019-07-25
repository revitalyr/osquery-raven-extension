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
#elif defined(_LINUX)
	#define DECLARE_TYPE(name, suffix) \
		".type _" STR(name) STR(suffix)",@object\n"
	#define PREFIX(name, suffix) _ ## name ## suffix
	#define GLOBAL ".global"
#else
	#define DECLARE_TYPE(name, suffix)
	#define PREFIX(name, suffix) name ## suffix
	#define GLOBAL ".global"
#endif

#define RAVEN_INC_BIN_RES(name, file) \
    extern "C" const __attribute__((aligned(16))) void* PREFIX(name, _start); \
    extern "C" const void* PREFIX(name, _end); \
    static const size_t name ## _size = (uint8_t*)& PREFIX(name, _end) - (uint8_t*)& PREFIX(name, _start); \
    static void* name ## _ptr = & PREFIX(name, _start); \
    static const char* name ## _fn = STR(file); \
    __asm__(GLOBAL " _" STR(name) "_start\n" \
            DECLARE_TYPE(name, _start) \
            ".balign 16\n" \
            "_" STR(name) "_start:\n" \
            ".incbin \"" file "\"\n" \
            \
            GLOBAL " _" STR(name) "_end\n" \
            DECLARE_TYPE(name, _end) \
            ".balign 1\n" \
            "_" STR(name) "_end:\n" \
            ".byte 0\n" \
    )


#define RAVEN_LOAD_RES(name) if (res_name == STR(name)) res = store_func(name##_ptr, name##_size)

bool		res_to_file(AnsiString const& res_name, std::function<bool(void* buf, size_t size)> store_func);
