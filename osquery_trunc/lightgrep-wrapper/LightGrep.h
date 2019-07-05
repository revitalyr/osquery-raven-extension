//LightGrep.h
#pragma once

#include <memory>
#include <string>

#include <boost/shared_ptr.hpp>

#include "lightgrep/api.h"

class	LightGrep;
using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
using	FSMHandlePtr	= std::unique_ptr<FSMHandle, void(*)(FSMHandle*)>;
using	AnsiString		= std::string;

class LightGrep{
	FSMHandlePtr		_fsm;

public:
						LightGrep();
	AnsiString			name();

	static LightGrepPtr	create();
};

