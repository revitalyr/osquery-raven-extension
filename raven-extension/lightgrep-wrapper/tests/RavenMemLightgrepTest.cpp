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
#include <boost/algorithm/hex.hpp>

#include <openssl/md5.h>

#include "memlightgrep.h"
#include "lg_tests_utils.h"
#include "TempFiles.h"
#include "RavenUtils.h"
#include "TestEnv.h"
#include "fields_names.h"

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

void RavenMemLightgrepTest::test_eq_in(AnsiStringArray const& patterns, AnsiStringArray const& encodings, Pointers const& known) {
	Rows			res_eqs, res_ins;

	query(make_sql(patterns, encodings, Where::EQ), known, &res_eqs);
	query(make_sql(patterns, encodings, Where::IN), known, &res_ins);

	for (auto const& enc : encodings) {
		for (auto const& row_eqs : boost::adaptors::filter(res_eqs,
			[&enc](Rows::value_type const& row) {
				return row.at(FLD_ENCODINGS) == enc;
			})) {
			auto	row_ins = boost::range::find_if(res_ins,
				[&enc, &row_eqs](Rows::value_type const& r) {
					return r.at(FLD_ENCODINGS) == enc && r.at(FLD_OFFSET) == row_eqs.at(FLD_OFFSET);
				});

			EXPECT_NE(row_ins, res_ins.end()) << "encoding: " << enc
				<< "\nrow_eqs: '" << to_string(row_eqs) << "'";
		}
	}
}

