// HuxleyGap_05.cpp -- slice 05 of the unattributed functions in Huxley's code range (huxleygap.tags.tsv idx 214-340,
// 0x111936E0 - 0x1119A790, huxleygap.c lines 8073-10006, 127 functions).
//
// The range is the tail of huxleyengine.cpp's neighbourhood: small virtual overrides of the Huxley engine classes that
// carry no __FILE__ assert (UHuxleyGameEngine, UHuxleyWindowsClient, the text / sprite components, the screen-space
// material expressions, the Huxley XML stat provider, the two commandlets), a few helpers of the main loop and the
// pending-world code, plus a lot of compiler-generated code (IMPLEMENT_CLASS pieces, TArray/TMap instantiations, Cast<>,
// Logf wrappers). Only the real source functions are written below; every generated routine is listed in
// HuxleyGap_05.NOTES.md.
//
// Classes that live in a HuxleyEngine_NN.types.h (and not in the generated Huxley headers) cannot get member
// declarations from a .decls file, so their overrides are written as free functions `Class_Method(Class* This, ...)`;
// the integrator should turn them into members when those classes move into a header.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyTcpLink.h"
#include "../HuxleyEngine/HuxleyEngine_02.types.h"		// FHuxStatNotifyProvider_XML
#include "../HuxleyEngine/HuxleyEngine_03.types.h"		// FHuxleyWatchList
#include "../HuxleyEngine/HuxleyEngine_04.types.h"		// UHuxleyWindowsClient, UHuxleyEditorPlayer
#include "../HuxleyEngine/HuxleyEngine_05.types.h"		// FHuxleyAsyncNetPendingWorld, FHuxleyPendingProgress, the two commandlets

#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Things outside this slice
-----------------------------------------------------------------------------*/

extern void MMOPermission_Shutdown();									// 0x11196E50 (MMOPermission_01.cpp)
extern FHuxleyTcpLink* g_lpServerTcpLink;								// dedicated-server link (HuxleySubsystem_01.cpp)
extern FHuxleyTcpLink* g_lpActiveTcpLink;								// 0x1239A7A0 (HuxleySubsystem_03 / HuxleyEngine_04 name)
extern INT GHuxleyEngineTableEnabled;									// 0x123F04D0 (HuxleyEngine_04 name)
extern INT GHuxUnknownInt123DA2CC;										// 0x123DA2CC, written only by 0x111977C0; read by UI code in 0x10F903A0 / 0x10F95C30 / 0x110117A0
extern void UpdateTimeAndHandleMaxTickRate();							// 0x1090D8A0 = appUpdateTimeAndHandleMaxTickRate (HuxleyEngine_05 name)

// UWindowsClient (WinDrv, not on the include path): the three base-class routines the Huxley client falls back to. The engine
// side (C:\HuxleyEngine3240\Src\WinDrv\Src\Port3240_gap.cpp) exports qualified non-virtual calls of UWindowsClient::Init/Tick/FinishDestroy.
extern void HxWinDrv_UWindowsClient_Init(UClient* This, UEngine* InEngine);		// 0x109378E0 = UWindowsClient::Init
extern void HxWinDrv_UWindowsClient_Tick(UClient* This, FLOAT DeltaTime);		// 0x109390A0 = UWindowsClient::Tick
extern void HxWinDrv_UWindowsClient_FinishDestroy(UClient* This);				// 0x10937080 = UWindowsClient::FinishDestroy

