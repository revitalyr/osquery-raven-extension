//UniConv.h
#pragma once

#include <vector>

#include "unicode/unistr.h"
#include "unicode/ucnv.h"

#include "base_types.h"

namespace raven_utils_ns {
	struct UniConv {
		using		Buffer	= std::vector<char>;
		UConverter*	_conv;

					UniConv(AnsiString const& encoding);
					~UniConv();
		Buffer		fromUTF8(AnsiString const& str);
	};
} //namespace raven_utils_ns