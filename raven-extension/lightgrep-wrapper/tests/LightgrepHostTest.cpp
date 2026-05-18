#include "tests_pch.h"
#include <cstdio>
#include <string>

#include <boost/format.hpp>
#include <boost/filesystem.hpp>
#include <boost/range/adaptor/transformed.hpp>

#include "LightgrepHostTest.h"
#include "lg_tests_utils.h"
#include "fields_names.h"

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
        LOG(INFO) << "cmd: " << cmd;
        int	err = exec_cmd_a(cmd, output, do_trim);

        if (!ignore_errors && (err != 0))
            throw std::runtime_error("'" + cmd + "' failed (err=" + std::to_string(err) + "): '" + output + "'");
        return output;
    }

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

			LOG(INFO) << "exec_cmd: '" << cmd << "'";
			if (pipe) {
				while (!feof(pipe.get())) {
					if (fgets(buffer, 1024, pipe.get()) != NULL) {
						if (buffer[0] != '\r' && buffer[0] != '\n') {
							output += buffer;
							if(char *lf = strchr(buffer, '\n'))
								*lf = '0';
							LOG(INFO) << "  output: '" << buffer << "'";
						}
					}
				}
			}
			else {
				LOG(ERROR) << "popen(" << cmd << ") failed errno: " << errno;
			}
		}
		catch (std::exception const& ex) {
			LOG(ERROR) << typeid(ex).name() << ": " << ex.what();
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
			diskpart /s "%%PWD%%diskpart_detach_vhd.txt" >tmp
			del %%VHD_FILENAME%%
		)
		exit /B

		:remove
		if not exist %%VHD_FILENAME%% call :create
		call :detach
		exit /B

		:create
		call :detach
		diskpart /s "%%PWD%%diskpart_create_drive_a.txt" >tmp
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
#elif __APPLE__
char const CTRL_VOLUMES[]{ R"(
#!/bin/sh

#set -x
MOUNT_POINT=$TMPDIR/ram_dsk
DISK_LABEL=test_disk

case $1 in
    create )
		DISK_PATH="`hdiutil attach -nomount ram://128000`"
        diskutil eraseDisk HFS+ $DISK_LABEL MBRFormat $DISK_PATH
		echo $DISK_LABEL '\c'; df -k /Volumes/$DISK_LABEL | tail -n +2
    ;;
    remove )
		if [[ -z $2 ]]; then
			DEVS="`diskutil list | grep $DISK_LABEL | awk '{ print "/dev/"$6 }'`"
		else
			DEVS=$2
		fi
		for dev in $DEVS; do
			diskutil unmountdisk force $dev
			diskutil eject $dev
		done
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
#elif defined(__linux__) || defined(__APPLE__)
			ofs << stencil;
            fs::permissions(fn, fs::perms::add_perms | fs::perms::owner_exe | fs::perms::group_exe | fs::perms::others_exe);
#endif
		};

#ifdef _WIN32
		store_file(DISKPART_CREATE_DRIVE_A_TXT, "diskpart_create_drive_a.txt");
		store_file(DISKPART_DETACH_VHD_TXT, "diskpart_detach_vhd.txt");
		store_file(OPERATE_DRIVE_A_CMD, "operate_drive_a.cmd");
#elif defined(__linux__) || defined(__APPLE__)
        store_file(CTRL_VOLUMES, "ctrl_volumes.sh");
#endif
	}
}

void LightgrepHostTest::vdrive(AnsiString const& op, bool ignore_errors) {
#ifdef _WIN32
	AnsiString cmd = (_tmp->path() / "operate_drive_a.cmd").string() + " " + op;
#elif defined(__linux__)
	AnsiString cmd = (_tmp->path() / "ctrl_volumes.sh").string() + " " + op + " " + _loop_dev;
#elif defined(__APPLE__)
	AnsiString cmd = (_tmp->path() / "ctrl_volumes.sh").string() + " " + op;
#endif
	do_cmd(cmd, !DO_TRIM, ignore_errors);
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

	TearDownGuard teardown_guard(*this);
	boost::system::error_code ec;
#ifdef _WIN32
    _mnt_path = "A:\\";
#elif defined(__linux__)
    _mnt_path = _tmp->path().string() + "/mnt";
#elif defined(__APPLE__)
    _mnt_path = "/Volumes/test_disk";
#endif
	if (fs::exists(_mnt_path, ec))
		vdrive("remove", IGNORE_ERRORS);
#ifdef __linux__
	ASSERT_TRUE(!fs::exists(_vdisk_file->path(), ec));
#endif
	vdrive("create", !IGNORE_ERRORS);
#ifdef __APPLE__
    _loop_dev = do_cmd("diskutil list | grep test_disk | awk '{ print \"/dev/\"$6 }'", DO_TRIM);
#endif
}

