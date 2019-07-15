//LightGrep.h
#pragma once

#include <list>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "lightgrep/api.h"

namespace finder {
	template<typename T>
	using	SafePtr			= boost::shared_ptr<T>;

	using	AnsiString		= std::string;
	using	AnsiStringArr	= std::vector<AnsiString>;

	enum class	PatternKind		{ GREP, FixedString };
	enum class	CaseSensitive	{ Yes, No };
	enum class	Automaton		{ NFA, DFA };

	struct		PatternDef {
		char const		  *	_pattern;	///< <pattern>\t<comma separated encodings list>[\n<pattern>\t<comma separated encodings list>...]
		PatternKind			_kind;
		CaseSensitive		_case_sensitive;
	};
	using	Patterns		= std::list<PatternDef>;
	
	class	LightGrep;
	using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
	using	FSMHandlePtr	= SafePtr<FSMHandle>;
	using	PatternMapPtr	= SafePtr<PatternMapHandle>;
	using	LG_ErrorPtr		= SafePtr<LG_Error>;
	using	ProgramHandlePtr= SafePtr<ProgramHandle>;
	//using	ContextHandlePtr= std::unique_ptr<ContextHandle,void(*)(ContextHandle*)>;

	class LightGrep {
		FSMHandlePtr		_fsm;
		PatternMapPtr		_pattern_map;
		ProgramHandlePtr	_program;
		//ContextHandlePtr	_context;

	private:
		friend LightGrepPtr	create();
		LightGrep();
	public:
		virtual LG_ErrorPtr	setup(	Patterns const			  &	patterns,
									AnsiStringArr const		  &	default_encodings,
									LG_ProgramOptions const   &	prog_opts);
		virtual char const* name() const;
	};

	LightGrepPtr			create();
} // namespace finder 
