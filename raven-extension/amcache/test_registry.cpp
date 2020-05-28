//test_registry.cpp
#include <iostream>

#include <osquery/tables/system/windows/registry.h>
#include <osquery/utils/conversions/join.h>
#include <osquery/registry_factory.h>
#include <osquery/tables.h>

using namespace osquery;
using AnsiString = std::string;

const std::string kTestKey = "HKEY_APPLICATION_HIVE";

void dump(AnsiString const &key, QueryData const &data, size_t max_rows = 20) {
    size_t      no = 0;

    std::cout << key << ":" << std::endl;

    for (auto const& row : data) {
        std::cout << "  ";
        for (auto const& field : row) {
            std::cout << field.first << "='" << field.second << "', ";
        }
        std::cout << std::endl;

        if (++no > max_rows) {
            std::cout << "..." << data.size() - no << " rows" << std::endl;
            break;
        }
    }
    std::cout << std::endl;
}

int main(int argc, char* argv[]) {
    QueryData   data;
    int         ret_code = 3;
    std::vector<std::string>    keys{ "", 
                                      "Root\\InventoryApplicationFile", "Root\\InventoryApplication", 
                                      "Root\\InventoryApplicationShortcut", "Root\\InventoryDevicePnp",
                                      "Root\\InventoryDriverBinary", "Root\\InventoryDeviceContainer",
                                      "Root\\InventoryDriverPackage",
                                      "Root\\File", "Root\\Programs" //Older version AmCache.hve files
                                    };

//    RegistryFactory::get().add("table", std::make_shared<TablePlugin>());

    for (auto const& key : keys) {
        AnsiString  key_path = kTestKey + "\\" + key;

        if (auto status = tables::queryKey(key_path, data)) {
            dump(kTestKey, data);
        }
        else
            std::cerr << key_path << " failure: " << status.getMessage() << std::endl;
    }

/*    if (auto status = tables::queryMultipleRegistryKeys(regexes, "", data)) {
        dump(osquery::join(regexes, ", "), data);
    }
    else
        std::cerr << "Failure: " << status.getMessage() << std::endl;
*/

    return ret_code;
}