void LightgrepHostTest::TearDown() {
	vdrive("remove", IGNORE_ERRORS);
#ifdef __linux__
	boost::system::error_code ec;
	ASSERT_TRUE(!fs::exists(_vdisk_file->path(), ec));
#endif
	RavenMemLightgrepTest::TearDown();
}

AnsiString LightgrepHostTest::make_sql(AnsiStringArray const& fields, AnsiStringArray const& key_words, AnsiString const & file) {
	using namespace boost::algorithm;
	using namespace boost::adaptors;
	AnsiString		sql{ "select " };
	
	sql += join(fields, ",") + " from lightgrep_host where file='" + file + "' and keyword in(";
	sql += join(key_words | transformed([&sql](auto const& p) { return "'" + p + "'"; }), ",") + ");";
	return sql;
}

#ifdef _WIN32
TEST_F(LightgrepHostTest, SimpleSearch) {
	using namespace boost::algorithm;
	using namespace boost::adaptors;

	TearDownGuard	teardown_guard(*this);
	AnsiStringArray	patterns{ rand_str(15, 123), rand_str(25, 1234) };
	AnsiStringArray	encodings{ "UTF-16LE", "UTF-32BE", "UTF-8" };
	AnsiString		fn{ ::testing::UnitTest::GetInstance()->current_test_info()->name() };
	FilePath		file_path{ _mnt_path / fn };
	Pointers		pointers;
	TestParams	  *	test_params;
	Rows			result;
	FilePath		dev_path = "\\\\.\\A:";
	AnsiString		sql{ make_sql({FLD_FILENAME, FLD_OFFSET, FLD_CONTEXT}, patterns, dev_path.string()) };

	fill_case(patterns, encodings, PatternKind::FixedString, CaseSensitive::Yes, join(patterns, " "), Automaton::DFA, &test_params);

	{
		fs::ofstream	work_file{ file_path };

		for (auto const& zone : test_params->_zones) {
			work_file.write(reinterpret_cast<char const*>(zone._data.begin()), zone._data.size());

			for (auto const& hit : zone._expected_hits) {
				pointers.insert(reinterpret_cast<Pointers::value_type>(hit.Start));
			}
		}
	}

	query(sql, pointers, &result, CheckDiff::No);
	//std::cout << to_string(result) << std::endl;

	for (auto const& row : result) {
		ASSERT_EQ(row.at(FLD_FILENAME), fn) << to_string(result) << std::endl << "expected '" << fn << "'";
	}
}

TEST_F(LightgrepHostTest, SearchNtfsResidence) {
	Rows		result;
	FilePath	fn{ "resid.txt" };
	AnsiString	keyword{ "reside" };
	AnsiString	sql{ make_sql({FLD_FILENAME}, {keyword}, "\\\\.\\A:") };

	//std::cout << sql << std::endl;
	{	fs::ofstream{ "A:\\" / fn } << keyword;	}
	query(sql, {0}, &result, CheckDiff::No);
	//std::cout << to_string(result) << std::endl;

	ASSERT_EQ(result.size(), 1);
	ASSERT_EQ(result[0].at(FLD_FILENAME), fn) << to_string(result) << std::endl << "expected '" << fn << "'";
}

