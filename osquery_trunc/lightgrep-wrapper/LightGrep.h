//LightGrep.h
#pragma once

#include <memory>

#include <boost/shared_ptr.hpp>

#include "lightgrep/api.h"

class	LightGrep;
using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
using	FSMHandlePtr	= std::unique_ptr<FSMHandle, void(*)(FSMHandle*)>;

class LightGrep{
	FSMHandlePtr		_fsm;

public:
						LightGrep();

	virtual char const*	name() const;

	static LightGrepPtr	create();
};

