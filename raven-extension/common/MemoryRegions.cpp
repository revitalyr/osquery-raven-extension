//MemoryRegions.cpp
#include "MemoryRegions.h"

namespace finder {
	MemoryRegion::MemoryRegion(AnsiString const& s)
		: CharRange(&*s.begin(), &*s.begin() + s.length())
	{}

	MemoryRegion::MemoryRegion(CharRange::const_iterator begin, CharRange::const_iterator end)
		: CharRange(begin, end)
	{}

	AnsiString	MemoryRegion::get_utf8() const {
		return AnsiString(begin(), end());
	}

	FileMemoryRegion::FileMemoryRegion(FilePath const& fn) 
		: _mapped_file(fn)
	{
		assign(boost::make_iterator_range(_mapped_file->begin(), _mapped_file->end()));
	}
} // namespace finder 
