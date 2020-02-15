//LightgrepHostTest.h
#pragma once

#include "RavenMemLightgrepTest.h"

struct LightgrepHostTest
	: public RavenMemLightgrepTest 
{
	LightgrepHostTest();

	void			SetUp()	override;
	void			TearDown() override;

protected:
	void			vdrive(AnsiString const& op, bool ignore_errors);
	FilePath		mnt_path() const;
	AnsiString		make_sql(AnsiStringArray const &fields, AnsiStringArray const & key_words, AnsiString const& file);

	TempDir::Ptr	_tmp;
    AnsiString      _loop_dev;
	TempFile::Ptr   _vdisk_file;
    FilePath        _mnt_path;
};
