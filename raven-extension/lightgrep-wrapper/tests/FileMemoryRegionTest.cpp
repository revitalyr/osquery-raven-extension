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
	AnsiString	sql{ make_sql({"^4[0-9]{12}(?:[0-9]{3})?$"}, {}, Where::REGEXP) };
	Rows		result;

	do_query(sql, &result);
	ASSERT_GT(result.size(), 0) << "sql: '" << sql << "'";
	std::cout << sql << ":\n" << to_string(result) << std::endl;
	ASSERT_TRUE(result[0]["errors"].empty()) << "errors: " << result[0]["errors"];
}