void RavenMemLightgrepTest::query(AnsiString const& orig_sql, Pointers const& known, Rows *result, CheckDiff check_diff) {
	using	Differences = std::vector<void const*>;

	try {
		TearDownGuard	teardown_guard(*this);
		AnsiString		sql(orig_sql.substr(0, orig_sql.length() - 1) + ';');
		osquery::Status	st{ _osq_client->query(sql, *result) };

		LOG(INFO) << sql;
		ASSERT_TRUE(st.ok()) << st.getMessage();
		LOG(INFO) << to_string(*result);

		if (check_diff == CheckDiff::Yes) {
			Pointers	found;
			Differences	diff;

			for (auto const& row : *result) {
				auto const& offset{ row.at(FLD_OFFSET) };
				void const* ptr{ reinterpret_cast<void const*>(std::stoll(offset)) };
				found.insert(ptr);
			}

			ASSERT_GT(found.size(), 0) << "sql: '" << sql << "'";

			std::set_difference(known.begin(), known.end(),
				found.begin(), found.end(),
				std::inserter(diff, diff.begin()));

			ASSERT_TRUE(diff.empty()) << "diff: " << to_string(diff, ", ");
		}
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
#else
    sleep(1);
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
		LOG(ERROR)<< "exceeded STOP_EXTENSION_TIMEOUT " << raven_utils_ns::to_string(STOP_EXTENSION_TIMEOUT);
	}

	EXPECT_EQ(_osqueryi.exit_code(), 0);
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

        {
            TestEnv::SharedRange empty;
            test_env._shared_range.swap(empty);
        }
		test_env._shared_mem.truncate(test_params->_data_holder.size());
		test_env._shared_range = TestEnv::SharedRange{ test_env._shared_mem, ipc::read_write };
		memcpy(test_env._shared_range.get_address(), test_params->_data_holder.data(), test_params->_data_holder.size());
			
		_memkeeper = bp::child(_memkeeper_path, bp::args += {shared_name, TestEnv::instance->event_name().c_str()}, bp::std_out > out);
		ASSERT_TRUE(_memkeeper.running());

		out >> std::hex >> base_ptr;

		for (auto const& zone : test_params->_zones) {
			for (auto const& hit : zone._expected_hits) {
				auto		addr = base_ptr + hit.Start;
				pointers->insert(reinterpret_cast<Pointers::value_type>(addr));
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
	query(make_sql(patterns, encodings, Where::EQ), pointers, &res);
}

TEST_F(RavenMemLightgrepTest, SimpleSearch) {
	using namespace boost::algorithm;

	TearDownGuard	teardown_guard(*this);
	AnsiStringArray	patterns{ rand_str(10, 1234567), rand_str(20, 1234567) };
	AnsiStringArray	encodings{ u8"UTF-16LE", u8"UTF-32BE" };
	Pointers		pointers;

	start_memkeeper(patterns, encodings, PatternKind::FixedString, CaseSensitive::Yes, join(patterns, " "), Automaton::DFA, &pointers);
	test_eq_in(patterns, encodings, pointers);
}

TEST_F(RavenMemLightgrepTest, ReportBadSyntaxSQL) {
	AnsiString		sql{ "SELECT * FROM lightgrep_mem WHERE just garbage;" };
	Rows			result;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_FALSE(st.ok());
	ASSERT_EQ("near \"garbage\": syntax error", st.getMessage());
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

std::string digest_string(unsigned char* charDigest)
{
	std::string result;
	boost::algorithm::hex_lower(charDigest, charDigest + MD5_DIGEST_LENGTH, std::back_inserter(result));
	return result;
}

std::string qh(FilePath const& fp) {
    MD5_CTX md5ctx;
	boost::system::error_code ec;

	size_t file_size = (size_t)fs::file_size(fp, ec);
	if (file_size > QH_DATA_LEN)
		file_size = QH_DATA_LEN;

	std::ifstream f(fp.string(), std::ios::in | std::ios::binary);
	if (!f.is_open()) {
		return "";
	}

    MD5_Init(&md5ctx);
	std::vector<char> buf(file_size, '\0');
    auto readed = 0;
    do {
        f.read(&buf[readed], file_size - readed);
        if (!f && !f.eof()) {
            return "";
        }
        readed += f.gcount();
    } while (readed != file_size);

	MD5_Update(&md5ctx, buf.data(), file_size);

    unsigned char digest[MD5_DIGEST_LENGTH];
    MD5_Final(digest, &md5ctx);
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

TEST_F(RavenMemLightgrepTest, KeywordsFileSimple) {
	std::string f1 = "TWljcm9zb2Z0Cg=="; // Microsoft
	std::string f2 = "Microsoft";
	AnsiString	sql1{ "select process,image,offset,offset_end,keyword,context,encodings from lightgrep_virtual_mem where process='memkeeper.exe' and keywords_file='" + f1 + "';" };
	AnsiString	sql2{ "select process,image,offset,offset_end,keyword,context,encodings from lightgrep_virtual_mem where process='memkeeper.exe'and keyword='" + f2 + "';" };

	if (_memkeeper.running()) {
		_memkeeper.terminate();
	}

	_memkeeper = bp::child(_memkeeper_path);
	ASSERT_TRUE(_memkeeper.running());

	LOG(INFO) << sql1;
	Rows result1;
	osquery::Status	st1{ _osq_client->query(sql1, result1) };
	ASSERT_TRUE(st1.ok()) << st1.getMessage();

	LOG(INFO) << sql2;
	Rows result2;
	osquery::Status	st2{ _osq_client->query(sql2, result2) };
	ASSERT_TRUE(st2.ok()) << st2.getMessage();

	ASSERT_TRUE(result1 == result2) << to_string(result1) << std::endl << "expected: " << to_string(result2);

	_memkeeper.terminate();
}

TEST_F(RavenMemLightgrepTest, KeywordsFileFull) {
	// Microsoft	UTF-8	0	0	0
	// Windows		UTF-8	0	0	0
	std::string f1 = "TWljcm9zb2Z0CVVURi04CTAJMAkwCldpbmRvd3MJCVVURi04CTAJMAkw";

	AnsiString	sql1{ "select * from lightgrep_virtual_mem where process='memkeeper.exe' and keywords_file='" + f1 + "' order by offset;" };
	AnsiString	sql2{ "select * from lightgrep_virtual_mem where process='memkeeper.exe'and (keyword='Microsoft' or keyword='Windows') order by offset;" };

	if (_memkeeper.running()) {
		_memkeeper.terminate();
	}

	_memkeeper = bp::child(_memkeeper_path);
	ASSERT_TRUE(_memkeeper.running());

	LOG(INFO) << sql1;
	Rows result1;
	osquery::Status	st1{ _osq_client->query(sql1, result1) };
	ASSERT_TRUE(st1.ok()) << st1.getMessage();

	LOG(INFO) << sql2;
	Rows result2;
	osquery::Status	st2{ _osq_client->query(sql2, result2) };
	ASSERT_TRUE(st2.ok()) << st2.getMessage();

	for (auto i = result1.begin(), j = result2.begin(); i != result1.end() && j != result2.end(); i++, j++) {
#define CHECK_FIELD(f) ASSERT_TRUE((*i)[f] == (*j)[f]) << "Wrong value in field: " << f << " - " << (*i)[f] << ", expected: " << (*j)[f]
		CHECK_FIELD(FLD_PROCESS);
		CHECK_FIELD(FLD_IMAGE);
		CHECK_FIELD(FLD_OFFSET);
		CHECK_FIELD(FLD_OFFSET_END);
		CHECK_FIELD(FLD_KEYWORD);
		CHECK_FIELD(FLD_CONTEXT);
		CHECK_FIELD(FLD_ENCODINGS);
#undef CHECK_FIELD
	}

	_memkeeper.terminate();
}