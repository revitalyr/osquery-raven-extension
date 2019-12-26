//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <stdio.h>

#include <iostream>
#include <chrono>
#include <set>

#include <boost/algorithm/string/join.hpp>
#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>
#include <boost/format.hpp>

#include <unicode/regex.h>

#include "memlightgrep.h"
#include "lg_tests_utils.h"
#include "TempFiles.h"
#include "RavenUtils.h"
#include "TestEnv.h"
#include "UniConv.h"

using namespace	std::literals;
using namespace	raven_utils_ns;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	char const	MEMKEEPER_SHELL[]		{ "memkeeper" };
	FilePath	BIN_PATH				{ boost::dll::program_location().parent_path().string() };
	char const	MEMKEEPER_BINARY[]		{ "memkeeper" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep_mem_extension" };
	char const	LGM_EXTENSION_LOG[]		{ "lightgrep_mem_extension.log" };
#ifdef _WIN32
    AnsiString	PIPE_PATH				{ R"(\\.\pipe\shell.em)" };
#else
	AnsiString	PIPE_PATH				{ R"(/tmp/shell.em)" };
#endif

	TimeSpan	START_EXTENSION_TIMEOUT	{ Seconds(10) };
	TimeSpan	STOP_EXTENSION_TIMEOUT	{ Seconds(10) };
	TimeSpan	LOG_EXTENSION_TIMEOUT	{ Seconds(10) };

	bool is_elevated() {
#ifdef _WIN32
		using				HandleRef	= std::remove_pointer<HANDLE>::type;
		using				SafeHandle	= std::unique_ptr<HandleRef, void(*)(HandleRef*)>;
		bool				yes{ false };
		HANDLE				h;

		if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) {
			SafeHandle		h_guard{ h, [](HANDLE h) {if (h) CloseHandle(h); } };
			TOKEN_ELEVATION elevation{ sizeof(TOKEN_ELEVATION) };
			DWORD			ret_size;

			if (GetTokenInformation(h, TokenElevation, &elevation, sizeof(elevation), &ret_size)) {
				yes = (elevation.TokenIsElevated != 0);
			}
		}

		return yes;
#else
        return true;
#endif
	}
}

AnsiString	RavenMemLightgrepTest::make_sql(AnsiStringArray const& patterns, AnsiStringArray const& encodings, Where expr) {
	using namespace std;
	using namespace boost::algorithm;
	AnsiStringArray	temp;
	ostringstream	result;
	AnsiString		field;

	result << "SELECT * FROM lightgrep_mem WHERE (";

	switch (expr) {
		case Where::EQ:
			field = "keyword";
			//no break
		case Where::REGEXP:
			if (field.empty())
				field = "regexp";

			std::transform(	patterns.begin(), patterns.end(),
							std::back_inserter(temp),
							[&field](auto const& p) { return " " + field + "='" + p + "'"; });
			result << join(temp, " OR ");
			break;

		case Where::IN:
			result << " keyword in (";
			std::transform(	patterns.begin(), patterns.end(), 
							std::back_inserter(temp),
							[](auto const& p) { return "'" + p + "'"; });
			result << join(temp, ", ") << ")";
			break;

		default:
			throw std::runtime_error("Unknown Where=" + std::to_string(static_cast<int>(expr)));
	}

	result << ")";
	if (!encodings.empty()) {
		temp.resize(0);
		result << " AND encodings in (";
		std::transform(	encodings.begin(), encodings.end(),
						std::back_inserter(temp),
						[](auto const& e) { return "'" + e + "'"; });
		result << join(temp, ", ") << ")";
	}

	result << ";";

	return result.str();
}