/*-----------------------------------------------------------------------------
	UHuxleyGameEngine  (source file: huxleyengine.cpp)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x11197720  slot 71 +284. Saves the system settings before the engine goes down, but only in a real game process.
void UHuxleyGameEngine::PreExit()
{
	if (GIsGame && !GIsEditor && !GIsUCC)
	{
		SaveSystemSettings();			// vtable +432
	}
	UGameEngine::PreExit();				// 0x10AC0410
}

// 0x11197860  slot 11 +44 (UObject::FinishDestroy). Static shutdown of the account links: first every MMO permission, then the
// active-link pointer is cleared (before the links are checked), then the server and client links are deleted through
// their scalar deleting destructor (vtable slot 3, argument 1) and nulled.
void UHuxleyGameEngine::FinishDestroy()
{
	MMOPermission_Shutdown();			// 0x11196E50
	g_lpActiveTcpLink = NULL;			// dword_1239A7A0
	if (g_lpServerTcpLink)
	{
		delete g_lpServerTcpLink;
		g_lpServerTcpLink = NULL;
	}
	if (g_lpClientTcpLink)
	{
		delete g_lpClientTcpLink;
		g_lpClientTcpLink = NULL;
	}
	UGameEngine::FinishDestroy();		// 0x10AC0490
}
#endif

// 0x11197830  vtable +432 (slot 108), the native behind UnrealScript SaveSystemSettings(). Marks the user settings object as saved
// (ConfigSaved is bit 13 of the flag word at +0x88) and writes its [Config] properties out.
void UHuxleyGameEngine::SaveSystemSettings()
{
	if (SystemSettings)
	{
		SystemSettings->ConfigSaved = TRUE;
		SystemSettings->SaveConfig(CPF_Config, NULL);			// 0x109AAF40(0x4000, 0, 0): QWORD flags 0x4000 = CPF_Config, no filename
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyLocalPlayer / UHuxleyEditorPlayer  (source file: huxleylocalplayer.cpp, guess)
-----------------------------------------------------------------------------*/

// 0x11197480  slot 75 +300. Empty. The exe stores ONE function for both UHuxleyLocalPlayer and UHuxleyEditorPlayer (identical-code
// folding), so UHuxleyEditorPlayer's +300 slot points here too; it takes (bEnable, BrightOffset) and returns with retn 8.
void UHuxleyLocalPlayer::SetAutomaticBrightness(UBOOL bEnable, FLOAT BrightOffset)
{
}

/*-----------------------------------------------------------------------------
	Huxley material expressions (source file: huxleyengine.cpp)
-----------------------------------------------------------------------------*/

// Retail FMaterialCompiler slots Level and Step call (the 2007 reference FMaterialCompiler lacks them); the engine port's
// FMaterialCompiler declares them now (MaterialShared.h, retail translator vtable 0x11E22430), so these are named calls:
//   slot 0 (+0x00) AddCodeChunk(Type, Flags, Depth, Format, ...)   cdecl, `this` pushed as the first stack argument
//   slot 2 (+0x08) GetParameterCode(Code)                          slot 3 (+0x0C) GetParameterType(Code)
//   slot 4 (+0x10) GetTextureDependencyLength(Code)                slot 5 (+0x14) GetTextureDependencyLengths(A, B, C)
//   slot 6 (+0x18) GetArithmeticResultType(A, B)                   slot 7 (+0x1C) Error(Text)
// 0x10D90260 (Errorf: vsprintf into a 2048-char buffer, then vtable slot 7 +28). Every message used here has no format
// arguments, so the text is passed straight to slot 7.
static INT HxMC_Error(FMaterialCompiler* C, const TCHAR* Text)
{
	// retail slot 7 is the 3240 compiler's Error(const TCHAR*); our FMaterialCompiler has Error as slot 0 -> named call
	return C->Error(Text);
}

