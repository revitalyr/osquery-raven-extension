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

	TempDir::Ptr	_tmp;
    AnsiString      _loop_dev;
};
