// HiveCpp.cpp : This file contains the 'main' function. Program execution begins and ends there.
//


#include <array>
#include <iostream>

#include "RegistryKey.h"

using namespace raven_ns;

namespace HiveExploration {
  void RecurseKey(RegistryKey const &root, size_t level, size_t maxDepth) {
    AnsiString  offset(level * 2, ' ');

    for (auto const & valName : root.GetValueNames()) {
      std::cout << offset << "'" << valName << "': '" << root.GetValue(valName) << "'" << std::endl;
    }

    for (auto const& keyName : root.GetSubKeyNames()) {
      std::cout << offset << "  subkey '" << keyName << "'" << std::endl;

      if (level < maxDepth) {
        auto    subKey{ root.OpenSubKey(keyName) };
        RecurseKey(subKey, level + 1, maxDepth);
      }
    }
  }
}

int main()
{
  WideString  hivePath = LR"(C:\Windows\appcompat\Programs\Amcache.hve)";
  //WideString  hivePath = LR"(C:\Temp\Amcache.hve)";
  RegistryKey root = RegistryKey::LoadKey(hivePath, L"");
    
  if (root._hkey == nullptr) {
    std::wcout << L"Key is null" << std::endl;
  }
  else {
    HiveExploration::RecurseKey(root, 0, 3);
  }
}
