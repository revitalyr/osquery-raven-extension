//test_registry.cpp
#include <iostream>

#include <osquery/registry_interface.h>
#include <osquery/sql.h>
#include <osquery/sql/sqlite_util.h>

#include "AmcacheTablePlugin.h"

using namespace osquery;
using AnsiString = std::string;

const AnsiString kTestKey = "HKEY_APPLICATION_HIVE";

void dump(AnsiString const &key, QueryData const &data, size_t max_rows = 10) {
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
    std::cout << "===================================" << std::endl;
}

int main(int argc, char* argv[]) {
    QueryData       data;
    int             ret_code = 3;
    AnsiStringArray keys{ "InventoryApplicationFile", "InventoryApplication", "InventoryApplicationShortcut",
                                      "InventoryDevicePnp", "InventoryDriverBinary", "InventoryDeviceContainer",
                                      "InventoryDriverPackage",
                                      "File", "Programs" //Older version AmCache.hve files
                                    };
    try {
        registryAndPluginInit();
        SQLiteDBManager::get()->init();

        for (auto const& key : keys) {
            AnsiString  cmd{ "select * from " + key };
            SQL         sql{ cmd };

            if (sql.ok()) {
                dump(key, sql.rows());
            }
            else {
                std::cerr << key << " failure: " << sql.getMessageString() << std::endl;
            }
        }

        ret_code = 0;
    }
    catch (std::exception const& ex) {
        std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
    }


    return ret_code;
}