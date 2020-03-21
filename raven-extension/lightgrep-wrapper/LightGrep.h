//LightGrep.h
#pragma once

#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>

#include "vm_interface.h"

#include "MemoryRegions.h"
#include "base_types.h"
#include "ErrorInfo.h"

void initICUData();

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
		AnsiString		_pattern;
		AnsiStringArray	_encodings;
		PatternKind		_kind;
		CaseSensitive	_case_sensitive;
	};
	using	Patterns	= std::vector<PatternDef>;
	
	class	LightGrep;
	using	LightGrepPtr= boost::shared_ptr<LightGrep>;
	using	VmPtr		= std::shared_ptr<VmInterface>;

	class LightGrep {
		friend LightGrepPtr	boost::make_shared<LightGrep>();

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
									Automaton				  automaton);
		ErrorInfo::Ptr	search		(MemoryRegion const		& region,
									uint64_t				  start_offset,
									Callback				& callback);
	};

	LightGrepPtr		create();
} // namespace finder 
