//UniConv.h
#pragma once

#include <vector>
#include <cctype>

#include <boost/io/ios_state.hpp >

#include "unicode/unistr.h"
#include "unicode/ucnv.h"

#include "base_types.h"

namespace raven_utils_ns {
	struct UniConv {
		UConverter*	_conv;

					UniConv		(AnsiString const& encoding);
					~UniConv	();

		CharBuffer	fromUNI		(icu::UnicodeString const& str);
		CharBuffer	fromUTF8	(AnsiString const& str);
		CharBuffer	fromUTF16LE	(WideString const& str);
	};
} //namespace raven_utils_ns
