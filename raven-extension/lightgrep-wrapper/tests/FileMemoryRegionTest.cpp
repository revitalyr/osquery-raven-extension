//FileMemoryRegionTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"
#include "TempFiles.h"
#include "lg_tests_utils.h"

namespace {
	char const		TEXT_TO_SEARCH[]{ "123 abc ABC 4111111111111111" };
	char const		PAT1[]{ "123" };
	char const		PAT2[]{ "abc" };
	char const		PAT3[]{ "ABC" };
}

struct FileMemoryRegionTest
	: public RavenMemLightgrepTest
{
	using			Parent = RavenMemLightgrepTest;
	TempDir::Ptr	_work_dir;
	TempFile::Ptr	_work_file;

	void			SetUp()	override;
	void			do_query(AnsiString	sql, Rows *result);
};

void FileMemoryRegionTest::SetUp() {
	Parent::SetUp();

	if (!HasFailure()) {
		_work_dir = TempDir::create("tests");
		_work_file = _work_dir->get_file("file_mem_range", "dat");

		fs::ofstream(_work_file->path()) << TEXT_TO_SEARCH;
	}
}

void FileMemoryRegionTest::do_query(AnsiString sql, Rows* result) {
	sql.resize(sql.length() - 1);
	sql += " AND input_file='" + _work_file->path().string() + "';";

	osquery::Status	st{ _osq_client->query(sql, *result) };

	ASSERT_TRUE(st.ok()) << st.getMessage() << " sql: '" << sql << "'";
}

TEST_F(FileMemoryRegionTest, SimpleSearch) {
	Rows		result;
	AnsiString	sql{ make_sql({PAT1/*, PAT2, PAT3*/}, {}, Where::EQ) };

	do_query(sql, &result);
	std::cout << sql << ":\n" << to_string(result) << std::endl;
}

TEST_F(FileMemoryRegionTest, RegExpSearch) {
	Rows		result;
	AnsiString	sql{ make_sql({R"((\d{4}[- ]){3}\d{4}|\d{16})"}
								, {}
								, Where::REGEXP) };

	fs::ofstream(_work_file->path()) <<
		"4321432143214321"
		"4321-4321-4321-4321"
		"4321 4321 4321 4321"
		"4321.4321.4321.4321"
		"4321/4321/4321/4321"
		"4321\\4321\\4321\\4321"
		"4321432143214321"
		"4321-4321-4321-4321"
		"4321 4321 4321 4321"
		"4321.4321.4321.4321"
		"4321/4321/4321/4321"
		"4321\\4321\\4321\\4321"
		"42345678912345678"
		"423.456.789.123"
		"4123567898767"
		"4123409875678"
		"VISA 4012888888881881"
		"MasterCard 5105105105105100"
		"Amex 371449635398431"
		"Dinersclub 30569309025904"
		"Discover 6011111111111117"
		"JCB  3530111333300000";

	do_query(sql, &result);
	ASSERT_GT(result.size(), 0) << "sql: '" << sql << "'";
	std::cout << sql << ":\n" << to_string(result) << std::endl;
	ASSERT_TRUE(result[0]["errors"].empty()) << "errors: " << result[0]["errors"];
	ASSERT_EQ(result.size(), 12);
}
