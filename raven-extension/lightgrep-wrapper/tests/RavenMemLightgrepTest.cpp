//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <stdio.h>

#include <iostream>
#include <chrono>
#include <thread>
#include <set>

#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>

#include "memlightgrep.h"
#include "lg_tests_utils.h"
#include "TempFiles.h"

using namespace	std::literals;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	char const	MEMKEEPER_SHELL[]		{ "memkeeper" };
	FilePath	BIN_PATH				{ boost::dll::program_location().parent_path().string() };
	char const	MEMKEEPER_BINARY[]		{ "memkeeper" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep_mem_extension" };
	char const	LGM_EXTENSION_NAME[]	{ "lightgrep_mem_extension" };
#ifdef _WIN32
    AnsiString	PIPE_PATH				{ R"(\\.\pipe\shell.em)" };
#else
	AnsiString	PIPE_PATH				{ R"(/tmp/shell.em)" };
#endif

	TimeSpan	START_EXTENSION_TIMEOUT	{ Minutes(100) };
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

void RavenMemLightgrepTest::clean() {
	Pipe::remove(TRACE_PIPENAME);
}

AnsiString	RavenMemLightgrepTest::make_sql(AnsiStringArray const& patterns, Where expr) {
	AnsiString	result{ "SELECT * FROM lightgrep_mem WHERE (" };
	bool		first{ true };

	switch (expr) {
		case Where::EQ:
			for (auto const& p : patterns) {
				if (first)	first = false;
				else		result += " OR";
				result += " keyword='" + p + "'";
			}
			break;
		case Where::IN:
			result += " keyword in (";
			for (auto const& p : patterns) {
				if (first)	first = false;
				else		result += ",";
				result += "'" + p + "'";
			}
			result += ")";
			break;
		case Where::LIKE:
			for (auto const& p : patterns) {
				if (first)	first = false;
				else		result += " OR";
				result += " keyword LIKE '" + p + "'";
			}
			break;
		case Where::REGEXP:
			for (auto const& p : patterns) {
				if (first)	first = false;
				else		result += " OR";
				//result += " keyword REGEXP '" + p + "'";
				result += " regexp('" + p + "', keyword)";
			}
			break;
		default:
			throw std::runtime_error("Uknown Where=" + std::to_string(static_cast<int>(expr)));
	}

	result += ");";

	return result;
}

void RavenMemLightgrepTest::query(AnsiStringArray const& patterns, Where expr, Pointers const& known, Rows& result) {
	using			Pointers = std::set<void const*>;
	using			Differences = std::vector<void const*>;
	AnsiString		sql{ make_sql(patterns, expr) };
	osquery::Status	st{ _osq_client->query(sql, result) };
	Pointers		found;
	Differences		diff;

	std::cout << sql << std::endl;
	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	for (auto const& row : result) {
		auto const& offset{ row.at("offset") };
		void const* ptr{ reinterpret_cast<void const*>(std::stoll(offset)) };
		found.insert(ptr);
	}

	std::set_difference(known.begin(), known.end(), 
						found.begin(), found.end(),
						std::inserter(diff, diff.begin()));

	ASSERT_TRUE(diff.empty()) << "diff: " << to_string(diff, ", ");
}

RavenMemLightgrepTest::RavenMemLightgrepTest() 
	: _memkeeper_dir{ TempDir::create("memkeeper") }
{ 
	clean();
	_report_pipe = std::move(std::make_unique<Pipe>(TRACE_PIPENAME, PIPESIZE, 1));
}

RavenMemLightgrepTest::~RavenMemLightgrepTest() {
	clean();
}

void RavenMemLightgrepTest::SetUp() {
	using namespace	boost;
	using			PATH = std::vector<FilePath>;
	AnsiString		line;
	PATH			path{ BIN_PATH };
	FilePath		shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath		memkeeper_path{ bp::search_path(MEMKEEPER_SHELL, path) };
	FilePath		extension_path{ bp::search_path(LGM_EXTENSION_BINARY, path) };

	ASSERT_TRUE(is_elevated());
	ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
	ASSERT_FALSE(memkeeper_path.empty()) << "Could not find path to '" << MEMKEEPER_SHELL << "'";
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

	ASSERT_TRUE(_report_pipe->receive(line, START_EXTENSION_TIMEOUT))
		<< "'" << _report_pipe->_name << "' no messages within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "LightgrepMem::columns\n");

	ASSERT_TRUE(_report_pipe->receive(line, START_EXTENSION_TIMEOUT))
		<< "'" << _report_pipe->_name << "' no messages within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "lightgrep_mem_extension started\n");

#ifdef _WIN32
	for (auto limit{ SystemClock::now() + START_EXTENSION_TIMEOUT }; SystemClock::now() < limit; std::this_thread::yield())
		if (WaitNamedPipe(PIPE_PATH.c_str(), static_cast<DWORD>((1ms).count())))
			break;
#endif

	_osq_client = ClientOSQPtr(new ClientOSQPtr::element_type(PIPE_PATH));
}

void RavenMemLightgrepTest::TearDown() {

	_memkeeper.terminate();

	_osq_client.reset();
	_osq_cmd << ".exit" << std::endl;
	_osq_cmd.pipe().close();
	_osqueryi.wait();

	clean();
	ASSERT_EQ(_osqueryi.exit_code(), 0);
}

void RavenMemLightgrepTest::start_memkeeper(AnsiStringArray const& args, RavenMemLightgrepTest::Pointers& /*out*/ pointers) {
	pointers.clear();
	if (_memkeeper.running()) {
		_memkeeper.terminate();
	}

	bp::ipstream out;
	_memkeeper = bp::child(bp::search_path(MEMKEEPER_SHELL), args, bp::std_out > out);
	ASSERT_TRUE(_memkeeper.running());

	std::string line;
	for (auto& unused : args) {
		uint64_t pointer;
		out >> std::hex >> pointer;
		pointers.insert(reinterpret_cast<void*>(pointer));
	}

}

TEST_F(RavenMemLightgrepTest, DISABLED_RegexSearch) {
	AnsiStringArray	patterns{ "abc"/*R"(abc\d{3}def)", R"(123\D{3}456)"*/ };
	AnsiString		targets{ "abc123def 123abc456" };
	Rows			result;

	Pointers pointers;
	start_memkeeper(patterns, pointers);

	query(patterns, Where::REGEXP, pointers, result);
	ASSERT_EQ(patterns.size(), result.size()) << "patterns: '" << to_string(patterns) << "'"
		"\nresult: '" << to_string(result) << "'";
}

TEST_F(RavenMemLightgrepTest, DISABLED_SimpleSearch) {
	using			RowsSet = std::set<Rows::value_type>;
	auto			is_same{ [](Rows const& r1, Rows const& r2) {
									return RowsSet{r1.begin(), r1.end()} == RowsSet{r2.begin(), r2.end()};
								} };
	AnsiStringArray	patterns{ "123", "abc" };
	Rows			res_eqs, res_ins, res_likes;

	Pointers pointers;
	start_memkeeper(patterns, pointers);

	ASSERT_EQ(patterns.size(), pointers.size());

	query(patterns, Where::EQ, pointers, res_eqs);
	query(patterns, Where::IN, pointers, res_ins);
//	query(patterns, Where::LIKE, res_likes);

	ASSERT_TRUE(is_same(res_eqs, res_ins)) <<	"patterns: '" << to_string(patterns) << "'"
												"\nres_eqs: '" << to_string(res_eqs) << "'"
												"\nres_ins: '" << to_string(res_ins) << "'";
// 	ASSERT_TRUE(is_same(res_eqs, res_likes)) <<	"patterns: '" << to_string(patterns) << "'"
// 												"\nres_eqs: '" << to_string(res_eqs) << "'"
// 												"\nres_likes: '" << to_string(res_likes) << "'";
// 	ASSERT_TRUE(is_same(res_likes, res_ins)) <<	"patterns: '" << to_string(patterns) << "'"
// 												"\nres_likes: '" << to_string(res_likes) << "'"
// 												"\nres_ins: '" << to_string(res_ins) << "'";
}