void RavenMemLightgrepTest::query(AnsiStringArray const& patterns, AnsiStringArray const& encodings, Where expr, Pointers const& known, Rows& result) {
	using	Pointers = std::set<void const*>;
	using	Differences = std::vector<void const*>;

	try {
		AnsiString		sql{ make_sql(patterns, encodings, expr) };
		osquery::Status	st{ _osq_client->query(sql, result) };
		Pointers		found;
		Differences		diff;

		LOG(INFO) << sql;

		TearDown();

		ASSERT_TRUE(st.ok()) << st.getMessage();
		LOG(INFO) << to_string(result);

		for (auto const& row : result) {
			auto const& offset{ row.at("offset") };
			void const* ptr{ reinterpret_cast<void const*>(std::stoll(offset)) };
			found.insert(ptr);
		}

		ASSERT_GT(found.size(), 0) << "sql: '" << sql << "'";

		std::set_difference(known.begin(), known.end(),
			found.begin(), found.end(),
			std::inserter(diff, diff.begin()));

		ASSERT_TRUE(diff.empty()) << "diff: " << to_string(diff, ", ");
	}
	catch (std::exception const& ex) {
		FAIL() << "Exception " << typeid(ex).name() << ": " << ex.what();
	}
	catch (...) {
		FAIL() << "Unknown exception ";
	}
}

RavenMemLightgrepTest::RavenMemLightgrepTest() { 
}

RavenMemLightgrepTest::~RavenMemLightgrepTest() {
}

void RavenMemLightgrepTest::SetUp() {
	using namespace	boost;
	
	LightGrepTest::SetUp();
	ASSERT_FALSE(HasFatalFailure());

	using			PATH = std::vector<FilePath>;
	AnsiString		line;
	auto		  & report_pipe{ TestEnv::instance->_report_pipe };
	PATH			path{ BIN_PATH };
	FilePath		shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath		extension_path{ bp::search_path(LGM_EXTENSION_BINARY, path) };

	_memkeeper_path =bp::search_path(MEMKEEPER_SHELL, path);
	ASSERT_TRUE(is_elevated());
	ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
	ASSERT_FALSE(_memkeeper_path.empty()) << "Could not find path to '" << MEMKEEPER_SHELL << "'";
	ASSERT_FALSE(extension_path.empty()) << "Could not find path to '" << LGM_EXTENSION_BINARY << "' relative to '" << BIN_PATH.string() << "'";

	_osqueryi = bp::child(	  shell_path
							, bp::args += {	  "--allow_unsafe"
											, "--verbose"
											, "--disable_extensions=false"
											, "--extensions_socket", PIPE_PATH
											, "--extension", extension_path.string()
										  }
							, bp::std_in < _osq_cmd
						 );

	ASSERT_TRUE(_osqueryi.running());

	ASSERT_TRUE(report_pipe.wait(START_EXTENSION_TIMEOUT) && report_pipe.pop_front(line, false))
		<< "no messages within " << raven_utils_ns::to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "LightgrepMem::columns");

	ASSERT_TRUE(report_pipe.wait(START_EXTENSION_TIMEOUT) && report_pipe.pop_front(line, false))
		<< "no messages within " << raven_utils_ns::to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "lightgrep_mem_extension started");

#ifdef _WIN32
	for (auto limit{ SystemClock::now() + START_EXTENSION_TIMEOUT }; SystemClock::now() < limit; std::this_thread::yield())
		if (WaitNamedPipe(PIPE_PATH.c_str(), static_cast<DWORD>((1ms).count())))
			break;
#endif

	_osq_client = ClientOSQPtr(new ClientOSQPtr::element_type(PIPE_PATH));
}

void RavenMemLightgrepTest::TearDown() {
	{
		_memkeeper.terminate();
	}

	_osq_client.reset();
	_osq_cmd << ".exit" << std::endl;
	_osq_cmd.pipe().close();
	
	LightGrepTest::TearDown();

	if (!_osqueryi.wait_for(std::chrono::seconds(boost::chrono::duration_cast<boost::chrono::seconds>(STOP_EXTENSION_TIMEOUT).count()))) {
		_osqueryi.terminate();
		FAIL()<< "exceeded STOP_EXTENSION_TIMEOUT " << raven_utils_ns::to_string(STOP_EXTENSION_TIMEOUT);
	}

	ASSERT_EQ(_osqueryi.exit_code(), 0);
}