// ---- UMaterialExpressionLevel (Y correction: max(pow((x - Lower) / (Upper - Lower), Power), 0)) ----
// The generated header does not place the Input member: the exe's layout is Input (FExpressionInput, 28 bytes) at +0x60, then
// LevelPower +0x7C, LowerLevel +0x80, UpperLevel +0x84 (size 136 as in the header). Raw offsets are used below.
#if RECOMP_PENDING_DECLS
// 0x11197490  slot 70 +280
INT UMaterialExpressionLevel::Compile(FMaterialCompiler* Compiler)
{
	FExpressionInput* Input = (FExpressionInput*)((BYTE*)this + 0x60);
	const FLOAT LevelPower = *(FLOAT*)((BYTE*)this + 0x7C);
	const FLOAT LowerLevel = *(FLOAT*)((BYTE*)this + 0x80);
	const FLOAT UpperLevel = *(FLOAT*)((BYTE*)this + 0x84);
	if (!Input->Expression)
	{
		return HxMC_Error(Compiler, TEXT("Missing Level input"));
	}
	const INT Code = Input->Compile(Compiler);
	if (Code == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// retail order: GetParameterCode (slot 2), then GetTextureDependencyLength (slot 4) and GetParameterType (slot 3) while
	// pushing AddCodeChunk(Type, Flags 0, Depth, Format, Text, Lower, Scale, Power).
	const TCHAR* CodeText = Compiler->GetParameterCode(Code);
	const DOUBLE Lower = (DOUBLE)LowerLevel;
	const DOUBLE Scale = 1.0 / ((DOUBLE)UpperLevel - Lower);		// computed in double: 1 / (Upper - Lower)
	const INT Depth = Compiler->GetTextureDependencyLength(Code);
	const EMaterialValueType Type = Compiler->GetParameterType(Code);
	return Compiler->AddCodeChunk(Type, 0, Depth, TEXT("max(pow( ((%s)-%f)*%f, %f), 0)"), CodeText, Lower, Scale, (DOUBLE)LevelPower);
}

// ---- UMaterialExpressionStep (B >= A -> 1, else 0, per the script comment) ----
// 0x11197540  slot 70 +280. QUIRK: both inputs are compiled BEFORE the "Missing Input" checks.
INT UMaterialExpressionStep::Compile(FMaterialCompiler* Compiler)
{
	const INT CodeA = A.Compile(Compiler);				// this+0x60
	const INT CodeB = B.Compile(Compiler);				// this+0x7C
	if (!A.Expression)
	{
		return HxMC_Error(Compiler, TEXT("Missing Input A"));
	}
	if (!B.Expression)
	{
		return HxMC_Error(Compiler, TEXT("Missing Input B"));
	}
	if (CodeA == INDEX_NONE || CodeB == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// retail: AddCodeChunk(GetArithmeticResultType(A, B), 0, GetTextureDependencyLengths(A, B, INDEX_NONE), "step(%s, %s)", TextA, TextB)
	const TCHAR* TextA = Compiler->GetParameterCode(CodeA);
	const TCHAR* TextB = Compiler->GetParameterCode(CodeB);
	const INT Depth = Compiler->GetTextureDependencyLengths(CodeA, CodeB, INDEX_NONE);
	const EMaterialValueType Type = Compiler->GetArithmeticResultType(CodeA, CodeB);
	return Compiler->AddCodeChunk(Type, 0, Depth, TEXT("step(%s, %s)"), TextA, TextB);
}

// ---- SwapReferenceTo (slot 69 +276, 2007 UMaterialExpression order PostEditChange / SwapReferenceTo / Compile) ----
// Each expression replaces a reference to OldExpression in its own inputs with NewExpression. The exe returns the old value
// of the first input in EAX by accident; the 2007 declaration returns void.

// 0x11198610
void UMaterialExpressionScreenColor::SwapReferenceTo(UMaterialExpression* OldExpression, UMaterialExpression* NewExpression)
{
	if (Coordinates.Expression == OldExpression)
	{
		Coordinates.Expression = NewExpression;
	}
}

// 0x11198790
void UMaterialExpressionScreenBlur::SwapReferenceTo(UMaterialExpression* OldExpression, UMaterialExpression* NewExpression)
{
	if (Bluriness.Expression == OldExpression)
	{
		Bluriness.Expression = NewExpression;
	}
	if (Coordinates.Expression == OldExpression)
	{
		Coordinates.Expression = NewExpression;
	}
}

// 0x11198910  (checks MeshDepth at +0x84 first, then Coordinates at +0x68)
void UMaterialExpressionScreenMeshDepth::SwapReferenceTo(UMaterialExpression* OldExpression, UMaterialExpression* NewExpression)
{
	if (MeshDepth.Expression == OldExpression)
	{
		MeshDepth.Expression = NewExpression;
	}
	if (Coordinates.Expression == OldExpression)
	{
		Coordinates.Expression = NewExpression;
	}
}

// 0x11198AA0
void UMaterialExpressionLevel::SwapReferenceTo(UMaterialExpression* OldExpression, UMaterialExpression* NewExpression)
{
	FExpressionInput* Input = (FExpressionInput*)((BYTE*)this + 0x60);
	if (Input->Expression == OldExpression)
	{
		Input->Expression = NewExpression;
	}
}

// 0x11198C20
void UMaterialExpressionStep::SwapReferenceTo(UMaterialExpression* OldExpression, UMaterialExpression* NewExpression)
{
	if (A.Expression == OldExpression)
	{
		A.Expression = NewExpression;
	}
	if (B.Expression == OldExpression)
	{
		B.Expression = NewExpression;
	}
}
#endif

/*-----------------------------------------------------------------------------
	FHuxStatNotifyProvider_XML  (source file: huxleyengine.cpp)
	The Huxley XML stat provider. Overrides of the FStatNotifyProvider interface (slot 0 = Init is in HuxleyEngine_02.cpp).
	Layout (HuxleyEngine_02.types.h): +4 ProviderName, +8 bEnabled, +12 CurrentFrame (-1), +16 File, +20 AppendedName,
	+24 EnabledStats, +44 EnabledGroups, +64 StatFPS, +68 LastFrameTime, +76 bRecordFrame (the "Unknown76" member).
-----------------------------------------------------------------------------*/

// 0x10A1EDB0 = FStatNotifyProvider_File::Destroy (closes the file). Declared as a method of a stand-in struct so it can be
// called with `this` in ECX.
struct FHuxStatFileBase { void Destroy(); };

// 0x11197610  slot 1 +4 (Destroy): close the open frame, then the Frames / StatFile elements, then the file.
void FHuxStatNotifyProvider_XML_Destroy(FHuxStatNotifyProvider_XML* This)
{
	if (This->Reserved12 != -1)											// CurrentFrame
	{
		This->WriteString("\t\t</Stats>\r\n");
		This->WriteString("\t</Frame>\r\n");							// QUIRK: one tab, SetFrameNumber closes with two
	}
	This->WriteString("\t</Frames>\r\n");
	This->WriteString("</StatFile>\r\n");
	((FHuxStatFileBase*)This)->Destroy();								// 0x10A1EDB0
}

// 0x11197660  slot 2 +8
void FHuxStatNotifyProvider_XML_StartDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t<Descriptions>\r\n");
}

// 0x11197670  slot 3 +12
void FHuxStatNotifyProvider_XML_EndDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t</Descriptions>\r\n");
	This->WriteString("\t<Frames>\r\n");
}

