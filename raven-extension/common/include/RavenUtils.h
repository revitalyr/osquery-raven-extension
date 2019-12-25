//RavenUtils.h

#pragma once

#include <boost/property_tree/ptree.hpp>
#include <boost/static_assert.hpp>
#include <boost/system/error_code.hpp>
#include <boost/numeric/conversion/converter.hpp>

#include "base_types.h"

namespace raven_utils_ns {

namespace		pt			= boost::property_tree;
using			ptree		= pt::ptree;

using			error_code	= boost::system::error_code;
using			size_t2uint = boost::numeric::converter<unsigned int, size_t>;
using			dist2uint64 = boost::numeric::converter<uint64_t, decltype(std::distance<char*>(0,0))>;
using			int642int32_t=boost::numeric::converter<int32_t, int64_t>;

AnsiString		to_string		(error_code const	& ec);
AnsiString		to_string		(TimeSpan const		& duration);
AnsiString		to_string		(TimePoint const	& tp);
AnsiString		dump			(pt::ptree const	& pt, 
								 AnsiString const	& indent = "");
AnsiString		hexdump			(char const			* p, 
								 size_t				  size,
								 ptrdiff_t			  offset = 0);

#define	DECLARE_FROM_STRING( Type )	bool 	from_string (AnsiString const & s, Type & v, bool & succeeded);	\
									Type	Type##_from_string (AnsiString const & s);

				DECLARE_FROM_STRING (TimeSpan)
				DECLARE_FROM_STRING (AnsiString)
				DECLARE_FROM_STRING (FilePath)
				DECLARE_FROM_STRING (int)
				DECLARE_FROM_STRING (uint16_t)
				DECLARE_FROM_STRING (uint64_t)
				DECLARE_FROM_STRING(ptree)

#undef	DECLARE_FROM_STRING

FilePath		shared_obj_deco	(FilePath const & path);
FilePath		normalize_filename(FilePath const & filename);
void			zero_file		(FilePath const& file);
void			delete_file		(FilePath const& file);
void			delete_file		(FilePath const& file, boost::system::error_code ec);
bool			rename_file		(FilePath const& old_file, FilePath const& new_file);
void			delete_folder	(FilePath const& dir);
bool			ensure_folder_exist(FilePath const& dir);


//http://stackoverflow.com/questions/8154107/how-do-i-merge-update-a-boostproperty-treeptree
template<typename T>
inline void traverse_recursive(const pt::ptree &parent, const pt::ptree::path_type &childPath, const pt::ptree &child, T &method) {

	method(parent, childPath, child);

	for (pt::ptree::const_iterator it = child.begin(); it != child.end(); ++it) {
		pt::ptree::path_type curPath = childPath / pt::ptree::path_type(it->first);
		traverse_recursive(parent, curPath, it->second, method);
	}
}

//http://stackoverflow.com/questions/15763937/unused-parameter-in-c11/15786377
template<class... T> 
inline void unused(T&&...) {
}

#ifdef _LINUX
  AnsiString      pseudo_file_to_string(FilePath const &filename);
#endif //_LINUX
} //namespace raven_utils_ns 

std::ostream& operator<<(std::ostream& out, CharBuffer const& buf);