void RavenMemLightgrepTest::start_memkeeper(AnsiStringArray const& str_patterns, AnsiStringArray const& encodings, PatternKind kind, CaseSensitive case_sens,
											AnsiString const& search_area, Automaton automaton,	Pointers* pointers) {
	try {
		TestEnv		  &	test_env	{ *TestEnv::instance };
		char const	  *	shared_name	{ TestEnv::instance->shared_name() };
		TestParams	  * test_params;
		bp::ipstream	out;
		ptrdiff_t		base_ptr;

		pointers->clear();
		if (_memkeeper.running()) {
			_memkeeper.terminate();
		}

		fill_case(str_patterns, encodings, kind, case_sens, search_area, automaton, &test_params);

		test_env._shared_mem.truncate(test_params->_data_holder.size());
		test_env._shared_range = TestEnv::SharedRange{ test_env._shared_mem, ipc::read_write };
		memcpy(test_env._shared_range.get_address(), test_params->_data_holder.data(), test_params->_data_holder.size());
			
		_memkeeper = bp::child(_memkeeper_path, bp::args += {shared_name, TestEnv::instance->event_name().c_str()}, bp::std_out > out);
		ASSERT_TRUE(_memkeeper.running());

		out >> std::hex >> base_ptr;

		using namespace icu;
		auto const			  &	zones{ test_params->_zones };

		for (auto const& pat : str_patterns) {
			for (size_t enc_no = 0; enc_no < encodings.size(); ++enc_no) {
				auto const	  & encoding{ encodings[enc_no] };
				UErrorCode		status{ U_ZERO_ERROR };
				UniConv			uni_conv{ encoding };
				CharBuffer		chars{ uni_conv.fromUTF8(pat) };
				uint32_t		flags{ get_icu_flags(case_sens, kind) };
				UnicodeString	re_str{ chars.data(), static_cast<int32_t>(chars.size()), encoding.c_str() };
				RegexMatcher	re{ re_str, flags, status };
				auto const	  & zone{ zones[enc_no] };
				UnicodeString	u_str(zone._data.begin(), std::distance(zone._data.begin(), zone._data.end()), encoding.c_str());
				
				ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail: " << u_errorName(status);

				re.reset(u_str);
				while (re.find(status)) {
					auto		addr = base_ptr + re.start(status);
					pointers->insert(reinterpret_cast<Pointers::value_type>(addr));
				}
			}
		}
		LOG(INFO) << "_memkeeper: '" << search_area << "' at " << std::hex << std::setfill('0') << std::setw(18) << base_ptr;
	}
	catch (std::exception const& ex) {
		std::stringstream	msg;
		msg << typeid(ex).name() << ": " << ex.what();
		LOG(ERROR) << msg.str();
		FAIL() << msg.str();
	}
}

