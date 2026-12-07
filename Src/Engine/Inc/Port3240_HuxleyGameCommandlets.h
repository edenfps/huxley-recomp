/*=============================================================================
	Port3240_HuxleyGameCommandlets.h: the commandlets the Huxley exe registers from its HuxleyGame package
	(AutoTest.cpp: UAutoTestCommandlet / UUnitTestCommandlet, MemoryProfiler.cpp: UMemoryProfilerCommandlet).
	Reconstructed from the 3240 executable (HuxleyMMOGame.exe); not part of the 2007 reference.

	The HuxleyGame registrant (AutoInitializeRegistrantsHuxleyGame, in the game code) must call, in retail order,
	UAutoTestCommandlet::StaticClass(), UUnitTestCommandlet::StaticClass() and UMemoryProfilerCommandlet::StaticClass().
	The classes are declared with the package token HuxleyGame.
=============================================================================*/

#ifndef _PORT3240_HUXLEYGAMECOMMANDLETS_H
#define _PORT3240_HUXLEYGAMECOMMANDLETS_H

#include "Port3240_AutoTestCommandlets.h"
#include "Port3240_MemoryProfilerCommandlet.h"

#endif	//#ifndef _PORT3240_HUXLEYGAMECOMMANDLETS_H
