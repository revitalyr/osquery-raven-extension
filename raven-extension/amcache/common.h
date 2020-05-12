//common.h
#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include <boost/filesystem.hpp>
namespace fs = boost::filesystem;

namespace raven_ns {
  using AnsiString = std::string;
  using WideString = std::wstring;
  using T_String = std::basic_string<TCHAR>;
  using AnsiStringArray = std::vector<AnsiString>;
  using FilePath = fs::path;
} //namespace raven_ns
