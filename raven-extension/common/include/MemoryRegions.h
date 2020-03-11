//MemoryRegions.h
#pragma once
#include <ostream>

#include <boost/range/iterator_range.hpp>
#include <boost/iostreams/stream_buffer.hpp>

#include "base_types.h"

namespace finder {
	using	ByteRange = boost::iterator_range<const char*>;

	std::ostream &	operator<<(std::ostream &ostr, ByteRange const &range);

	struct	MemoryRegion
		: public ByteRange
	{
					MemoryRegion() = default;
					MemoryRegion(AnsiString const& s);
					MemoryRegion(WideString const& s);
					MemoryRegion(CharBuffer const& s);
					MemoryRegion(ByteRange::const_iterator begin, ByteRange::const_iterator end);

		AnsiString	get_utf8() const;
	};
} // namespace finder 
