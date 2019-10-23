//MemoryRegions.h
#pragma once
#include <boost/range/iterator_range.hpp>
#include <boost/iostreams/device/mapped_file.hpp>
#include <boost/iostreams/stream_buffer.hpp>

#include "base_types.h"

namespace finder {
	using	CharRange = boost::iterator_range<const char*>;

	struct	MemoryRegion
		: public CharRange
	{
					MemoryRegion() = default;
					MemoryRegion(AnsiString const& s);
					MemoryRegion(WideString const& s);
					MemoryRegion(CharBuffer const& s);
					MemoryRegion(CharRange::const_iterator begin, CharRange::const_iterator end);

		AnsiString	get_utf8() const;
	};

	struct FileMemoryRegion
		: public MemoryRegion
	{
		using		MappedFile = boost::iostreams::stream_buffer<boost::iostreams::mapped_file_source>;
		MappedFile	_mapped_file;

					FileMemoryRegion(FilePath const& fn);
	};
} // namespace finder 
