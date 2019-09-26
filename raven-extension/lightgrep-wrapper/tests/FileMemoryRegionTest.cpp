//FileMemoryRegionTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"
#include "TempFiles.h"
#include "lg_tests_utils.h"

namespace {
	char const		TEXT_TO_SEARCH[]{ "123 abc ABC" };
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
};

void FileMemoryRegionTest::SetUp() {
	Parent::SetUp();

	if (!HasFailure()) {
		_work_dir = TempDir::create("tests");
		_work_file = _work_dir->get_file("file_mem_range", "dat");

		fs::ofstream(_work_file->path()) << TEXT_TO_SEARCH;
	}
}

TEST_F(FileMemoryRegionTest, DISABLED_SimpleSearch) {
	Rows		result;
	AnsiString	sql{ make_sql({PAT1/*, PAT2, PAT3*/}, Where::EQ) };

	sql.resize(sql.length() - 1);
	sql += " AND input_file='" + _work_file->path().string() + "';";

	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	std::cout << sql << ":\n" << to_string(result) << std::endl;
}