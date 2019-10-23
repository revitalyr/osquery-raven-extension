//MemoryRegions.cpp
#include "MemoryRegions.h"

namespace finder {
	MemoryRegion::MemoryRegion(AnsiString const& s)
		: MemoryRegion(&*s.begin(), &*s.begin() + s.length())
	{}

	MemoryRegion::MemoryRegion(WideString const& s)
	{
		WideString::const_pointer	begin{ &*s.begin() };
		WideString::const_pointer	end{ begin + s.size() };

		assign(CharRange{reinterpret_cast<CharRange::value_type const *>(begin), 
						 reinterpret_cast<CharRange::value_type const *>(end)});
	}

	MemoryRegion::MemoryRegion(CharBuffer const& s)
		: MemoryRegion(&*s.begin(), &*s.begin() + s.size())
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
