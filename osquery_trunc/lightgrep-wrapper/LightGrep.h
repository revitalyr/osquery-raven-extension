//LightGrep.h
#pragma once

#include <boost/shared_ptr.hpp>
#include <boost/range.hpp>

#include "lightgrep/api.h"

class	LightGrep;
using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
using	FSMHandlePtr	= std::unique_ptr<FSMHandle, void(*)(FSMHandle*)>;
using	PatternMapPtr	= std::unique_ptr<PatternMapHandle, void(*)(PatternMapHandle*)>;
//using	ProgramHandlePtr= std::shared_ptr<ProgramHandle>;
//using	ContextHandlePtr= std::unique_ptr<ContextHandle,void(*)(ContextHandle*)>;

enum class	PatternKind	{ GREP, FixedString };
enum class	CaseSensitive{Yes, No};

struct		PatternDef {
	char const		  *	_pattern;
	PatternKind			_kind;
	CaseSensitive		_case_sensitive;
};
using		PatternDefRange = boost::range_iterator<PatternDef>;

class LightGrep{
	FSMHandlePtr		_fsm;
	PatternMapPtr		_pattern_map;
	//ProgramHandlePtr	_program;
	//ContextHandlePtr	_context;
public:
						LightGrep();

	virtual bool		setup(PatternDefRange const &patterns, LG_ProgramOptions * prog_opts);
	virtual char const*	name() const;

	static LightGrepPtr	create();
};

