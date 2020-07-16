#pragma once
#define WIN32_LEAN_AND_MEAN
#define BOOST_USE_WINDOWS_H
#define BOOST_BIND_GLOBAL_PLACEHOLDERS

#include <ShlObj_core.h>

#include <optional>
#include <iostream>
#include <map>

#include <boost/locale.hpp>
#include <boost/spirit/home/classic/core.hpp>
#include <boost/spirit/home/classic/utility/chset.hpp>
#include <boost/bind.hpp>
#include <boost/interprocess/file_mapping.hpp>
#include <boost/interprocess/mapped_region.hpp>

#include <atlsecurity.h>

#include "base_types.h"
