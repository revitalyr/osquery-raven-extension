//MemoryRegions.h
#pragma once
#include <boost/range/iterator_range.hpp>
#include <boost/iostreams/device/mapped_file.hpp>
#include <boost/iostreams/stream_buffer.hpp>

#include "base_types.h"

namespace finder {
	using		MemoryRegion	= boost::iterator_range<const char*>;

	struct FileMemoryRegion
		: public MemoryRegion
	{
		using		MappedFile = boost::iostreams::stream_buffer<boost::iostreams::mapped_file_source>;
		MappedFile	_mapped_file;

		FileMemoryRegion(FilePath const& fn);
	};
} // namespace finder 
