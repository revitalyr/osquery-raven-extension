//RavenUtils.cpp
#include "RavenUtils.h"

#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/json_parser.hpp>

#include <boost/unordered_map.hpp>
#include <boost/assign.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/chrono/chrono_io.hpp>

#include <boost/dll/shared_library.hpp>


namespace raven_utils_ns {


AnsiString to_string(TimeSpan const &d) {
	using namespace boost::chrono;
	std::ostringstream	strm;

	if (duration_cast<Minutes>(d) == d)
		strm << duration_cast<minutes>(d);
	else if (duration_cast<Seconds>(d) == d)
		strm << duration_cast<seconds>(d);
	else if (duration_cast<Milliseconds>(d) == d)
		strm << duration_cast<milliseconds>(d);
	else if (duration_cast<Microseconds>(d) == d)
		strm << duration_cast<microseconds>(d);
	else
		strm << typeid(d).name() << ": " << d.count();

	return strm.str();
}

AnsiString to_string(TimePoint const & tp) {
	std::time_t		now = SystemClock::to_time_t(tp);
	return std::ctime(&now);
}


AnsiString  dump(boost::property_tree::ptree const& pt, AnsiString const& indent) {
	std::ostringstream	result;

	for (auto& node : pt) {
		result << indent << node.first;

		AnsiString value = boost::trim_copy(node.second.get_value(""));

		if (!value.empty())
			result << ": '" << value << "'";
		result << "\n";

		result << dump(node.second, indent + "    ");
	}

	return result.str();
}

//https://stackoverflow.com/questions/16804251/how-would-i-create-a-hex-dump-utility-in-c?utm_medium=organic&utm_source=google_rich_qa&utm_campaign=google_rich_qa
AnsiString hexdump(char const * p, size_t size, ptrdiff_t offset) {
	using namespace		std;
	std::ostringstream	result;

    result << hex << setfill('0');
	
	for(size_t address = 0; address < size; ++address) {
        size_t	nread;
        uint8_t	buf[16];
		char	dot {'.'};
        
        for(nread = 0; nread < sizeof(buf) && ((nread + address) < size); ++nread )
			buf[nread] = p[nread + address];
        if( nread == 0 ) break;
        
        // Show the address
        result << setw(18) << (address + offset);

        // Show the hex codes
        for(size_t i = 0; i < sizeof(buf); ++i) {
            if( i % 8 == 0 ) result << ' ';
	        if( i < nread )
                result << ' ' << setw(2) << static_cast<unsigned>(buf[i]);
            else 
                result << "   ";
        }

        result << "  ";
        for(size_t i = 0; i < nread; i++) {
            result << static_cast<char>(isgraph(buf[i]) ? buf[i] : dot);
        }
        
        result << "\n";
        address += sizeof(buf);
    }
	
	return result.str();
}

AnsiString to_string(boost::system::error_code const & ec) {
	std::ostringstream	buf;

	buf << boost::system::system_error(ec).what() << " (" << ec << ")";

	return buf.str();
}

template <typename T>
inline T from_string(AnsiString const & s, AnsiString const & msg) {
	T		v;
	bool	succeeded;

	if (!from_string(s, v, succeeded))
		BOOST_THROW_EXCEPTION(std::runtime_error(msg + " string '" + s + "'"));

	return v;
}


bool from_string(AnsiString const & s, TimeSpan & v, bool & succeeded) {
	std::istringstream	strm(s);
	TimeSpan			bd;

	strm >> bd;

	if ( (succeeded = (strm.eof() || strm.good())) ) {
		v = bd;
	}

	return succeeded;
}

TimeSpan TimeSpan_from_string(AnsiString const & s) {
	return from_string<TimeSpan>(s, "Bad time");
}

bool from_string(AnsiString const & s, AnsiString & v, bool & succeeded) {
	v = s;
	succeeded = true;	//???
	return succeeded;
}

AnsiString AnsiString_from_string(AnsiString const & s) {
	return from_string<AnsiString>(s, "Bad string");
}

bool from_string(AnsiString const & s, FilePath & v, bool & succeeded) {
	v = s;
	succeeded = (v.string() == s);//???
	return succeeded;
}

FilePath FilePath_from_string(AnsiString const & s) {
	return from_string<FilePath>(s, "Bad file path");
}

bool from_string(AnsiString const & s, int & v, bool & succeeded) {
	if ((succeeded = !s.empty())) {
		try {
			v = std::stoi(s);
		}
		catch (...) {
			succeeded = false;
		}
	}
	return succeeded;
}

int int_from_string(AnsiString const & s) {
	return from_string<int>(s, "Bad digital");
}

bool from_string(AnsiString const & s, uint16_t & v, bool & succeeded) {
	uint64_t	tmp;

	if (from_string(s, tmp, succeeded))
		succeeded = !((static_cast<int64_t>(tmp) < 0) || (tmp > UINT16_MAX));

	return succeeded;
}

uint16_t uint16_t_from_string(AnsiString const & s) {
	return from_string<uint16_t>(s, "Bad uint16_t");
}

bool from_string(AnsiString const & s, uint64_t & v, bool & succeeded) {
	if ((succeeded = !s.empty())) {
		try {
			v = std::stoll(s);
		}
		catch (...) {
			succeeded = false;
		}
	}
	return succeeded;
}

uint64_t uint64_t_from_string(AnsiString const & s) {
	return from_string<uint64_t>(s, "Bad uint64_t");
}

FilePath shared_obj_deco(FilePath const & path) {
	if (!path.has_extension()) {
		FilePath	p{ path };

		return p.replace_extension(boost::dll::shared_library::suffix());
	}

	return path;
}

FilePath normalize_filename(FilePath const & filename) {
	//using namespace boost;
	//3.282 Portable Filename Character Set http://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap03.html#tag_03_282
	//return erase_all_regex_copy(filename.string(), regex("[^[:alnum:]\\._-]+"));	AddressSanitizer: double-free
	AnsiString	src{ filename.string() };
	AnsiString	result;

	std::copy_if(src.begin(), src.end(), std::back_inserter(result), [](char c) -> bool { return (isalnum(c) || (c=='.') || (c=='_') || (c=='-')); });
	return result;
}

void zero_file(FilePath const& file)
{
	static INT64 zero_buf[1024 * 1024];
	int f = -1;
	if ((f = posix_open(file.string().c_str(), O_RDWR)) != -1) {
		UINT64 size;
		posix_lseek(f, 0, SEEK_END);
#if defined (_WIN32)
		size = _lseeki64(f, 0, SEEK_CUR);
#elif defined (_LINUX)
		size = lseek64(f, 0, SEEK_CUR);
#elif defined (_MACOSX)
		size = lseek(f, 0, SEEK_CUR);
#endif
		posix_lseek(f, 0, SEEK_SET);

		if (size != (INT64)-1) {
			while (size > 0) {
				if (size >= sizeof(zero_buf)) {
					(void) posix_write(f, zero_buf, sizeof(zero_buf));
					size -= sizeof(zero_buf);
				} else {
					(void) posix_write(f, zero_buf, (unsigned int)size);
					size = 0;
				}
			}
		}
		posix_close(f);
	}
}

void delete_folder(FilePath const& dir)
{
	try {
		boost::system::error_code ec;
		if (fs::exists(dir, ec)) {
			for (fs::recursive_directory_iterator it(dir, ec), end; it != end && !ec; ++it) {
				if (!fs::is_directory(it->status(ec))) {
					fs::permissions(it->path(), fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
					fs::remove(it->path(), ec);
				}
			}
			fs::remove_all(dir, ec);
		}
	}
	catch (std::exception&) {
	}
}

void delete_file(FilePath const& file, boost::system::error_code ec) {
	fs::permissions(file, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);

	if (!ec) {
		fs::remove(file, ec);
	}
}

void delete_file(FilePath const& file) {
	boost::system::error_code ec;

	delete_file(file, ec);
	if (ec) 
		BOOST_THROW_EXCEPTION(std::runtime_error("file '" + file.string() + "': " + to_string(ec)));
}

bool rename_file(FilePath const& old_file, FilePath const& new_file)
{
	boost::system::error_code ec;
	if (fs::exists(new_file, ec) && !ec)
		delete_file(new_file);
	fs::rename(old_file, new_file, ec);

	return !ec;
}

bool ensure_folder_exist(FilePath const& dir)
{
	boost::system::error_code ec;

    if (!fs::exists(dir, ec)) 
        fs::create_directory(dir, ec);

	return !ec;
}

#ifdef _LINUX
	AnsiString pseudo_file_to_string(FilePath const &filename) {
		using namespace std;
		ifstream		file(filename.c_str());
		AnsiString		result((istreambuf_iterator<char>(file)),
								istreambuf_iterator<char>());

		return result;
	}
#endif //_LINUX
} //namespace raven_utils_ns 

std::ostream& operator<<(std::ostream& out, CharBuffer const& buf) {
	boost::io::ios_flags_saver ifs(out);

	for (auto c : buf) {
		if (isgraph(c))
			out << c;
		else
			out << std::hex << std::showbase << (uint8_t)c;
	}

	return out;
}