// 0x11197690  slot 4 +16
void FHuxStatNotifyProvider_XML_StartGroupDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t\t<Groups>\r\n");
}

// 0x111976A0  slot 5 +20
void FHuxStatNotifyProvider_XML_EndGroupDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t\t</Groups>\r\n");
}

// 0x111976B0  slot 6 +24
void FHuxStatNotifyProvider_XML_StartStatDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t\t<Stats>\r\n");
}

// 0x111976C0  slot 7 +28
void FHuxStatNotifyProvider_XML_EndStatDescriptions(FHuxStatNotifyProvider_XML* This)
{
	This->WriteString("\t\t</Stats>\r\n");
}

// 0x1119A630  slot 8 +32. Only stats whose GROUP is enabled are described (the lookup is in EnabledGroups, key = GroupId).
void FHuxStatNotifyProvider_XML_AddStatDescription(FHuxStatNotifyProvider_XML* This, DWORD StatId, const TCHAR* StatName, DWORD StatType, DWORD GroupId)
{
	if (This->EnabledGroups.Find(GroupId))
	{
		This->WriteString("\t\t\t<Stat ID=\"%d\" N=\"%S\" ST=\"%d\" GID=\"%d\"/>\r\n", StatId, StatName, StatType, GroupId);
	}
}

// 0x1119A670  slot 9 +36
void FHuxStatNotifyProvider_XML_AddGroupDescription(FHuxStatNotifyProvider_XML* This, DWORD GroupId, const TCHAR* GroupName)
{
	if (This->EnabledGroups.Find(GroupId))
	{
		This->WriteString("\t\t\t<Group ID=\"%d\" N=\"%S\"/>\r\n", GroupId, GroupName);
	}
}

