//Utils.h
#pragma once

#include <string>

using AnsiString = std::string;
using WideString = std::wstring;

AnsiString  status_2_string(AnsiString const& title, long err);
