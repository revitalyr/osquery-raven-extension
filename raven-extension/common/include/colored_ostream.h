//colored_ostream.h
#pragma once

#include <ostream> 
namespace raven_color_ns {
	enum class Color {
#ifdef _WIN32
		FG_RED		= FOREGROUND_RED,
		FG_GREEN	= FOREGROUND_GREEN,
		FG_BLUE		= FOREGROUND_BLUE,
		FG_DEFAULT	= FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE,
		BG_RED		= BACKGROUND_RED,
		BG_GREEN	= BACKGROUND_GREEN,
		BG_BLUE		= BACKGROUND_BLUE,
		BG_DEFAULT	= BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_BLUE
#else
		FG_RED		= 31,
		FG_GREEN	= 32,
		FG_BLUE		= 34,
		FG_DEFAULT	= 39,
		BG_RED		= 41,
		BG_GREEN	= 42,
		BG_BLUE		= 44,
		BG_DEFAULT	= 49
#endif
	};
	enum class Bright {
		YES, NO
	};
	class Ctrl {
		Color	_code;
		Bright	_bright;
	public:
		Ctrl(Color code, Bright bright = Bright::YES) : _code(code), _bright(bright) {}
		friend std::ostream&
			operator<<(std::ostream& os, const Ctrl& ctrl) {
#ifdef _WIN32
			::SetConsoleTextAttribute(::GetStdHandle(STD_OUTPUT_HANDLE),  
									  static_cast<WORD>(ctrl._code) | (ctrl._bright == Bright::YES ? FOREGROUND_INTENSITY : 0));
#else
			os << "\033[" << std::to_string((int)ctrl._code) << "m";
			if (ctrl._bright == Bright::YES)
				os << "\033[1m";
#endif
			return os;
		}
	};
}
