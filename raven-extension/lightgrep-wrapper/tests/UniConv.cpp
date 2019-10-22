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

UniConv::Buffer	UniConv::fromUTF8(AnsiString const& str) {
	UErrorCode		status		{ U_ZERO_ERROR };
	UnicodeString	u_str		{ UnicodeString::fromUTF8(str) };
	const UChar	  *	source		{ u_str.getBuffer() };
	const UChar	  *	sourceLimit	{ u_str.getBuffer() + u_str.length() };
	Buffer			result		( u_str.length() * static_cast<Buffer::size_type>(ucnv_getMaxCharSize(_conv)) );
	char		  *	recorded	{ &result[0] };
	char		  *	target		{ recorded };
	char		  *	targetLimit	{ target + result.size() };

	ucnv_fromUnicode(_conv, &target, targetLimit, &source, sourceLimit, NULL, TRUE, &status);
	
	if(!U_SUCCESS(status))
		throw std::runtime_error(u_errorName(status));

	result.resize(std::distance(recorded, target));

	return result;
}
} //namespace raven_utils_ns

std::ostream& operator<<(std::ostream& out, raven_utils_ns::UniConv::Buffer const& buf) {
	boost::io::ios_flags_saver ifs(out);

	for (auto c : buf) {
		if (isgraph(c))
			out << c;
		else
			out << std::hex << std::showbase << (uint8_t)c;
	}

	return out;
}
