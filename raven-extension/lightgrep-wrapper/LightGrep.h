//LightGrep.h
#pragma once

#include <list>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>
#include <boost/range/iterator_range.hpp>

#include "lightgrep/api.h"
#include "base_types.h"

namespace finder {
	template<typename T>
	using		SafePtr			= boost::shared_ptr<T>;
	using		MemoryRegion	= boost::iterator_range<const char*>;

	enum class	PatternKind		{ GREP, FixedString };
	enum class	CaseSensitive	{ Yes, No };
	enum class	Automaton		{ NFA, DFA };

	struct Callback	{
		virtual void		operator() (MemoryRegion const& region, 
										uint64_t			start, 
										uint64_t			end, 
										uint32_t			keyword_index) = 0;
	};

	struct		PatternDef {
		AnsiString			_pattern;	///< <pattern>\t<comma separated encodings list>[\n<pattern>\t<comma separated encodings list>...]
		PatternKind			_kind;
		CaseSensitive		_case_sensitive;
	};
	using	Patterns		= std::vector<PatternDef>;
	
	class	LightGrep;
	using	LightGrepPtr	= boost::shared_ptr<LightGrep>;
	using	FSMHandlePtr	= SafePtr<FSMHandle>;
	using	PatternMapPtr	= SafePtr<PatternMapHandle>;
	using	LG_ErrorPtr		= SafePtr<LG_Error>;
	using	ProgramHandlePtr= SafePtr<ProgramHandle>;
	using	ContextHandlePtr= SafePtr <ContextHandle>;

	class LightGrep {
		friend LightGrepPtr	boost::make_shared<LightGrep>();

		FSMHandlePtr			_fsm;
		PatternMapPtr			_pattern_map;
		ProgramHandlePtr		_program;
		ContextHandlePtr		_context;

	private:
								LightGrep	();
		virtual LG_ErrorPtr		search		(MemoryRegion const		& region, 
											uint64_t				  start_offset,
											void					* user_data,
											LG_HITCALLBACK_FN		  callback_fn);
	public:
		virtual LG_ErrorPtr		setup		(Patterns const			& patterns,
											AnsiStringArray const	& default_encodings,
											LG_ProgramOptions const	& prog_opts);
		virtual LG_ErrorPtr		search		(MemoryRegion const		& region,
											uint64_t				  start_offset,
											Callback				& callback);
		virtual AnsiString		to_string	(LG_ErrorPtr			  err);
		virtual char const	  *	name		() const;

		PatternMapHandle		get_pmap_h	() const;
		static AnsiString const	BINARY_NAME;
	};

	LightGrepPtr			create();
} // namespace finder 
