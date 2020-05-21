//test_registry.cpp
#include <iostream>
#include <osquery/tables/system/windows/registry.h>

using namespace osquery;

const std::string kTestKey = "HKEY_LOCAL_MACHINE\\SOFTWARE";

int main(int argc, char* argv[]) {
	int			ret_code{ 3 };
	QueryData	results;
	
	std::cout << "Opening '" << kTestKey << "'" << std::endl;

	if (auto	ret = tables::queryKey(kTestKey, results)) {
		std::cout << "results.size()=" << results.size() << std::endl;
		ret_code = 0;
	}
	else
		std::cerr << "Failure: " << ret.getMessage() << std::endl;

	return ret_code;
}