TEST_F(RavenMemLightgrepTest, RegExpSearch) {
	AnsiString		search_area{ R"("My name's Sawyer. 'The Adventures of Huckleberry Finn', published in 1885.)" };
	AnsiStringArray	patterns{ R"(([A-Za-z]awyer|[A-Za-z]inn)[^a-zA-Z])" };
	AnsiStringArray	encodings{ u8"UTF-16LE" };
	Rows			res;
	Pointers		pointers;

	start_memkeeper(patterns, encodings, PatternKind::GREP, CaseSensitive::Yes, search_area, Automaton::NFA, &pointers);
	query(patterns, encodings, Where::REGEXP, pointers, res);

	//ASSERT_EQ(res_eqs, res_ins) <<	"patterns: '" << to_string(patterns) << "'"
	//								"\nres_eqs: '" << to_string(res_eqs) << "'"
	//								"\nres_ins: '" << to_string(res_ins) << "'";
}

TEST_F(RavenMemLightgrepTest, SimpleSearch) {
	using namespace boost::algorithm;
	AnsiStringArray	patterns{ "123", "abc" };
	AnsiStringArray	encodings{ u8"UTF-16LE", u8"UTF-32BE" };
	Rows			res_eqs, res_ins;
	Pointers		pointers;

	start_memkeeper(patterns, encodings, PatternKind::FixedString, CaseSensitive::Yes, join(patterns, " "), Automaton::DFA, &pointers);
	query(patterns, {}, Where::EQ, pointers, res_eqs);
	query(patterns, {}, Where::IN, pointers, res_ins);

	ASSERT_EQ(res_eqs, res_ins) <<	"patterns: '" << to_string(patterns) << "'"
									"\nres_eqs: '" << to_string(res_eqs) << "'"
									"\nres_ins: '" << to_string(res_ins) << "'";
}

TEST_F(RavenMemLightgrepTest, ReportBadSyntaxSQL) {
	//AnsiString		sql{ "SELECT * FROM lightgrep_mem WHERE keyword='' AND encodings='bad encoding';" };
	AnsiString		sql{ "SELECT * FROM lightgrep_mem WHERE just garbage;" };
	Rows			result;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_FALSE(st.ok());
	ASSERT_EQ("Error running query: near \"garbage\": syntax error", st.getMessage());
}

void RavenMemLightgrepTest::compare_qh(FilePath const& f, std::string qh) {
	Rows result;
	AnsiString		sql{ "select qh from quick_hash where path='" + f.string() + "';" };

	LOG(INFO) << sql;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	LOG(INFO) << to_string(result);

	ASSERT_TRUE(result[0].at("qh") == qh) << to_string(result) << std::endl << "expected qh: " << qh;
}

#include <boost/uuid/detail/md5.hpp>
#include <boost/algorithm/hex.hpp>

using boost::uuids::detail::md5;

std::string digest_string(md5::digest_type const& digest)
{
	const auto charDigest = reinterpret_cast<const char*>(&digest);
	std::string result;
	boost::algorithm::hex_lower(charDigest, charDigest + sizeof(md5::digest_type), std::back_inserter(result));
	return result;
}

std::string qh(FilePath const& fp) {
	md5 hash;
	md5::digest_type digest;

	boost::system::error_code ec;
	size_t file_size = (size_t)fs::file_size(fp, ec);
	if (file_size > QH_DATA_LEN)
		file_size = QH_DATA_LEN;

	std::ifstream f(fp.string(), std::ios::in | std::ios::binary);
	if (!f.is_open()) {
		return "";
	}
	std::vector<char> buf(file_size, '\0');
	f.read(buf.data(), file_size);
	if (!f && !f.eof()) {
		return "";
	}
	if (file_size) {
		hash.process_bytes(buf.data(), file_size);
	}

	hash.get_digest(digest);
	return digest_string(digest);
}

TEST_F(RavenMemLightgrepTest, QuickHashPredefined) {
	TempDir::Ptr temp_dir = TempDir::create("qh_tests");
	{
		// empty file
		auto work_file = temp_dir->get_file("qh_empty", "", TempDir::Create::Permanent);
		auto fp = work_file->path();
		{
			fs::ofstream f(fp.string());
		}
		compare_qh(fp, "d41d8cd98f00b204e9800998ecf8427e");
	}
	{
		// zero file
		auto work_file = temp_dir->get_file("qh_zero", "", TempDir::Create::Permanent);
		auto fp = work_file->path();
		{
			fs::ofstream f(fp.string());
			std::vector<char> buf(QH_DATA_LEN, '\0');
			f.write(buf.data(), QH_DATA_LEN);
		}
		compare_qh(fp, "348a9791dc41b89796ec3808b5b5262f");
	}
	{
		// filled file, bigger size
		auto work_file = temp_dir->get_file("qh_filled", "", TempDir::Create::Permanent);
		auto fp = work_file->path();
		{
			fs::ofstream f(fp.string());
			std::vector<char> buf(QH_DATA_LEN+1, 0xFF);
			f.write(buf.data(), QH_DATA_LEN+1);
		}
		compare_qh(fp, "827f263ef9fb63d05499d14fcef32f60");
	}
	{
		// hash dir
		Rows			result;
		AnsiString		sql{ "select qh from quick_hash where directory='" + temp_dir->path().string() + "';" };
		osquery::Status	st{ _osq_client->query(sql, result) };
		ASSERT_TRUE(st.ok()) << st.getMessage();

		std::set<std::string> qhs = {
			{"d41d8cd98f00b204e9800998ecf8427e"},
			{"348a9791dc41b89796ec3808b5b5262f"},
			{"827f263ef9fb63d05499d14fcef32f60"}
		};

		for (auto const& row : result) {
			auto const& offset{ row.at("qh") };
			ASSERT_TRUE(qhs.count(offset) == 1) << "offset " << offset << " not found";
		}
	}
}

TEST_F(RavenMemLightgrepTest, QuickHashOwnImage) {
	auto fp = boost::dll::program_location();
	compare_qh(fp, qh(fp));
}
