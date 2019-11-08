//UniConv.cpp
#include "UniConv.h"

namespace raven_utils_ns {

using namespace icu;

UniConv::UniConv(AnsiString const& encoding) {
	UErrorCode		status		{ U_ZERO_ERROR };
	_conv = ucnv_open(encoding.c_str(), &status);
}

UniConv::~UniConv() {
	ucnv_close(_conv);
}

CharBuffer	UniConv::fromUNI(UnicodeString const& u_str) {
	UErrorCode		status{ U_ZERO_ERROR };
	const UChar	  *	source{ u_str.getBuffer() };
	const UChar	  *	sourceLimit{ u_str.getBuffer() + u_str.length() };
	size_t			buf_size{ u_str.length() * static_cast<size_t>(ucnv_getMaxCharSize(_conv)) };
	CharBuffer		result;

	do {
		result.resize(buf_size);

		char* recorded{ &result[0] };
		char* target{ recorded };
		char* targetLimit{ target + result.size() };

		status = U_ZERO_ERROR;
		ucnv_fromUnicode(_conv, &target, targetLimit, &source, sourceLimit, NULL, TRUE, &status);

		if (U_SUCCESS(status)) {
			result.resize(std::distance(recorded, target));
			break;
		}

		buf_size += ucnv_getMaxCharSize(_conv);
	} while (status == U_BUFFER_OVERFLOW_ERROR);

	return result;
}

CharBuffer	UniConv::fromUTF8(AnsiString const& str) {
	return fromUNI(UnicodeString::fromUTF8(str));
}

CharBuffer UniConv::fromUTF16LE(WideString const& str) {
	return fromUNI(UnicodeString(reinterpret_cast<const char*>(str.data()), str.length() * sizeof(WideString::value_type), "UTF16LE"));
}
} //namespace raven_utils_ns

