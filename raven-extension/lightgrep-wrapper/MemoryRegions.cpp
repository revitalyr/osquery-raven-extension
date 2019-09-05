//MemoryRegions.cpp
#include "pch.h"

#include "MemoryRegions.h"

namespace finder {
	FileMemoryRegion::FileMemoryRegion(FilePath const& fn) 
		: _mapped_file(fn)
	{
		assign(boost::make_iterator_range(_mapped_file->begin(), _mapped_file->end()));
	}
} // namespace finder 
