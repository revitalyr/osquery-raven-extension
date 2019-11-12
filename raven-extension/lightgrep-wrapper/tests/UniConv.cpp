//UniConv.cpp
#include "UniConv.h"

namespace raven_utils_ns {

using namespace icu;

UniConv::UniConv(AnsiString const& encoding) {
	UErrorCode		status		{ U_ZERO_ERROR };
	_conv = ucnv_open(encoding.c_str(), &status);
<<<<<<< HEAD
	throw_if_err(status);
=======
>>>>>>> 994ece28e781b438803556717f9536a911c2e62e
}

UniConv::~UniConv() {
	ucnv_close(_conv);
}

<<<<<<< HEAD
CharBuffer	UniConv::fromUNI(UnicodeString const& u_str) const {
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

	throw_if_err(status);
=======
CharBuffer	UniConv::fromUNI(UnicodeString const& u_str) {
	UErrorCode		status{ U_ZERO_ERROR };
	const UChar	  *	source{ u_str.getBuffer() };
	const UChar	  *	sourceLimit{ u_str.getBuffer() + u_str.length() };
	CharBuffer		result(u_str.length() * static_cast<CharBuffer::size_type>(ucnv_getMaxCharSize(_conv)));
	char		  *	recorded{ &result[0] };
	char		  *	target{ recorded };
	char		  *	targetLimit{ target + result.size() };

	ucnv_fromUnicode(_conv, &target, targetLimit, &source, sourceLimit, NULL, TRUE, &status);

	if (!U_SUCCESS(status))
		throw std::runtime_error(u_errorName(status));

	result.resize(std::distance(recorded, target));
>>>>>>> 994ece28e781b438803556717f9536a911c2e62e

	return result;
}

<<<<<<< HEAD
CharBuffer	UniConv::fromUTF8(AnsiString const& str) const {
	UErrorCode		status{ U_ZERO_ERROR };

	if (encoding_is("UTF-8"))
		return CharBuffer(str.begin(), str.end());

	return fromUNI(UnicodeString::fromUTF8(str));
}

CharBuffer UniConv::fromUTF16LE(WideString const& str) const {
	if (encoding_is("UTF-16LE"))
		return CharBuffer(str.begin(), str.end());

	return fromUNI(UnicodeString(reinterpret_cast<const char*>(str.data()), str.length() * sizeof(WideString::value_type), "UTF-16LE"));
}

void UniConv::throw_if_err(UErrorCode err) const {
	if (!U_SUCCESS(err))
		throw std::runtime_error(u_errorName(err));
}

bool UniConv::encoding_is(AnsiString const& encoding) const {
	UErrorCode	status{ U_ZERO_ERROR };
	bool		yes{ ucnv_getName(_conv, &status) == encoding };
	
	throw_if_err(status);
	return yes;
=======
CharBuffer	UniConv::fromUTF8(AnsiString const& str) {
	return fromUNI(UnicodeString::fromUTF8(str));
}

CharBuffer UniConv::fromUTF16LE(WideString const& str) {
	return fromUNI(UnicodeString(reinterpret_cast<const char*>(str.data()), str.length() * sizeof(WideString::value_type), "UTF16LE"));
>>>>>>> 994ece28e781b438803556717f9536a911c2e62e
}
} //namespace raven_utils_ns

