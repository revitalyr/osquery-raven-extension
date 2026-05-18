//LightGrep.h
#pragma once

#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>

#include "lightgrep/api.h"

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
		virtual void operator() (
			MemoryRegion const& region,
			const LG_SearchHit* const hit,
			const LG_PatternInfo* info,
			std::string const& context
		) = 0;
	};

	struct PatternDef {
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

		LG_HPROGRAM _prog;

	private:
						 LightGrep	();
		ErrorInfo::Ptr	search		(MemoryRegion const		& region, 
									uint64_t				  start_offset,
									void					* user_data,
									LG_HITCALLBACK_FN		  callback_fn);
	public:
		~LightGrep();
		ErrorInfo::Ptr	setup		(Patterns const& patterns,
									Automaton				  automaton);
		ErrorInfo::Ptr	setup		(std::string const&	      pattern_list,
									Automaton				  automaton);
		ErrorInfo::Ptr	search		(MemoryRegion const		& region,
									uint64_t				  start_offset,
									Callback				& callback,
									size_t					  context_bytes = 0);
	};

	LightGrepPtr		create();
} // namespace finder 
