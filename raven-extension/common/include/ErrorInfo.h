//ErrorInfo.h
#pragma once

#include "base_types.h"

struct ErrorInfo : public AnsiString {
	using				Base = AnsiString;
	using				Ptr = std::shared_ptr<ErrorInfo>;
	using				message = boost::error_info<struct tag_message, AnsiString>;

						ErrorInfo();
						ErrorInfo(AnsiString const & msg);
						ErrorInfo(WideString const & msg);

	static	Ptr			create(AnsiString const & msg);
	static	Ptr			create(std::exception const& ex);
	static	Ptr			append(Ptr errorInfo, AnsiString const & msg);
	static	Ptr			append(Ptr errors, Ptr error);
};

#define CATCH_INTO_ERR_INFO_EX( action )\
								catch(std::exception const & ex) {\
									action ErrorInfo::create(ex);\
								}\
								catch(...) {\
									action ErrorInfo::create("unknown exception");\
								}

#define CATCH_INTO_ERR_INFO		CATCH_INTO_ERR_INFO_EX( return )

