/*=============================================================================
	Port3240_crtshim.cpp: old-CRT stdio symbols for prebuilt VS2005 libraries.
	libpng.lib and FaceFX's FxAnalysis_Unreal_Release.lib (prebuilt, VS2005 msvcr80) reference the pre-UCRT stdio
	array (__iob / __iob_func) on their error/log paths. The UCRT has no such array; these definitions satisfy the
	imports. The array holds the three standard streams' FILE* in the old layout's place: code that only passes
	stdout/stderr on to fprintf through the UCRT will not work (rebuild those libraries to fix properly).
=============================================================================*/

#include "LaunchPrivate.h"
#include <stdio.h>

extern "C"
{
	// Old msvcr80 FILE was 32 bytes; callers index &__iob[n] with that stride.
	static unsigned char GOldIob[3 * 32];
	FILE* __cdecl __iob_func_port3240(void) { return (FILE*)GOldIob; }

	// x86 decoration: C name _imp___iob -> symbol __imp___iob; _imp____iob_func -> __imp____iob_func
	void* _imp___iob = GOldIob;
	void* _imp____iob_func = (void*)&__iob_func_port3240;
}
