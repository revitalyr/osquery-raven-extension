// lightgrep-wrapper-test-msvc.cpp
//
#include "pch.h"

#include <iostream>
#include <sstream>

#include "do_tests.h"

namespace		fs = boost::filesystem;

using namespace boost;
using			finder::LightGrepPtr;

int main() {
	using				pluginapi_create_t = LightGrepPtr();
	dll::fs::path		bin_path{ dll::program_location().parent_path() / "lightgrep-wrapper" };

	try {
		LightGrepPtr	plugin { finder::create() };

		if(auto err = finder::do_tests(plugin))
			std::cerr << "test failed: " << finder::to_string(err.get()) << std::endl;

		std::cout << "Done\n";
	}
	catch (std::exception const& ex) {
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}
}

