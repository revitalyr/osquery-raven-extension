//LightGrep.h
#pragma once

#include <list>
#include <string>
#include <vector>

//#include "lightgrep/api.h"
#include "vm_interface.h"

#include "MemoryRegions.h"
#include "base_types.h"
#include "ErrorInfo.h"

namespace finder {
	enum class	PatternKind		{ GREP, FixedString };
	enum class	CaseSensitive	{ Yes, No };
	enum class	Automaton		{ NFA, DFA };

	struct Callback	{
		virtual void	operator() (MemoryRegion const& region, 
									uint64_t			start, 
									uint64_t			end, 
									uint32_t			keyword_index) = 0;
	};

	struct		PatternDef {
		AnsiString		_pattern;	///< <pattern>\t<comma separated encodings list>[\n<pattern>\t<comma separated encodings list>...]
		PatternKind		_kind;
		CaseSensitive	_case_sensitive;
	};
	using	Patterns	= std::vector<PatternDef>;
	
	class	LightGrep;
	using	LightGrepPtr= std::shared_ptr<LightGrep>;
	using	VmPtr		= std::shared_ptr<VmInterface>;

	class LightGrep {
		friend LightGrepPtr	std::make_shared<LightGrep>();

		ProgramPtr		_program;
		VmPtr			_vm;

	private:
						LightGrep	();
		ErrorInfo::Ptr	search		(MemoryRegion const		& region, 
									uint64_t				  start_offset,
									void					* user_data,
									LG_HITCALLBACK_FN		  callback_fn);
	public:
		ErrorInfo::Ptr	setup		(Patterns const			& patterns,
									AnsiStringArray const	& encodings,
									Automaton				  automaton);
		ErrorInfo::Ptr	search		(MemoryRegion const		& region,
									uint64_t				  start_offset,
									Callback				& callback);
	};

	LightGrepPtr		create();
} // namespace finder 
