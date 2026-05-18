//RavenMemLightgrepTest.h
#pragma once

#include <thread>

#include <boost/process.hpp>

#include <osquery/extensions/interface.h>

#include "LightGrepTest.h"
#include "OsQueryClient.h"
#include "base_types.h"
#include "TempFiles.h"

namespace	bp = boost::process;
using		Rows = osquery::QueryData;

#undef IN
enum class Where {
	EQ, IN
};

struct RavenMemLightgrepTest 
	: public LightGrepTest
	, public raven_ns::OsQueryClient
{
	using           Pointers	= std::set<void const*>;
	enum class		CheckDiff	{ Yes, No };

	bp::child		_memkeeper;
	FilePath		_memkeeper_path;
	
					RavenMemLightgrepTest();
					~RavenMemLightgrepTest();
	void			SetUp()	override;
	void			TearDown() override;

	void			start_memkeeper	(AnsiStringArray const&	str_patterns,
									AnsiStringArray const &	encodings,
									PatternKind				kind,
									CaseSensitive			case_sens,
									AnsiString const	  &	search_area,
									Automaton				automaton, 
									Pointers			  *	pointers);

	void			test_eq_in		(AnsiStringArray const&	patterns, 
									AnsiStringArray const &	encodings, 
									Pointers const		  &	known);
	virtual void	query			(AnsiString const	  &	sql, 
									Pointers const		  &	known, 
									Rows				  *	result,
									CheckDiff				check_diff = CheckDiff::Yes);

	static void						clean();
	static
		AnsiString	make_sql		(AnsiStringArray const&	patterns, 
									AnsiStringArray const &	encodings, 
									Where					expr);

	void			compare_qh		(FilePath const& f, std::string qh);
};
