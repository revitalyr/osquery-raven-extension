//LightgrepHostTest.h
#pragma once

#include "RavenMemLightgrepTest.h"

struct LightgrepHostTest
	: public RavenMemLightgrepTest 
{
	LightgrepHostTest();

	void			SetUp()	override;
	void			TearDown() override;

private:
	void			vdrive(AnsiString const& op);

	TempDir::Ptr	_tmp;
};
