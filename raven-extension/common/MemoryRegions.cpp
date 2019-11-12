//MemoryRegions.cpp
#include "MemoryRegions.h"

namespace finder {
	std::ostream& operator<<(std::ostream& ostr, ByteRange const& range) {
		std::copy(range.begin(), range.end(), std::ostream_iterator<ByteRange::value_type>(ostr, ""));
		return ostr;
	}

	MemoryRegion::MemoryRegion(AnsiString const& s)
		: ByteRange(reinterpret_cast<ByteRange::value_type const *>(&*s.begin()), 
					reinterpret_cast<ByteRange::value_type const *>(&*s.begin() + s.length()))
	{}

	MemoryRegion::MemoryRegion(WideString const& s)
	{
		WideString::const_pointer	begin{ &*s.begin() };
		WideString::const_pointer	end{ begin + s.size() };

		assign(ByteRange{ reinterpret_cast<ByteRange::value_type const*>(begin),
						 reinterpret_cast<ByteRange::value_type const*>(end) });
	}

	MemoryRegion::MemoryRegion(CharBuffer const& s)
		: ByteRange(reinterpret_cast<ByteRange::value_type const*>(&*s.begin()),
			reinterpret_cast<ByteRange::value_type const*>(&*s.begin() + s.size()))
	{}

	MemoryRegion::MemoryRegion(ByteRange::const_iterator begin, ByteRange::const_iterator end)
		: ByteRange(begin, end)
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
