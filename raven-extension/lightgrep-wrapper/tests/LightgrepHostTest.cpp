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

		int	result = exec_cmd(cmd, output);

		if (do_trim)
			trim_right(output);

		return result;
	}

    AnsiString do_cmd(AnsiString const & cmd, bool do_trim = !DO_TRIM, bool ignore_errors = !IGNORE_ERRORS) {
	    AnsiString output;
        LOG(ERROR) << "cmd: " << cmd;
        int	err = exec_cmd_a(cmd, output, do_trim);

        if (!ignore_errors && (err != 0))
            throw std::runtime_error("'" + cmd + "' failed (err=" + std::to_string(err) + "): '" + output + "'");
        return output;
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

#ifdef _WIN32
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
#elif __linux__
char const CTRL_VOLUMES[]{ R"(
#!/bin/sh

#set -x

SCRIPT=$(readlink -f $0)
SCRIPTPATH=`dirname $SCRIPT`
MOUNT_POINT=$SCRIPTPATH/mnt
MOUNT_FILE=$SCRIPTPATH/img
CMD=$1
DEVICE=$2

case $CMD in
    create )
			if [ ! -d $MOUNT_POINT ]; then mkdir $MOUNT_POINT; fi
			dd if=/dev/zero of=$MOUNT_FILE bs=1024 count=10000 status=none
			losetup $DEVICE $MOUNT_FILE || exit $?
			yes | mkfs.ext4 -q $DEVICE
			sudo mount -o loop,sync $DEVICE $MOUNT_POINT
			;;
    remove )
			umount -f $MOUNT_POINT
			losetup -d $DEVICE;
			if [ -f $MOUNT_FILE ]; then rm $MOUNT_FILE; fi
			if [ -d $MOUNT_POINT ]; then rmdir $MOUNT_POINT; fi
			;;
esac
)"};
#endif
	void prepare_scripts(FilePath const& folder, AnsiString const& vdisk_file) {
		using namespace boost;
		auto			store_file = [&folder, &vdisk_file](char const* stencil, FilePath const& file_name) {
            auto fn = folder / file_name;
			fs::ofstream	ofs{ fn };
#ifdef _WIN32
			ofs << format(stencil) % vdisk_file;
#elif defined(__linux__)
			ofs << stencil;
            fs::permissions(fn, fs::perms::add_perms | fs::perms::owner_exe | fs::perms::group_exe | fs::perms::others_exe);
#endif
		};

#ifdef _WIN32
		store_file(DISKPART_CREATE_DRIVE_A_TXT, "diskpart_create_drive_a.txt");
		store_file(DISKPART_DETACH_VHD_TXT, "diskpart_detach_vhd.txt");
		store_file(OPERATE_DRIVE_A_CMD, "operate_drive_a.cmd");
#elif defined(__linux__)
        store_file(CTRL_VOLUMES, "ctrl_volumes.sh");
#endif
	}
}

void LightgrepHostTest::vdrive(AnsiString const& op) {
#ifdef _WIN32
	AnsiString cmd = (_tmp->path() / "operate_drive_a.cmd").string() + " " + op + " >tmp";
#elif defined(__linux__)
	AnsiString cmd = (_tmp->path() / "ctrl_volumes.sh").string() + " " + op + " " + _loop_dev;
#endif
	do_cmd(cmd, false, true);
}

LightgrepHostTest::LightgrepHostTest()
	: _tmp(TempDir::create("LightgrepHostTest"))
{
	_vdisk_file = _tmp->get_file("tmp", "vhd");
	prepare_scripts(_tmp->path(), _vdisk_file->path().string());

#ifdef __linux__
    _loop_dev = do_cmd("losetup -f", DO_TRIM);
#endif
}

void LightgrepHostTest::SetUp() {
	RavenMemLightgrepTest::SetUp();

	boost::system::error_code ec;
#ifdef _WIN32
    AnsiString mnt_path = "A:\\";
#elif defined(__linux__)
    AnsiString mnt_path = _tmp->path().string() + "/mnt";
#endif
	if (fs::exists(mnt_path, ec))
		vdrive("remove");
	ASSERT_TRUE(!fs::exists(_vdisk_file->path(), ec));
	vdrive("create");
}

