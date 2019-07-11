//do_tests.cpp

#include "pch.h"

#include <iostream>
#include <sstream>

#include <boost/function.hpp>
#include <boost/range.hpp>

#include "do_tests.h"

using namespace boost;
namespace		fs = boost::filesystem;

namespace finder {
	std::string	to_string(LG_Error const* err) {
		std::ostringstream	buf;

		for (; err; err = err->Next) {
			buf << "pattern '" << err->Index << "': " << err->Message << '\n';
		}

		return buf.str();
	}

	LG_ErrorPtr do_tests(LightGrepPtr plugin) {
		LG_ErrorPtr						err;
		PatternDef						patterns[]{
														{ "abc\tASCII", PatternKind::FixedString, CaseSensitive::No },
														{ "^123\tUTF-8", PatternKind::GREP, CaseSensitive::Yes },
		};
		finder::Sequence<PatternDef>	patterns_seq{ patterns, boost::size(patterns) };
		char							default_encodings[]{ "UTF-16\tUTF-32" };
		finder::Sequence<char>			default_encodings_seq{ default_encodings, boost::size(default_encodings) };
		LG_ProgramOptions				prog_opts{ static_cast<char>(Automaton::NFA) };

		try {
			std::cout << "Loaded '" << plugin->name() << "'" << std::endl;

			if (!(err = plugin->setup(&patterns_seq, &default_encodings_seq, &prog_opts))) {
			}
		}
		catch (std::exception const& ex) {
			std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
		}

		return err;
	}

}//namespace finder
