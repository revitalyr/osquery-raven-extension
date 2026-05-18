//FileMemoryRegionTest.cpp
#include "tests_pch.h"

#include <codecvt>

#include "RavenMemLightgrepTest.h"
#include "memlightgrep.h"

#include "TempFiles.h"
#include "lg_tests_utils.h"

struct FileMemoryRegionTest
	: public RavenMemLightgrepTest
{
	using			Parent = RavenMemLightgrepTest;
	TempDir::Ptr	_work_dir;
	TempFile::Ptr	_work_file;

	void			SetUp()	override;
	void			query(AnsiString const & sql, Pointers const & known, Rows * result, CheckDiff check_diff = CheckDiff::Yes) override;
};

void FileMemoryRegionTest::SetUp() {
	Parent::SetUp();

	if (!HasFailure()) {
		_work_dir = TempDir::create("tests");
		_work_file = _work_dir->get_file("file_mem_range", "dat");
	}
}

void FileMemoryRegionTest::query(AnsiString const& sql, Pointers const& known, Rows* result, CheckDiff check_diff) {
	AnsiString	sql_with_file{ sql, 0, sql.length() - 1 };

	sql_with_file += " AND input_file='" + _work_file->path().string() + "';";
	RavenMemLightgrepTest::query(sql_with_file, known, result, check_diff);
}

TEST_F(FileMemoryRegionTest, SimpleSearch) {
	TearDownGuard	teardown_guard(*this);
	AnsiStringArray	patterns	{ rand_str(10, 123456789), rand_str(20, 123456789) };
	AnsiStringArray	encodings	{ "UTF-16LE", "UTF-32BE", "UTF-8" };
	AnsiString		search_area	{ boost::algorithm::join(patterns, " ") };
	fs::ofstream	work_file	{ _work_file->path() };
	Pointers		pointers;
	TestParams	  * test_params;

	fill_case(patterns, encodings, PatternKind::FixedString, CaseSensitive::Yes, search_area, Automaton::DFA, &test_params);

	for (auto const& zone : test_params->_zones) {
		work_file.write(reinterpret_cast<char const*>(zone._data.begin()), zone._data.size());

		for (auto const& hit : zone._expected_hits) {
			pointers.insert(reinterpret_cast<Pointers::value_type>(hit.Start));
		}
	}
	work_file.close();

	test_eq_in(patterns, encodings, pointers);
}

TEST_F(FileMemoryRegionTest, RegExpSearch) {
	Rows			result;
	Pointers		pointers;
	TestParams	  *	test_params;
	AnsiStringArray	patterns{ R"((\d{4}[- ]){3}\d{4}|\d{16})" };
	AnsiStringArray	encodings{ "UTF-16LE", "UTF-16BE" };
	AnsiString		search_area{ "4321432143214321"
								"4321-4321-4321-4321"
								"4321 4321 4321 4321"
								"4321.4321.4321.4321"
								"4321/4321/4321/4321"
								"4321\\4321\\4321\\4321"
								"4321432143214321"
								"4321-4321-4321-4321"
								"4321 4321 4321 4321" };

	fill_case(patterns, encodings, PatternKind::GREP, CaseSensitive::Yes, search_area, Automaton::NFA, &test_params);
	for (auto const& zone : test_params->_zones) {
		for (auto const& hit : zone._expected_hits) {
			pointers.insert(reinterpret_cast<Pointers::value_type>(hit.Start));
		}
	}

	{	fs::ofstream { _work_file->path() }.write(test_params->_data_holder.data(), test_params->_data_holder.size());	}

	query(make_sql(patterns, encodings, Where::EQ), pointers, &result);
}