void LightgrepHostTest::TearDown() {
	vdrive("remove");
	boost::system::error_code ec;
	ASSERT_TRUE(!fs::exists(_vdisk_file->path(), ec));
	RavenMemLightgrepTest::TearDown();
}

#ifdef _WIN32
TEST_F(LightgrepHostTest, SimpleSearch) {
    FilePath mnt_path = "A:\\";
    FilePath dev_path = "\\\\.\\A:";
    AnsiString keyword = ".icrosoft";

	boost::system::error_code ec;
	fs::copy_file(_memkeeper_path, mnt_path / _memkeeper_path.filename(), ec);

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='" + dev_path.string() + "' and keyword='" + keyword +"';" };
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

TEST_F(LightgrepHostTest, SimpleSearchUsingKeywordFile) {
	FilePath key_file = _tmp->path() / "keywords.txt";
	{
		std::ofstream f(key_file.string());
		f << "memkeeper" << std::endl;
		f << "Microsoft";
	}
	FilePath mnt_path = "A:\\";
	FilePath dev_path = "\\\\.\\A:";

	boost::system::error_code ec;
	ASSERT_TRUE(!fs::exists(mnt_path / _memkeeper_path.filename(), ec));
	fs::copy_file(_memkeeper_path, mnt_path / _memkeeper_path.filename(), ec);

	// let NTFS remove records from $LogFile, so search results will be stable.
	Sleep(1000);

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='" + dev_path.string() + "' and keyword='" + key_file.string() + "';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 6);
	ASSERT_TRUE(result[5].at("context") == "memkeeper");
	ASSERT_TRUE(result[4].at("fn") == "memkeeper.exe") << to_string(result) << std::endl << "expected \"memkeeper.exe\"";
}

#elif defined(__linux__)

TEST_F(LightgrepHostTest, SimpleSearch) {
    FilePath mnt_path = _tmp->path() / "mnt";
    FilePath dev_path = _loop_dev;
    AnsiString keyword = "memkeep";

	fs::copy_file(_memkeeper_path, mnt_path / _memkeeper_path.filename());

    do_cmd("umount " + mnt_path.string());
    do_cmd("mount -o loop,sync " + _loop_dev + " " + mnt_path.string());

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='" + dev_path.string() + "' and keyword='" + keyword +"';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 7);
	ASSERT_TRUE(result[2].at("context") == "memkeep");
	ASSERT_TRUE(result[3].at("fn") == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
}

TEST_F(LightgrepHostTest, SimpleSearchUsingKeywordFile) {
	FilePath key_file = _tmp->path() / "keywords.txt";
	{
		std::ofstream f(key_file.string());
		f << "memkeep" << std::endl;
		f << "linux";
	}
    FilePath mnt_path = _tmp->path() / "mnt";
    FilePath dev_path = _loop_dev;

	fs::copy_file(_memkeeper_path, mnt_path / _memkeeper_path.filename());

    do_cmd("umount " + mnt_path.string());
    do_cmd("mount -o loop,sync " + _loop_dev + " " + mnt_path.string());

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='" + dev_path.string() + "' and keyword='" + key_file.string() +"';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 8);
	ASSERT_TRUE(result[2].at("context") == "linux");
	ASSERT_TRUE(result[3].at("context") == "memkeep");
	ASSERT_TRUE(result[3].at("fn") == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
}
#endif

TEST_F(RavenMemLightgrepTest, LightgrepFileSearch) {
	Rows result;
	AnsiString keyword = "memkeep";
	AnsiString sql{ "select file,offset,context from lightgrep_host where file='" + _memkeeper_path.string() + "' and keyword='" + keyword + "';" };
	std::cout << sql << std::endl;
	osquery::Status	st{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

#ifdef _WIN32
	ASSERT_TRUE(result.size() == 1);
#elif defined (__linux__)
	ASSERT_TRUE(result.size() == 5);
#endif
	ASSERT_TRUE(result[0].at("context") == keyword);
	ASSERT_TRUE(FilePath(result[0].at("file")) == _memkeeper_path);
}
