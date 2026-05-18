
#include "base_types.h"

#include <boost/locale.hpp>
#include <boost/thread/once.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include "helpers.h"

#if defined (__linux__) || defined (__APPLE__)
#include <sys/stat.h>
#include <langinfo.h>
#else
#define _CRT_NONSTDC_NO_WARNINGS
#define	CODESET	0
#define nl_langinfo(x)  " ## x ## "
#endif

namespace string_utils {
	WideString to_unicode(const AnsiString& str_) {
		return boost::locale::conv::utf_to_utf<wchar_t>(str_);
	}

	AnsiString from_unicode(const WideString& wstr_) {
		return boost::locale::conv::utf_to_utf<char>(wstr_);
	}

	std::locale get_system_locale() {
		static boost::locale::generator g;
		static std::locale loc;
		static boost::once_flag once = BOOST_ONCE_INIT;
		boost::call_once(once, [&]() {
			g.locale_cache_enabled(true);

			if (!boost::iequals(nl_langinfo(CODESET), "US-ASCII")) //ASCII-7 is subset of UTF-8
				loc = g(boost::locale::util::get_system_locale());
		});
		return loc;
	}

	// return utf8 string
	AnsiString loc_to_utf8(const AnsiString& localeStr) {
		std::locale	loc = get_system_locale();
		return (std::has_facet<boost::locale::info>(loc) ? boost::locale::conv::to_utf<char>(localeStr, loc) : localeStr);
	}

	// return locale string
	AnsiString utf8_to_loc(const AnsiString& utf8Str) {
		std::locale	loc = get_system_locale();
		return (std::has_facet<boost::locale::info>(loc) ? boost::locale::conv::from_utf<char>(utf8Str, loc) : utf8Str);
	}

	AnsiString utf16_to_loc(const WideString& utf16Str) {
		return utf8_to_loc(from_unicode(utf16Str));
	}

}
