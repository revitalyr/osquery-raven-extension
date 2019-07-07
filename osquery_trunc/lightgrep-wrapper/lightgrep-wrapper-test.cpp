// lightgrep-wrapper-test.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include "pch.h"

#include <iostream>

#include <boost/dll/import.hpp> 
#include <boost/dll/runtime_symbol_info.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>

#include "LightGrep.h"

using namespace boost;
namespace		fs = boost::filesystem;

int main() {
	using							pluginapi_create_t = LightGrepPtr();
	function<pluginapi_create_t>	creator;
	dll::fs::path					bin_path{ dll::program_location().parent_path() / "lightgrep-wrapper" };

	try {
		creator = dll::import_alias<pluginapi_create_t>(bin_path, "create_instance", dll::load_mode::append_decorations);

		boost::shared_ptr<LightGrep> plugin = creator();
		std::cout << "Loaded '" << plugin->name() << "'" << std::endl;
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": %s" << ex.what() << std::endl;
	}
}

