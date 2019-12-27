#include <cstdio>
#include <string>

#include <boost/format.hpp>
#include <boost/filesystem.hpp>

#include "LightgrepHostTest.h"
#include "lg_tests_utils.h"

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

	char const	DISKPART_CREATE_DRIVE_A_TXT[]{ R"(
		create vdisk file=%1% maximum=10
		select vdisk file=%1%
		attach vdisk 
		create partition primary 
		format label="test_volume" quick
		assign letter=a
	)"
	};

	char const	DISKPART_DETACH_VHD_TXT[]{ R"(
		select vdisk file=%1%
		detach vdisk
		exit
	)"
	};

	char const	OPERATE_DRIVE_A_CMD[]{ R"(
		set VHD_FILENAME="%1%"
		set PWD=%%~dp0

		if [%%1]==[remove] (
			call :remove
			exit
		)

		if [%%1]==[create] (
			call :create
			exit
		)

		pause Unknown command '%%1'
		exit

		:detach
		if exist %%VHD_FILENAME%% (
			diskpart /s "%%PWD%%diskpart_detach_vhd.txt"
			del %%VHD_FILENAME%%
		)
		exit /B

		:remove
		if not exist %%VHD_FILENAME%% call :create
		call :detach
		exit /B

		:create
		call :detach
		diskpart /s "%%PWD%%diskpart_create_drive_a.txt"
		echo %%ERRORLEVEL%%
	)"
	};

	void prepare_scripts(FilePath const& folder, AnsiString const& vdisk_file) {
		using namespace boost;
		auto			store_file = [&folder, &vdisk_file](char const* stencil, FilePath const& file_name) {
			fs::ofstream	ofs{ folder / file_name };
			ofs << format(stencil) % vdisk_file;
		};


		store_file(DISKPART_CREATE_DRIVE_A_TXT, "diskpart_create_drive_a.txt");
		store_file(DISKPART_DETACH_VHD_TXT, "diskpart_detach_vhd.txt");
		store_file(OPERATE_DRIVE_A_CMD, "operate_drive_a.cmd");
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
