//ErrorInfo.cpp
//#include "stdafx.h"
#include "ErrorInfo.h"

#include <locale>
#include <utility>

#include <boost/locale.hpp>

#include "helpers.h"

namespace {
	AnsiString to_ansi(WideString const & msg) {
		return boost::locale::conv::utf_to_utf<char>(msg);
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

ErrorInfo::ErrorInfo(AnsiString const & msg, long err) 
	: ErrorInfo(make_msg(msg, err))
{ }

ErrorInfo::Ptr	ErrorInfo::create(AnsiString const & msg) {
	return std::make_shared<ErrorInfo>(msg);
}

ErrorInfo::Ptr	ErrorInfo::create(AnsiString const & msg, long err) {
	return std::make_shared<ErrorInfo>(msg, err);
}

AnsiString		ErrorInfo::make_msg(AnsiString const & msg, long err) {
	WideString	dscr = string_utils::error_description(err);
	return msg + to_ansi(dscr);
}

ErrorInfo::Ptr	ErrorInfo::append(ErrorInfo::Ptr errorInfo, AnsiString const & msg, long err) {
	return append(errorInfo, make_msg(msg, err));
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
