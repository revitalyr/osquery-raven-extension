// lightgrep-wrapper-test.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include "pch.h"

#include <iostream>

#include <boost/dll/import.hpp> 
#include <boost/function.hpp>

#include "LightGrep.h"

using namespace boost;

int main() {
	using							pluginapi_create_t = LightGrepPtr();
	function<pluginapi_create_t>	creator;

	creator = dll::import_alias<pluginapi_create_t>("lightgrep-wrapper", "create_instance", dll::load_mode::append_decorations);

	boost::shared_ptr<LightGrep> plugin = creator();

    std::cout << "Hello World!\n";
}

