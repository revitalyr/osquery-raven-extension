// lightgrep-wrapper-test.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include "pch.h"

#include <iostream>
#include <sstream>

#include <boost/dll/import.hpp> 
#include <boost/dll/runtime_symbol_info.hpp>
#include <boost/filesystem.hpp>

#include "do_tests.h"

using namespace boost;
namespace		fs = boost::filesystem;

using			finder::LightGrepPtr;

int main() {
	using							pluginapi_create_t = LightGrepPtr();
	function<pluginapi_create_t>	creator;
	dll::fs::path					bin_path{ dll::program_location().parent_path() / "lightgrep-wrapper" };

	try {
		creator = dll::import_alias<pluginapi_create_t>(bin_path, "create_instance", dll::load_mode::append_decorations);

		if (auto err = finder::do_tests(creator()))
			std::cerr << "test failed: " << finder::to_string(err.get()) << std::endl;

		std::cout << "Done\n";
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}
}

