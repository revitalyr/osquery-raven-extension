#include <cstdio>
#include <string>

#include <boost/format.hpp>
#include <boost/filesystem.hpp>

#include "LightgrepHostTest.h"
#include "lg_tests_utils.h"
#include "bin_obj.h"

#ifdef _WIN32
#	define	popen	_popen 
#	define	pclose	_pclose

#	ifndef WIFEXITED
#		define	WIFEXITED(x)	true
#		define	WEXITSTATUS(x)	x
#	endif // !WIFEXITED

#endif // _WIN32

#define     DO_TRIM       true
#define		IGNORE_ERRORS true

namespace {
	int exec_cmd(AnsiString const& cmd, AnsiString& output);

	int	exec_cmd_a(AnsiString const& cmd, AnsiString & output, bool do_trim = !DO_TRIM) {
		using namespace	boost::algorithm;

		int		result = exec_cmd(cmd, output);

		if (do_trim)
			trim_right(output);

		return result;
	}

#define	EXEC_CMD( executor, cmd, out, ... )	\
									{	\
										int err = executor(cmd, out, ##__VA_ARGS__);	\
										if (!IGNORE_ERRORS && (err != 0))	\
											throw std::runtime_error("'" + cmd + "' failed (" + std::to_string(err) + "): ");	\
									}

#define	EXEC_CMD_A( cmd, out, ... )		EXEC_CMD(exec_cmd_a, cmd, out, ##__VA_ARGS__)

	int exec_cmd(AnsiString const& cmd, AnsiString& output) {
		using		PipePtr = std::shared_ptr<FILE>;
		int			result = -1;

		try {
			PipePtr		pipe(popen(cmd.c_str(), "r"),
				[&result](FILE* file) {
				int	st = pclose(file);
				if (WIFEXITED(st))
					result = WEXITSTATUS(st);
			});
			char		buffer[1024];

			//log_trace(" exec_cmd: '%s'", cmd.c_str());
			if (pipe) {
				while (!feof(pipe.get())) {
					if (fgets(buffer, 1024, pipe.get()) != NULL) {
						if (buffer[0] != '\r' && buffer[0] != '\n') {
							output += buffer;
							//log_trace(" %s", buffer);
						}
					}
				}
			}
			else {
				//log_error("popen(%s) failed %d", cmd.c_str(), errno);
			}
		}
		catch (std::exception const& ex) {
			//log_error("%s: ", typeid(ex).name(), ex.what());
			throw;
		}

		if (result == EPIPE)
			result = 0;	//???

		return result;
	}

	void prepare_scripts(FilePath const& folder, AnsiString const& vdisk_file) {
		using namespace boost;
		auto store_file = [&folder, &vdisk_file](char const* res_name, FilePath const& file_name) {
			std::vector<char> data;
			bool fRes = res_to_file(res_name, [&data](void* buf, size_t size) -> bool {
				auto old_size = data.size();
				data.resize(old_size + size);
				memcpy(&data[old_size], buf, size);
				return true;
			});
			assert(bRes);
			fs::ofstream ofs{ folder / file_name };
			ofs << format(data.data()) % vdisk_file;
		};

		store_file("DISKPART_CREATE_DRIVE_A_TXT", "diskpart_create_drive_a.txt");
		store_file("DISKPART_DETACH_VHD_TXT", "diskpart_detach_vhd.txt");
		store_file("OPERATE_DRIVE_A_CMD", "operate_drive_a.cmd");
	}
}

void LightgrepHostTest::vdrive(AnsiString const& op) {
	AnsiString		cmd = (_tmp->path() / "operate_drive_a.cmd").string() + " " + op + " >tmp";
	AnsiString		res;

	EXEC_CMD_A(cmd, res);
}

LightgrepHostTest::LightgrepHostTest()
	: _tmp(TempDir::create("LightgrepHostTest"))
{
	TempFile::Ptr vdisk_file{ _tmp->get_file("tmp", "vhd") };
	prepare_scripts(_tmp->path(), vdisk_file->path().string());
}

void LightgrepHostTest::SetUp() {
	RavenMemLightgrepTest::SetUp();

	boost::system::error_code ec;
	if (fs::exists("A:\\", ec))
		vdrive("remove");
	vdrive("create");
}

void LightgrepHostTest::TearDown() {
	vdrive("remove");
	RavenMemLightgrepTest::TearDown();
}

TEST_F(LightgrepHostTest, SimpleSearch) {
	fs::copy_file(_memkeeper_path, FilePath("A:\\") / _memkeeper_path.filename());

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='\\\\.\\A:' and keyword='.icrosoft';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 3);
	ASSERT_TRUE(result[2].at("context") == "microsoft");
	ASSERT_TRUE(result[0].at("fn") == "memkeeper.exe") << to_string(result) << std::endl << "expected \"memkeeper.exe\"";
}

TEST_F(LightgrepHostTest, SearchNtfsResidence) {
	{
		std::ofstream f("A:\\resid.txt");
		f << "reside";
	}
	Rows result;
	AnsiString sql{ "select fn from lightgrep_host where file='\\\\.\\A:' and keyword='reside';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 1);
	ASSERT_TRUE(result[0].at("fn") == "resid.txt") << to_string(result) << std::endl << "expected \"resid.txt\"";
}
