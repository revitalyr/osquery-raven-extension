#pragma once
#define WIN32_LEAN_AND_MEAN
#define BOOST_USE_WINDOWS_H
#define BOOST_BIND_GLOBAL_PLACEHOLDERS

#include <ntstatus.h>
#define WIN32_NO_STATUS
#include <Windows.h>
#include <winternl.h>
#include <ShlObj_core.h>

#include <optional>
#include <iostream>
#include <map>

#include <boost/locale.hpp>
#include <boost/process.hpp>

#include <atlbase.h>
#include <atlsecurity.h>

#include "base_types.h"
