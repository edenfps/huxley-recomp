/*=============================================================================
	Port3240_gap.cpp: qualified (non-virtual) calls of the UWindowsClient base routines for the Huxley recomp.
	UHuxleyWindowsClient (a UClient subclass, recomp side) overrides Init / Tick / FinishDestroy and falls back to the
	UWindowsClient bodies (3240 0x109378E0 / 0x109390A0 / 0x10937080); the recomp cannot include WinDrv headers.
=============================================================================*/

#include "WinDrv.h"

void HxWinDrv_UWindowsClient_Init( UClient* This, UEngine* InEngine )
{
	((UWindowsClient*)This)->UWindowsClient::Init( InEngine );
}

void HxWinDrv_UWindowsClient_Tick( UClient* This, FLOAT DeltaTime )
{
	((UWindowsClient*)This)->UWindowsClient::Tick( DeltaTime );
}

void HxWinDrv_UWindowsClient_FinishDestroy( UClient* This )
{
	((UWindowsClient*)This)->UWindowsClient::FinishDestroy();
}
