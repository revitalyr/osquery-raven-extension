//UniConv.h
#pragma once

#include <vector>
#include <cctype>

#include <boost/io/ios_state.hpp>

#include "unicode/unistr.h"
#include "unicode/ucnv.h"

#include "base_types.h"

namespace raven_utils_ns {
	struct UniConv {
		UConverter*	_conv;

					UniConv		(AnsiString const& encoding);
					~UniConv	();

<<<<<<< HEAD
		CharBuffer	fromUNI		(icu::UnicodeString const& str) const;
		CharBuffer	fromUTF8	(AnsiString const& str) const;
		CharBuffer	fromUTF16LE	(WideString const& str) const;

		void		throw_if_err(UErrorCode err) const;
		bool		encoding_is	(AnsiString const& encoding) const;
=======
		CharBuffer	fromUNI		(icu::UnicodeString const& str);
		CharBuffer	fromUTF8	(AnsiString const& str);
		CharBuffer	fromUTF16LE	(WideString const& str);
>>>>>>> 994ece28e781b438803556717f9536a911c2e62e
	};
} //namespace raven_utils_ns
