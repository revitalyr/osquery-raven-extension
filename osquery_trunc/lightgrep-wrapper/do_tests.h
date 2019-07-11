//do_tests.h

#pragma once

#include "LightGrep.h"

namespace finder {
	std::string	to_string(LG_Error const* err);
	LG_ErrorPtr do_tests(LightGrepPtr plugin);
}

