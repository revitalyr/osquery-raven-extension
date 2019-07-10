// lightgrep-wrapper-test.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include "pch.h"

#include <iostream>
#include <sstream>

#include <boost/dll/import.hpp> 
#include <boost/dll/runtime_symbol_info.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/range.hpp>

#include "LightGrep.h"

using namespace boost;
namespace		fs = boost::filesystem;

using			finder::LightGrepPtr;
using			finder::PatternDef;
using			finder::PatternKind;
using			finder::CaseSensitive;
using			finder::Automaton;

namespace {
	std::string	to_string(LG_Error const * err) {
		std::ostringstream	buf;

		for (; err; err = err->Next) {
			buf << "pattern '" << err->Index << "': " << err->Message << '\n';
		}

		return buf.str();
	}
}

int main() {
	using							pluginapi_create_t = LightGrepPtr();
	function<pluginapi_create_t>	creator;
	dll::fs::path					bin_path{ dll::program_location().parent_path() / "lightgrep-wrapper" };
	PatternDef						patterns[]	{
													{ "abc\tASCII", PatternKind::FixedString, CaseSensitive::No },
													{ "^123\tUTF-8", PatternKind::GREP, CaseSensitive::Yes },
												};
	finder::Sequence<PatternDef>	patterns_seq{ patterns, boost::size(patterns) };
	char							default_encodings[]{ "UTF-16\tUTF-32" };
	finder::Sequence<char>			default_encodings_seq{ default_encodings, boost::size(default_encodings) };
	LG_ProgramOptions				prog_opts{ static_cast<char>(Automaton::NFA) };

	try {
		creator = dll::import_alias<pluginapi_create_t>(bin_path, "create_instance", dll::load_mode::append_decorations);

		LightGrepPtr				plugin = creator();
		std::cout << "Loaded '" << plugin->name() << "'" << std::endl;

		if(auto err = plugin->setup(&patterns_seq, &default_encodings_seq, &prog_opts))
			std::cerr << "setup failed: " << to_string(err.get()) << std::endl;

		std::cout << "Done\n";
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}
}

