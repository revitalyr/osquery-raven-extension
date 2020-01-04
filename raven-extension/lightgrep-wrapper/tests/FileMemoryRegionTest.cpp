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
	void			query(AnsiString const & sql, Pointers const & known, Rows * result) override;
};

void FileMemoryRegionTest::SetUp() {
	Parent::SetUp();

	if (!HasFailure()) {
		_work_dir = TempDir::create("tests");
		_work_file = _work_dir->get_file("file_mem_range", "dat");
	}
}

void FileMemoryRegionTest::query(AnsiString const& sql, Pointers const& known, Rows* result) {
	AnsiString	sql_with_file{ sql, 0, sql.length() - 1 };

	sql_with_file += " AND input_file='" + _work_file->path().string() + "';";
	RavenMemLightgrepTest::query(sql_with_file, known, result);
}

TEST_F(FileMemoryRegionTest, SimpleSearch) {
	TearDownGuard	teardown_guard(*this);
	AnsiStringArray	patterns	{ rand_str(10, 123456789), rand_str(20, 123456789) };
	AnsiStringArray	encodings	{ u8"UTF-16LE", u8"UTF-32BE" };
	AnsiString		search_area	{ boost::algorithm::join(patterns, " ") };
	fs::ofstream	work_file	{ _work_file->path() };
	Rows			res_eqs, res_ins;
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

	query(make_sql(patterns, encodings, Where::EQ), pointers, &res_eqs);
	query(make_sql(patterns, encodings, Where::IN), pointers, &res_ins);

	for (auto const& enc : encodings) {
		for (auto const& row_eqs : boost::adaptors::filter(res_eqs, 
														[&enc](Rows::value_type const & row) { 
															return row.at(FLD_ENCODINGS) == enc; 
														}) ) {
			auto	row_ins = boost::range::find_if(res_ins,
														[&enc, &row_eqs](Rows::value_type const& r) {
															return r.at(FLD_ENCODINGS) == enc && r.at(FLD_OFFSET) == row_eqs.at(FLD_OFFSET);
														});

			EXPECT_NE(row_ins, res_ins.end())	<< "encoding: " << enc
												<< "\nrow_eqs: '" << to_string(row_eqs) << "'";
		}
	}
	//ASSERT_EQ(res_eqs, res_ins) << "patterns: '" << to_string(patterns) << "'"
	//	"\nres_eqs: '" << to_string(res_eqs) << "'"
	//	"\nres_ins: '" << to_string(res_ins) << "'";
}

TEST_F(FileMemoryRegionTest, RegExpSearch) {
	Rows			result;
	Pointers		pointers;
	fs::wofstream	search_data{ _work_file->path(), /*std::ios::app |*/ std::ios::out };
	AnsiString		sql{ make_sql( {R"((\d{4}[- ]){3}\d{4}|\d{16})"}
									, { "UTF-16LE", "UTF-16BE" }
									, Where::REGEXP) };
	std::locale		loc(std::locale::classic(), new std::codecvt_utf16<wchar_t, 0x10ffff, std::little_endian>);
	
	search_data.imbue(loc);
	search_data <<
		L"4321432143214321"
		"4321-4321-4321-4321"
		"4321 4321 4321 4321"
		"4321.4321.4321.4321"
		"4321/4321/4321/4321"
		"4321\\4321\\4321\\4321"
		"4321432143214321"
		"4321-4321-4321-4321"
		"4321 4321 4321 4321";
	search_data.close();

	query(sql, pointers, &result);
	ASSERT_GT(result.size(), 0) << "sql: '" << sql << "'";
	LOG(INFO) << sql << ":\n" << to_string(result) << std::endl;
	ASSERT_TRUE(result[0]["errors"].empty()) << "errors: " << result[0]["errors"];
	ASSERT_EQ(result.size(), 11);
}
