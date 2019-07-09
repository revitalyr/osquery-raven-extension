//LightGrep.h
#pragma once

#include <boost/shared_ptr.hpp>

#include "lightgrep/api.h"

template<typename T>
using	SafePtr			= boost::shared_ptr<T>;

template<typename T>
struct		Sequence {
	T const	  *	_sequence;
	size_t		_length;
};

enum class	PatternKind	{ GREP, FixedString };
enum class	CaseSensitive{Yes, No};

struct		PatternDef {
	char const		  *	_pattern;
	PatternKind			_kind;
	CaseSensitive		_case_sensitive;
};

class	LightGrep;
using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
using	FSMHandlePtr	= SafePtr<FSMHandle>;
using	PatternMapPtr	= SafePtr<PatternMapHandle>;
using	LG_ErrorPtr		= SafePtr<LG_Error>;
using	ProgramHandlePtr= SafePtr<ProgramHandle>;
//using	ContextHandlePtr= std::unique_ptr<ContextHandle,void(*)(ContextHandle*)>;

class LightGrep{
	FSMHandlePtr		_fsm;
	PatternMapPtr		_pattern_map;
	ProgramHandlePtr	_program;
	//ContextHandlePtr	_context;
public:
						LightGrep();

	virtual LG_ErrorPtr	setup  (Sequence<PatternDef> const	* patterns,
								Sequence<char> const		* encodings,
								LG_ProgramOptions const		* prog_opts);
	virtual char const*	name() const;

	static LightGrepPtr	create();
};

