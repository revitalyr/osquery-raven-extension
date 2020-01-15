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
	void			vdrive(AnsiString const& op);

	TempDir::Ptr	_tmp;
    AnsiString      _loop_dev;
	TempFile::Ptr   _vdisk_file;
};
