//test_registry.cpp
#include <iostream>
#include <osquery/tables/system/windows/registry.h>

using namespace osquery;
using AnsiString = std::string;

const std::string kTestKey = "HKEY_APPLICATION_HIVE\\";

bool dump(AnsiString const &key, size_t level) {
	QueryData	data;

	std::cout << "Opening '" << key << "'" << std::endl;

	if (auto ret = tables::queryKey(kTestKey, data)) {		
		if (data.size() > 0) {
			AnsiString	offs(level * 2, ' ');
			for (auto const& row : data) {
				std::cout << offs;
				for (auto const& field : row) {
					std::cout << field.first << "='" << field.second << "', ";
				}
				std::cout << std::endl;

				if (!dump(row.at("path"), level + 1))
					return false;
			}
		}

		return true;
	}
	else
		std::cerr << "Failure: " << ret.getMessage() << std::endl;

	return false;
}

int main(int argc, char* argv[]) {
	return dump(kTestKey, 0) ? 0 : 3;
}