// 0x1119A750  slot 10 +40  WriteStat(StatId, DWORD Value). Only when the frame is being recorded and the stat is enabled.
void FHuxStatNotifyProvider_XML_WriteStatDword(FHuxStatNotifyProvider_XML* This, DWORD StatId, DWORD Value)
{
	if (This->Unknown76)												// bRecordFrame
	{
		if (This->EnabledStats.Find(StatId))
		{
			This->WriteString("\t\t\t\t<Stat ID=\"%d\" V=\"%d\"/>\r\n", StatId, Value);
		}
	}
}

// 0x1119A700  slot 11 +44  WriteStat(StatId, FLOAT Value)
void FHuxStatNotifyProvider_XML_WriteStatFloat(FHuxStatNotifyProvider_XML* This, DWORD StatId, FLOAT Value)
{
	if (This->Unknown76)
	{
		if (This->EnabledStats.Find(StatId))
		{
			This->WriteString("\t\t\t\t<Stat ID=\"%d\" V=\"%f\"/>\r\n", StatId, (DOUBLE)Value);
		}
	}
}

// 0x1119A6B0  slot 12 +48  WriteStat(StatId, ParentId, InstanceId, ParentInstanceId, ThreadId, Value, CallsPerFrame).
// ParentId is not written (same as the 2007 provider).
void FHuxStatNotifyProvider_XML_WriteStatFull(FHuxStatNotifyProvider_XML* This, DWORD StatId, DWORD ParentId, DWORD InstanceId,
	DWORD ParentInstanceId, DWORD ThreadId, DWORD Value, DWORD CallsPerFrame)
{
	if (This->Unknown76)
	{
		if (This->EnabledStats.Find(StatId))
		{
			This->WriteString("\t\t\t\t<Stat ID=\"%d\" IID=\"%d\" PID=\"%d\" TID=\"%d\" V=\"%d\" PF=\"%d\"/>\r\n",
				StatId, InstanceId, ParentInstanceId, ThreadId, Value, CallsPerFrame);
		}
	}
}