TEST_F(LightgrepHostTest, SimpleSearchUsingKeywordFile) {
	FilePath key_file = _tmp->path() / "keywords.txt";
	{
		std::ofstream f(key_file.string());
		f << "memkeep" << std::endl;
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
	osquery::Status	st{ osq_client().query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

	ASSERT_TRUE(result.size() == 9);
	ASSERT_TRUE(result[8].at(FLD_CONTEXT) == "memkeep");
	ASSERT_TRUE(result[7].at(FLD_FILENAME) == "memkeeper.exe") << to_string(result) << std::endl << "expected \"memkeeper.exe\"";
}

#elif defined(__linux__) || defined(__APPLE__)
TEST_F(LightgrepHostTest, SimpleSearch) {
    AnsiString dev_path = _loop_dev;
#ifdef __APPLE__
    dev_path.insert(5, "r"); // /dev/rdisk2s1
#endif

    AnsiString keyword = "memkeep";

	fs::copy_file(_memkeeper_path, _mnt_path / _memkeeper_path.filename());

#ifdef __linux__
    do_cmd("umount " + _mnt_path.string());
    do_cmd("mount -o loop,sync " + _loop_dev + " " + _mnt_path.string());
#else
    do_cmd("umount " + _mnt_path.string());
    do_cmd("mkdir " + _mnt_path.string());
    do_cmd("mount -t hfs " + _loop_dev + " " + _mnt_path.string());
#endif

	Rows result;
	AnsiString sql{ make_sql({FLD_FILENAME, FLD_OFFSET, FLD_CONTEXT}, {keyword}, dev_path) };
	//std::cout << sql << std::endl;
	osquery::Status	st{ osq_client().query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

#ifdef __linux__
	ASSERT_TRUE(result.size() == 9);
	ASSERT_TRUE(result[2].at(FLD_CONTEXT) == "memkeep");
	ASSERT_TRUE(result[3].at(FLD_FILENAME) == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
#else
	ASSERT_TRUE(result.size() == 8);
	ASSERT_TRUE(result[2].at(FLD_CONTEXT) == "memkeep");
	ASSERT_TRUE(result[3].at(FLD_FILENAME) == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
#endif
}

TEST_F(LightgrepHostTest, SimpleSearchUsingKeywordFile) {
	FilePath key_file = _tmp->path() / "keywords.txt";
	{
		std::ofstream f(key_file.string());
		f << "memkeep" << std::endl;
#ifdef __linux__
		f << "linux";
#else
		f << "mach";
#endif
	}
    AnsiString dev_path = _loop_dev;
#ifdef __APPLE__
    dev_path.insert(5, "r"); // /dev/rdisk2s1
#endif

	fs::copy_file(_memkeeper_path, _mnt_path / _memkeeper_path.filename());

#ifdef __linux__
    do_cmd("umount " + _mnt_path.string());
    do_cmd("mount -o loop,sync " + _loop_dev + " " + _mnt_path.string());
#else
    do_cmd("umount " + _mnt_path.string());
    do_cmd("mkdir " + _mnt_path.string());
    do_cmd("mount -t hfs " + _loop_dev + " " + _mnt_path.string());
#endif

	Rows result;
	AnsiString sql{ "select fn,offset,context from lightgrep_host where file='" + dev_path + "' and keyword='" + key_file.string() +"';" };
	//std::cout << sql << std::endl;
	osquery::Status	st{ osq_client().query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
	//std::cout << to_string(result) << std::endl;

#ifdef __linux__
	ASSERT_TRUE(result.size() == 13);
	ASSERT_TRUE(result[2].at(FLD_CONTEXT) == "linux");
	ASSERT_TRUE(result[4].at(FLD_CONTEXT) == "memkeep");
	ASSERT_TRUE(result[4].at(FLD_FILENAME) == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
#else
	ASSERT_TRUE(result.size() == 12);
	ASSERT_TRUE(result[2].at(FLD_CONTEXT) == "mach");
	ASSERT_TRUE(result[7].at(FLD_CONTEXT) == "memkeep");
	ASSERT_TRUE(result[7].at(FLD_FILENAME) == "memkeeper") << to_string(result) << std::endl << "expected \"memkeeper\"";
#endif
}
#endif

TEST_F(LightgrepHostTest, LightgrepFileSearch) {
#ifdef _WIN32
	size_t		expected_cnt{ 1 };
#elif defined (__linux__)
	size_t		expected_cnt{ 5 };
#elif defined (__APPLE__)
	size_t		expected_cnt{ 5 };
#endif
	Rows		result;
	AnsiString	keyword{ "memkeep" };
	Pointers	expected;
	AnsiString	sql{ make_sql({FLD_FILE, FLD_OFFSET, FLD_CONTEXT}, {keyword}, _memkeeper_path.string()) };

	for(size_t i{0}; i < expected_cnt; ++i)
		expected.insert(reinterpret_cast<void*>(i));

	query(sql, expected, &result, CheckDiff::No);

	ASSERT_TRUE(result[0].at(FLD_CONTEXT) == keyword);
	ASSERT_TRUE(FilePath(result[0].at(FLD_FILE)) == _memkeeper_path);
}
