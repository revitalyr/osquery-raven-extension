//ErrorInfo.cpp
//#include "stdafx.h"
#include "ErrorInfo.h"

#include <locale>
#include <utility>

#include <boost/locale.hpp>
#include <boost/exception/diagnostic_information.hpp>

namespace {
	AnsiString to_ansi(WideString const & msg) {
		return boost::locale::conv::utf_to_utf<char>(msg);
	}

	template <class Ex>
	inline AnsiString to_string(const Ex& e, int level) {
		std::ostringstream	buf;

		buf << std::string(level, ' ') << boost::diagnostic_information(e) << '\n';
		try {
			std::rethrow_if_nested(e);
		}
		catch (const std::exception & e) {
			buf << to_string(e, level + 1);
		}
		catch (...) {
			buf << "unknown exception";
		}

		return buf.str();
	}

}

ErrorInfo::ErrorInfo() {
}

ErrorInfo::ErrorInfo(AnsiString const & msg) 
	: Base(msg)
{ }

ErrorInfo::ErrorInfo(WideString const & msg) 
	: ErrorInfo(to_ansi(msg))
{ }

ErrorInfo::Ptr	ErrorInfo::create(AnsiString const & msg) {
	return std::make_shared<ErrorInfo>(msg);
}

ErrorInfo::Ptr	ErrorInfo::create(std::exception const& ex) {
	return std::make_shared<ErrorInfo>(to_string(ex, 0));
}

ErrorInfo::Ptr	ErrorInfo::append(ErrorInfo::Ptr errorInfo, AnsiString const & msg) {
	return ErrorInfo::append(errorInfo, ErrorInfo::create(msg));
}

ErrorInfo::Ptr	ErrorInfo::append(ErrorInfo::Ptr errors, ErrorInfo::Ptr error) {
	if(!error)
		return errors;

	if(!errors)
		return error;

	*errors += "\n" + *error;

	return errors;
}