// 0x11198C40  slot 13 +52  SetFrameNumber. Huxley throttles the sampling: a new frame element is only started when
// 1/StatFPS seconds have passed since the last one; otherwise bRecordFrame is cleared and the WriteStat calls are dropped.
// The exe does NOT call the base SetFrameNumber, it stores CurrentFrame itself (only inside the throttle branch).
void FHuxStatNotifyProvider_XML_SetFrameNumber(FHuxStatNotifyProvider_XML* This, DWORD FrameNumber)
{
	const DOUBLE Now = appSeconds();										// ++qword_123A6470 + QueryPerformanceCounter, inlined
	if (1.0 / This->StatFPS <= Now - This->LastFrameTime)
	{
		This->LastFrameTime = Now;
		This->Unknown76 = 1;											// bRecordFrame
		if (FrameNumber != (DWORD)This->Reserved12 && This->Reserved12 != -1)
		{
			This->WriteString("\t\t\t</Stats>\r\n");
			This->WriteString("\t\t</Frame>\r\n");
		}
		This->Reserved12 = FrameNumber;									// CurrentFrame
		This->WriteString("\t\t<Frame N=\"%d\">\r\n", FrameNumber);
		This->WriteString("\t\t\t<Stats>\r\n");
	}
	else
	{
		This->Unknown76 = 0;
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyWindowsClient  (source file: huxleyengine.cpp, guess; the class is in HuxleyEngine_04.types.h)
-----------------------------------------------------------------------------*/

// 0x111978E0  slot 69 +276 (UClient::Init(UEngine*), stdcall in the exe). Skipped completely when the engine bookkeeping table is
// active (the multi-engine dedicated commandlets, GHuxleyEngineTableEnabled = 0x123F04D0).
void UHuxleyWindowsClient::Init(UEngine* InEngine)
{
	if (!GHuxleyEngineTableEnabled)
	{
		HxWinDrv_UWindowsClient_Init(this, InEngine);			// 0x109378E0
	}
}

// 0x11197900  slot 70 +280 (UClient::Tick(FLOAT))
void UHuxleyWindowsClient::Tick(FLOAT DeltaTime)
{
	if (!GHuxleyEngineTableEnabled)
	{
		HxWinDrv_UWindowsClient_Tick(this, DeltaTime);			// 0x109390A0
	}
}

// 0x11197920  slot 18 +72 (UObject::ShutdownAfterError): jmp 0x10936980 = UWindowsClient::ShutdownAfterError, nothing else
void UHuxleyWindowsClient::ShutdownAfterError()
{
	UWindowsClient::ShutdownAfterError();
}

// 0x11199520  slot 11 +44 (UObject::FinishDestroy). On the class default object ten dwords (+0x74..+0x98, members of the
// UWindowsClient base, guess: the viewport arrays) are zeroed first so the base FinishDestroy has nothing to free.
void UHuxleyWindowsClient::FinishDestroy()
{
	if (HasAnyFlags(RF_ClassDefaultObject))							// (ObjectFlags low dword & 0x200)
	{
		appMemzero((BYTE*)this + 0x74, 10 * sizeof(DWORD));			// 64BIT: raw offsets
	}
	HxWinDrv_UWindowsClient_FinishDestroy(this);				// 0x10937080
}

/*-----------------------------------------------------------------------------
	UTextComponent / UHuxleySpriteComponent  (source file: huxleyengine.cpp)
-----------------------------------------------------------------------------*/

// 0x11197970  slot 127 +508
void UTextComponent::SetFont(UFont* NewFont)
{
	Font = NewFont;
	BeginDeferredReattach();			// 0x10BC5320
}

// 0x11197930  slot 129 +516
void UTextComponent::SetTextColor(FColor NewColor)
{
	TextColor = NewColor;
	BeginDeferredReattach();
}

// 0x11197950  slot 130 +520
void UTextComponent::SetSize(FLOAT NewSize)
{
	Size = NewSize;
	BeginDeferredReattach();
}

#if RECOMP_PENDING_DECLS
// 0x11199830  slot 88 +352 (UPrimitiveComponent::UpdateBounds, no Super call). The bounds are a box around the component origin
// (the translation row of LocalToWorld). QUIRKS: BoxExtent is (TextWidth, TextWidth, Size * DrawScale) and the sphere radius
// is derived from Size alone, TextWidth does not enter it.
void UTextComponent::UpdateBounds()
{
	const FLOAT Scale = Owner ? Owner->DrawScale : 1.0f;			// Owner +0x54, AActor::DrawScale +0x14C
	const FLOAT ScaledSize = Size * Scale;
	Bounds = FBoxSphereBounds(LocalToWorld.GetOrigin(), FVector(TextWidth, TextWidth, ScaledSize), appSqrt(ScaledSize * ScaledSize * 3.0f));
}
#endif

// 0x111979D0  slot 127 +508. Stores the texture and the 16-byte coordinate block (+0x1D4..+0x1E3), then reattaches.
void UHuxleySpriteComponent::SetSprite(UTexture2D* texture, FTextureCoordinates Coords)
{
	Sprite = texture;
	Coordinates = Coords;
	BeginDeferredReattach();
}

// 0x11199A80  slot 128 +512 (FVector2D returned through a hidden pointer). An all-zero coordinate block (every |component|
// below a small epsilon, 0x10C35050) means "whole texture": the size comes from the texture, otherwise from UL / VL.
FVector2D UHuxleySpriteComponent::GetSpriteSize()
{
	FVector2D Result;
	if (!(Abs(Coordinates.U) < KINDA_SMALL_NUMBER && Abs(Coordinates.V) < KINDA_SMALL_NUMBER
		&& Abs(Coordinates.UL) < KINDA_SMALL_NUMBER && Abs(Coordinates.VL) < KINDA_SMALL_NUMBER))
	{
		Result.X = Coordinates.UL;
		Result.Y = Coordinates.VL;
	}
	else
	{
		Result.X = (FLOAT)Sprite->SizeX;						// UTexture2D +0xDC
		Result.Y = (FLOAT)Sprite->SizeY;						// +0xE0
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	Commandlets (source file: huxleycommandlet.cpp; the classes are in HuxleyEngine_05.types.h)
	StaticInitialize() of the two Huxley commandlets: the exe writes all five flag bits (+0x80, bits 0..4) with one masked store.
-----------------------------------------------------------------------------*/

// 0x11198200  value 0x1A: IsServer 0, IsClient 1, IsEditor 0, LogToConsole 1, ShowErrorCount 1
void UDummyClientsCommandlet_StaticInitialize(UDummyClientsCommandlet* This)
{
	This->IsServer = FALSE;
	This->IsClient = TRUE;
	This->IsEditor = FALSE;
	This->LogToConsole = TRUE;
	This->ShowErrorCount = TRUE;
}

// 0x11198250  value 0x19: IsServer 1, IsClient 0, IsEditor 0, LogToConsole 1, ShowErrorCount 1
void UHuxleyServerCommandlet_StaticInitialize(UHuxleyServerCommandlet* This)
{
	This->IsServer = TRUE;
	This->IsClient = FALSE;
	This->IsEditor = FALSE;
	This->LogToConsole = TRUE;
	This->ShowErrorCount = TRUE;
}

/*-----------------------------------------------------------------------------
	Free helpers (source file: huxleyengine.cpp)
-----------------------------------------------------------------------------*/

// 0x111936E0  Unreferenced (no code or data xref in the IDB). Returns the constant 90; purpose unknown.
INT HuxUnknownConst90()
{
	return 90;
}

// 0x11197750  (retn 8, two unused stack arguments; unreferenced) huxleyengine.cpp:3207. A deprecated function: it only asserts.
void HuxDeprecatedFunction(INT, INT)
{
	check(!TEXT("Deprecated function"));		// HuxleyEngine.cpp:3207  !TEXT("Deprecated function")
}

// 0x111977C0  (stdcall) Unreferenced setter of the global 0x123DA2CC.
void HuxSetUnknownInt123DA2CC(INT Value)
{
	GHuxUnknownInt123DA2CC = Value;
}

// 0x111982F0  FHuxleyWatchList::Clear ("STAT GENERIC NONE", HuxleyEngine_03.types.h). Walks the stat list (head at +0x200, Next at
// +0x204 of every record, see FHuxleyStatGroup in HuxleyEngine_01.types.h) and frees each record with GMalloc->Free WITHOUT
// running its destructor; then clears the head.
void FHuxleyWatchList::Clear()
{
	BYTE** Head = (BYTE**)((BYTE*)this + 0x200);
	for (BYTE* Stat = *Head; Stat; )
	{
		BYTE* Next = *(BYTE**)(Stat + 0x204);
		appFree(Stat);
		Stat = Next;
	}
	*Head = NULL;
}

// 0x11198E50  FHuxleyAsyncNetPendingWorld::BroadcastText (declared in HuxleyEngine_05.types.h). Sends Text to every client
// connection of the net driver and flushes it. QUIRK: the text is used as the printf FORMAT of Connection->Logf. The driver
// pointer is re-read after every connection (and the loop bound follows it).
void FHuxleyAsyncNetPendingWorld::BroadcastText(const TCHAR* Text)
{
	UNetDriver* Driver = NetDriver;										// this+0x08
	if (Driver)
	{
		for (INT Index = 0; Index < Driver->ClientConnections.Num(); Index++)	// ClientConnections: data +0x4C, num +0x50
		{
			UNetConnection* Connection = Driver->ClientConnections(Index);
			Connection->Logf(Text);
			Connection->FlushNet();										// vtable +308
			Driver = NetDriver;
		}
	}
}

// 0x11198EB0  (stdcall, arguments in this order) one line of the progress broadcast: the same text SendProgress (0x1119A870) and the
// join code in HuxleyEngine_06.cpp send, for ONE connection.
void __stdcall HuxSendProgressToConnection(FHuxleyPendingProgress* Entry, UNetConnection* Connection)
{
	if (Entry)
	{
		Connection->Logf(TEXT("PROGRESS PID=%d PRG=%d"), Entry->PID, (INT)Entry->Progress);
	}
}

// 0x11199300  Main loop shared by UDummyClientsCommandlet / UHuxleyServerCommandlet (called from both Main()). It is the body of
// UServerCommandlet::Main (UnEngine.cpp) with the engine tick replaced by Callback(GDeltaTime) and WITHOUT the
// "GameInfo.GameEnding" notification and the stat advance: Ctrl-C from the .com wrapper just sets GIsRequestingExit.
INT HuxEngineMainLoop(void (__cdecl* Callback)(DOUBLE))
{
	GIsRunning = 1;						// dword_123A2BDC
	GIsRequestingExit = FALSE;			// dword_123A2BF8
	FEvent* ComWrapperShutdownEvent = GSynchronizeFactory->CreateSynchEvent(TRUE, TEXT("ComWrapperShutdown"));	// factory vtable +4
	appSeconds();						// ++qword_123A6470 + QueryPerformanceCounter, result unused
	while (GIsRunning)
	{
		if (GIsRequestingExit)
		{
			break;
		}
		UpdateTimeAndHandleMaxTickRate();	// 0x1090D8A0
		Callback(GDeltaTime);				// dbl_1235D368
		// FEvent::Wait is at vtable +20 in the exe (the FEvent of 3240 has an extra slot 0, a destructor)
		// retail slot 5 and ours (0 dtor, 1 Create, 2 Trigger, 3 Reset, 4 Pulse, 5 Wait) agree; named call
		if (ComWrapperShutdownEvent->Wait(0) == 1)
		{
			GIsRequestingExit = TRUE;
		}
	}
	GSynchronizeFactory->Destroy(ComWrapperShutdownEvent);			// factory vtable +8
	GIsRunning = 0;
	return 0;
}

// 0x1119A790  Walks a sequence tree: for every nested sequence first, then for every sequence object of this one that is a
// UHuxleySeqEvent_BRTLoadingStarted, runs CheckActivate(WorldInfo, NULL, FALSE, NULL, FALSE) (vtable +384, slot 96). The
// originator is GWorld->GetWorldInfo() (0x10AD0BF0: PersistentLevel->Actors(0)). Called after the BRT level is loaded.
void HuxleyActivateSequenceObjects(USequence* Sequence)
{
	if (Sequence)
	{
		for (INT Index = 0; Index < Sequence->NestedSequences.Num(); Index++)
		{
			HuxleyActivateSequenceObjects(Sequence->NestedSequences(Index));
		}
		for (INT Index = 0; Index < Sequence->SequenceObjects.Num(); Index++)
		{
			USequenceObject* Object = Sequence->SequenceObjects(Index);
			if (Object)
			{
				UHuxleySeqEvent_BRTLoadingStarted* Event = Cast<UHuxleySeqEvent_BRTLoadingStarted>(Object);
				if (Event)
				{
					Event->CheckActivate(GWorld->GetWorldInfo(), NULL, FALSE, NULL, FALSE);
				}
			}
		}
	}
}

// 0x1119A040  Cast<UHuxleyMonsterAggroComponent>(Object): the exe's Cast<> template instantiation (generated; kept as a named wrapper
// because HuxleyEngine_03.cpp calls it through this extern).
UObject* HuxleyCastAggroComponent(UObject* Component)
{
	return Cast<UHuxleyMonsterAggroComponent>(Component);
}

// 0x1119A4D0  Static initializer helper of GHuxStatAppendedName (0x123F0710, called from 0x11C7D430): the local time as
// "YYYYMMDDhhmmss" in a global 1024-TCHAR buffer (0x123F0740), returned by pointer. QUIRKS: the length passed to wcsftime / strftime is
// 0x800, twice the buffer; the ANSI path goes through a 1024-byte stack buffer and converts it.
static TCHAR GHuxStatTimeStampBuffer[1024];								// 0x123F0740
TCHAR* HuxStatTimeStamp()
{
	GHuxStatTimeStampBuffer[0] = 0;
	__time64_t Time;
	_time64(&Time);
	struct tm Tm;
	_localtime64_s(&Tm, &Time);
	if (GUnicode)														// dword_123A6424
	{
		wcsftime(GHuxStatTimeStampBuffer, 0x800, L"%Y%m%d%H%M%S", &Tm);
	}
	else
	{
		ANSICHAR Buffer[1024];
		appMemzero(Buffer, sizeof(Buffer));
		strftime(Buffer, 0x800, "%Y%m%d%H%M%S", &Tm);
		wcscpy_s(GHuxStatTimeStampBuffer, 0x400, ANSI_TO_TCHAR(Buffer));
	}
	return GHuxStatTimeStampBuffer;
}
