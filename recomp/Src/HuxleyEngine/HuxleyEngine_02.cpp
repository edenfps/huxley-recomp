// HuxleyEngine_02.cpp : huxleyengine.cpp slice 02 (functions idx 49-102, 0x1119D2F0 .. 0x1119FEC0).
// Contents: Huxley's world-space text and sprite scene proxies (FTextSceneProxy, FHuxleySpriteSceneProxy) and the font
// drawing/measuring routine they share, UTextComponent::SetText/CreateSceneProxy, the dedicated multi-client main loop
// (UDummyClientsCommandlet / UHuxleyServerCommandlet), the XML stat provider with stat-group filtering, the typed object
// reference collector, and a few small helpers. Template instantiations, event wrappers and IMPLEMENT_CLASS pieces are
// generated and only listed in the NOTES file.
#include "RecompEngine.h"
#include "HuxleyGameClasses.h"
#include "HuxleyNativeOnly.h"
#include "HuxleyEngine_02.types.h"

/*-----------------------------------------------------------------------------
	Engine pieces that live outside this slice
-----------------------------------------------------------------------------*/

extern INT HuxEngineMainLoop(void (__cdecl* Callback)(DOUBLE));          // 0x11199300 (slice 01): sets the running flags, loops calling Callback(delta)
// 0x109ABC70 = UObject::CreatePackage as the 3240 exe has it (language-suffix trim first); private engine tree, Core
// Port3240_engine.cpp (link wave 1: was HuxResolveObjectName(Outer, Name, 0)).
extern UPackage* CreatePackage3240(UObject* Outer, const TCHAR* Name);
// 0x1239A960 = GStatManager's FirstGroup (link wave 1: was GHuxFirstStatGroup); walked with GetGroupIterator().
extern FString GHuxStatAppendedName;                                      // 0x123F0710 (FString global read when the XML provider is built)
extern TArray<FHuxClientContext> GHuxClientContexts;                      // 0x123F0724 data / 0x123F0728 num
extern TArray<UObject*> GHuxClientContextObjects;                         // 0x123BCA14 data / +4 num / +8 max (a 3240 engine global; defined as a stand-in in HuxleyEngine_Link.cpp, NOT UObject::GObjObjects which is at 0x123D2730)

// Slot 3 of the exe's FPrimitiveDrawInterface is DrawSprite with U/V/UL/VL and a blend-mode argument (the 2007 reference
// DrawSprite has neither): Position, SizeX, SizeY, U, V, UL, VL, Sprite, Color, DepthPriorityGroup, BlendMode.
typedef void (__thiscall* PFN_PDI_DrawSprite3240)(FPrimitiveDrawInterface* PDI, const FVector& Position, FLOAT SizeX, FLOAT SizeY,
	FLOAT U, FLOAT V, FLOAT UL, FLOAT VL, const FTexture* Sprite, const FLinearColor& Color, BYTE DepthPriorityGroup, INT BlendMode);

static void PDI_DrawSprite3240(FPrimitiveDrawInterface* PDI, const FVector& Position, FLOAT SizeX, FLOAT SizeY,
	FLOAT U, FLOAT V, FLOAT UL, FLOAT VL, const FTexture* Sprite, const FLinearColor& Color, BYTE DepthPriorityGroup, INT BlendMode)
{
	// PORT3240: the engine's DrawSpriteUV is the retail slot 3 (sub-rectangle + translucency); the old 6-argument DrawSprite drew the
	// whole font page for every glyph (NPC names came out as thin dashes)
	PDI->DrawSpriteUV(Position, SizeX, SizeY, U, V, UL, VL, Sprite, Color, DepthPriorityGroup, BlendMode);
}

/*-----------------------------------------------------------------------------
	Font string measure / draw (shared by the text proxy and UTextComponent::SetText)
-----------------------------------------------------------------------------*/

// 0x1119D2F0 (usercall: Font arrives in ESI, FVector2D comes back through a hidden pointer)
// With bDraw FALSE it only measures: Result.X is the summed glyph width, Result.Y the height of glyph 0. With bDraw TRUE it
// draws every glyph as a camera-facing sprite along the axis (AxisX, AxisY, AxisZ) starting at (X, Y, Z).
// The loop runs over Text.Len() (0x10901700 = FString::Len); an earlier reading took it for TArray::Num, so glyph 0 is NOT measured
// and drawn once more after the last character. Characters(0) is read without a bounds check (an empty font crashes).
// A glyph with VSize 0 divides by zero.
FVector2D HuxFontMeasureOrDraw(UFont* Font, const FString& Text, FLOAT Size, UBOOL bDraw, FPrimitiveDrawInterface* PDI,
	FLOAT X, FLOAT Y, FLOAT Z, FLOAT AxisX, FLOAT AxisY, FLOAT AxisZ, FColor Color, BYTE DepthPriorityGroup, INT BlendMode)
{
	// PORT3240: typed access to our UFont (the retail raw offsets 0x44/0x50/0x5C/0x70 do not match the 3240 layout: they read
	// garbage, every TextComponent measured TextWidth = NaN and no NPC name was ever drawn)
	TArray<FFontCharacter>& Characters = Font->Characters;
	TArray<UTexture2D*>&    Textures   = Font->Textures;
	const INT               IsRemapped = Font->IsRemapped;

	FVector2D Result;
	Result.X = 0.f;
	Result.Y = (FLOAT)Characters(0).VSize;		// *(Characters.Data + 12), unchecked
	// FString inherits TArray<TCHAR> protected; the exe reads ArrayNum and Data directly (0x10901700 is TArray::Num)
	const TArray<TCHAR>& TextChars = *(const TArray<TCHAR>*)&Text;
	// PORT3240: 0x10901700 is FString::Len() (ArrayNum - 1), not TArray::Num - the terminating NUL is NOT measured (measuring it
	// read the all-zero glyph and made every TextWidth NaN)
	if (Text.Len() <= 0)
	{
		return Result;
	}

	for (INT CharIndex = 0; CharIndex < Text.Len(); CharIndex++)
	{
		const WORD Ch = (WORD)TextChars(CharIndex);
		WORD Glyph;

		if (IsRemapped)
		{
			// TMap<WORD,WORD> lookup; a missing key falls back to glyph 127
			const WORD* Found = Font->CharRemap.Find(Ch);
			Glyph = Found ? *Found : 127;
		}
		else if (Ch < Characters.Num())
		{
			Glyph = 127;
			if (Characters(Ch).VSize)
			{
				Glyph = Ch;
			}
		}
		else
		{
			Glyph = 127;
		}

		if (Glyph < Characters.Num())
		{
			const FFontCharacter& Char = Characters(Glyph);
			if (Char.TextureIndex < Textures.Num())
			{
				UTexture2D* Tex = Textures(Char.TextureIndex);
				if (Tex)
				{
					const FLOAT USize = (FLOAT)Char.USize;
					const FLOAT VSize = (FLOAT)Char.VSize;
					const FLOAT GlyphWidth = USize * Size / VSize;		// glyph scaled so its height is Size

					if (bDraw)
					{
						const FLOAT StartU = (FLOAT)Char.StartU;
						const FLOAT StartV = (FLOAT)Char.StartV;
						const FLinearColor LinearColor(Color);			// 0x10A1E590 (FColor -> FLinearColor, gamma pow)
						const FLOAT AdvanceX = AxisX * GlyphWidth;
						const FLOAT AdvanceY = AxisY * GlyphWidth;
						const FLOAT AdvanceZ = AxisZ * GlyphWidth;
						const FVector Position(AdvanceX * 0.5f + X, Y + AdvanceY * 0.5f, Z + AdvanceZ * 0.5f);
						const FLOAT TexSizeX = (FLOAT)Tex->SizeX;
						const FLOAT TexSizeY = (FLOAT)Tex->SizeY;
						PDI_DrawSprite3240(PDI, Position, GlyphWidth * 0.5f, Size * 0.5f,
							StartU / TexSizeX, StartV / TexSizeY, USize / TexSizeX, VSize / TexSizeY,
							Tex->Resource, LinearColor, DepthPriorityGroup, BlendMode);
						X += AdvanceX;
						Y += AdvanceY;
						Z += AdvanceZ;
					}
					else
					{
						Result.X += GlyphWidth;
					}
				}
			}
		}
	}
	return Result;
}

/*-----------------------------------------------------------------------------
	FTextSceneProxy
-----------------------------------------------------------------------------*/

// 0x1119D620
FTextSceneProxy::FTextSceneProxy(const UTextComponent* InComponent)
	: FPrimitiveSceneProxy(InComponent)		// 0x10C766E0
	, Size(InComponent->Size)
	, Font(InComponent->Font)
	, TextColor(InComponent->TextColor)
	, Text(InComponent->Text)
	, TextWidth(InComponent->TextWidth)
	, TextHeight(InComponent->TextHeight)
	, bTranslucent(InComponent->bTranslucent & 1)
{
}

// 0x1119D700 (slot 17, +68): the memory stat id of this proxy type
EMemoryStats FTextSceneProxy::GetMemoryStatType() const
{
	return (EMemoryStats)1018;
}

// 0x1119D710 (slot 16, +64): Origin = LocalToWorld origin (the three floats at proxy+80)
void FTextSceneProxy::OnTransformChanged()
{
	Origin = LocalToWorld.GetOrigin();
}

// 0x1119D770 (slot 3, +12)
void FTextSceneProxy::DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags)
{
	const BYTE DPG = GetDepthPriorityGroup(View);		// bUseViewOwnerDPG && IsOwnedBy(View->ViewActor) ? ViewOwnerDPG : DPG
	if (InDepthPriorityGroup != DPG)
	{
		return;
	}
	if (appStricmp(*Text, TEXT("")) == 0)
	{
		return;
	}

	// First row of the inverse view matrix (D3DXMatrixInverse in the exe, 0x10957040) is the camera's right vector. The exe
	// builds it as M[0][0] + 0*M[1][0] + ... which equals the plain row unless a matrix entry is infinite or NaN.
	const FMatrix InvView = View->ViewMatrix.Inverse();
	const FVector Right(InvView.M[0][0], InvView.M[0][1], InvView.M[0][2]);

	// SafeNormal as compiled: exact-ish 1/sqrt refined by one Newton step, SMALL_NUMBER = 1e-8
	const FLOAT SquareSum = Right.Z * Right.Z + Right.Y * Right.Y + Right.X * Right.X;
	FVector Axis;
	if (SquareSum == 1.f)
	{
		Axis = Right;
	}
	else if (SquareSum >= 1.e-8f)
	{
		const FLOAT InvRoot = 1.f / appSqrt(SquareSum);
		const FLOAT Scale = (3.f - (InvRoot * SquareSum) * InvRoot) * (InvRoot * 0.5f);
		Axis = FVector(Right.X * Scale, Right.Y * Scale, Right.Z * Scale);
	}
	else
	{
		Axis = FVector(0.f, 0.f, 0.f);
	}

	// The string is centred on Origin: start half a text width back along the axis
	const FLOAT HalfWidth = TextWidth * 0.5f;
	const FLOAT Start0 = Origin.X - Axis.X * HalfWidth;
	const FLOAT Start1 = Origin.Y - Axis.Y * HalfWidth;
	const FLOAT Start2 = Origin.Z - Axis.Z * HalfWidth;
	HuxFontMeasureOrDraw(Font, Text, Size, TRUE, PDI, Start0, Start1, Start2, Axis.X, Axis.Y, Axis.Z, TextColor, DPG, bTranslucent);
}

// 0x1119DA70 (slot 11, +44)
FPrimitiveViewRelevance FTextSceneProxy::GetViewRelevance(const FSceneView* View)
{
	FPrimitiveViewRelevance Result;		// the exe stores 0x100 (only bOpaqueRelevance) into the low half
	Result.bDynamicRelevance = IsShown(View);			// 0x10C731C0
	Result.bTranslucentRelevance = bTranslucent;
	// SetDPG (0x10B00BD0): bit 4+DPG; the value is "sprites are shown" (ShowFlags 0x200 = SHOW_Sprites)
	Result.SetDPG(GetDepthPriorityGroup(View), (View->Family->ShowFlags & SHOW_Sprites) != 0);
	return Result;
}

// 0x1119DB10 (slot 18, +72)
DWORD FTextSceneProxy::GetMemoryFootprint() const
{
	return sizeof(*this) + GetAllocatedSize();		// 208 + 4 * Owners.Max
}

/*-----------------------------------------------------------------------------
	FHuxleySpriteSceneProxy
-----------------------------------------------------------------------------*/

// 0x1119DD00 (slot 3, +12)
void FHuxleySpriteSceneProxy::DrawDynamicElements(FPrimitiveDrawInterface* PDI, const FSceneView* View, UINT InDepthPriorityGroup, DWORD Flags)
{
	const BYTE DPG = GetDepthPriorityGroup(View);
	if (InDepthPriorityGroup != DPG || Sprite == NULL)
	{
		return;
	}

	FLOAT DrawSizeX = SizeX;
	FLOAT DrawSizeY = SizeY;

	// X-axis-only scaling in a perspective view: shrink the sprite when it is farther than ReferenceSize allows.
	// (ProjectionMatrix.M[3][3] != 1 means perspective. The exe reads the projection at View+0x80/+0x94/+0xBC and the
	// view-projection matrix at View+0x210.)
	if (bXAxisOnlyScale && View->ProjectionMatrix.M[3][3] != 1.f)
	{
		const FLOAT MinFocal = Min(View->ProjectionMatrix.M[0][0], View->ProjectionMatrix.M[1][1]);		// 0x10907960
		const FLOAT ProjectedW = View->ViewProjectionMatrix.TransformFVector(Origin).W;				// 0x10EA2B30, W component
		const FLOAT Scale = ProjectedW * (ReferenceSize / MinFocal);
		if (Scale < 1.f)
		{
			DrawSizeX *= Scale;
			DrawSizeY *= Scale;
		}
	}

	const FLOAT TexSizeX = (FLOAT)(UINT)Sprite->GetSizeX();
	const FLOAT TexSizeY = (FLOAT)(UINT)Sprite->GetSizeY();
	FLOAT U  = Coordinates.U / TexSizeX;
	FLOAT V  = Coordinates.V / TexSizeY;
	FLOAT UL = Coordinates.UL / TexSizeX;
	FLOAT VL = Coordinates.VL / TexSizeY;
	// 0x10C35050: all four coordinates below 0.0001 means "whole texture"
	if (Abs(Coordinates.U) < 0.0001f && Abs(Coordinates.V) < 0.0001f && Abs(Coordinates.UL) < 0.0001f && Abs(Coordinates.VL) < 0.0001f)
	{
		U = 0.f;
		V = 0.f;
		UL = 1.f;
		VL = 1.f;
	}

	const FLinearColor LinearColor(Color);		// 0x10A1E590

	// UPrimitiveComponent::ViewSpaceTranslation (proxy +112, copied in the base constructor) is applied in camera space
	const FMatrix InvView = View->ViewMatrix.Inverse();		// D3DXMatrixInverse, 0x10957040
	const FVector WorldOffset = InvView.TransformNormal(ViewSpaceTranslation);
	const FVector Position(Origin.X + WorldOffset.X, Origin.Y + WorldOffset.Y, Origin.Z + WorldOffset.Z);

	PDI_DrawSprite3240(PDI, Position, DrawSizeX, DrawSizeY, U, V, UL, VL, Sprite, LinearColor, DPG, bTranslucent);
}

// 0x1119DFE0 (slot 11, +44)
FPrimitiveViewRelevance FHuxleySpriteSceneProxy::GetViewRelevance(const FSceneView* View)
{
	FPrimitiveViewRelevance Result;
	Result.bDynamicRelevance = IsShown(View);
	Result.bTranslucentRelevance = bTranslucent;
	Result.SetDPG(GetDepthPriorityGroup(View), (View->Family->ShowFlags & SHOW_Sprites) != 0);
	return Result;
}

// 0x1119E080 (slot 18, +72)
DWORD FHuxleySpriteSceneProxy::GetMemoryFootprint() const
{
	return sizeof(*this) + GetAllocatedSize();
}

/*-----------------------------------------------------------------------------
	UTextComponent / UHuxleySpriteComponent
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x1119DB70 (slot 114, +456)
FPrimitiveSceneProxy* UTextComponent::CreateSceneProxy()
{
	return new FTextSceneProxy(this);
}
#endif

// 0x1119DBF0 (slot 128, +512): replace the text, re-measure it, queue a reattach
void UTextComponent::SetText(const FString& NewText)
{
	if (&Text != &NewText)
	{
		Text = NewText;
	}
	const FVector2D Dimensions = HuxFontMeasureOrDraw(Font, Text, Size, FALSE, NULL, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, FColor(0, 0, 0, 0), 0, 0);
	TextWidth = Dimensions.X;
	TextHeight = Dimensions.Y;
	BeginDeferredReattach();		// 0x10BC5320
}

#if RECOMP_PENDING_DECLS
// 0x1119FDB0 (slot 115, +460): the sprite proxy keeps a fixed Origin, so it is rebuilt every time the component moves
UBOOL UHuxleySpriteComponent::ShouldRecreateProxyOnUpdateTransform() const
{
	return TRUE;
}
#endif

/*-----------------------------------------------------------------------------
	Object lookup by dotted path
-----------------------------------------------------------------------------*/

// 0x1119E090 (cdecl, FString by value; the callee destroys it). "Pkg.Group.Name": split at the LAST dot, resolve the left
// part recursively as the outer, then resolve the right part inside it. Empty path gives NULL. Without a dot the right
// part is empty and the whole string is resolved with no outer.
UObject* HuxFindObjectByDottedName(FString Path)
{
	if (appStricmp(*Path, TEXT("")) == 0)
	{
		return NULL;
	}
	FString Left, Right;
	Path.Split(TEXT("."), &Left, &Right, TRUE);
	UObject* Outer = NULL;
	if (appStricmp(*Right, TEXT("")) != 0)
	{
		Outer = HuxFindObjectByDottedName(Left);
	}
	else
	{
		Right = Path;
	}
	return CreatePackage3240(Outer, *Right);
}

/*-----------------------------------------------------------------------------
	Multi-client contexts and the dedicated main loop
-----------------------------------------------------------------------------*/

// 0x1119F2A0 (usercall: context in ECX): make this context's engine and world current, and give every object it owns back its
// original name (they are parked under "TransLevel_<index>_<name>" while another context runs, see Suspend)
void FHuxClientContext::MakeCurrent()
{
	GEngine = Engine;
	GWorld = World;
	for (TMap<FString,UObject*>::TIterator It(Objects); It; ++It)
	{
		GHuxClientContextObjects.AddItem(It.Value());
		It.Value()->Rename(*It.Key(), NULL, REN_ForceNoResetLoaders);		// vtable slot 43 (+172), flags 1
	}
}

// 0x1119F3A0 (usercall: context in ECX): take the owned objects off the global list and rename them out of the way
void FHuxClientContext::Suspend()
{
	for (TMap<FString,UObject*>::TIterator It(Objects); It; ++It)
	{
		GHuxClientContextObjects.RemoveItem(It.Value());		// 0x10981670
		It.Value()->Rename(*FString::Printf(TEXT("TransLevel_%d_%s"), Index, *It.Key()), NULL, REN_ForceNoResetLoaders);
	}
}

// 0x1119F4D0 (cdecl, DOUBLE argument): per-iteration callback of the main loop. Runs one engine tick for every client
// context, each with its own GEngine/GWorld.
static void __cdecl HuxClientContextsTick(DOUBLE DeltaTime)
{
	for (INT ContextIndex = 0; ContextIndex < GHuxClientContexts.Num(); ContextIndex++)
	{
		FHuxClientContext& Context = GHuxClientContexts(ContextIndex);
		Context.MakeCurrent();
		if (Context.Hook)
		{
			// vtable slot 12 (+0x30) with one argument, 0. On UObject that slot is Serialize(FArchive&), so this is not a plain
			// UObject; the type of the hook object is unresolved.
			typedef void (__thiscall* PFN_HookSlot12)(void* Self, INT Arg);
			((PFN_HookSlot12)(*(void***)Context.Hook)[12])(Context.Hook, 0);
		}
		GEngine->Tick((FLOAT)DeltaTime);		// UEngine vtable +0x114 (slot 69)
		Context.Suspend();
	}
}

// 0x1119F550 (slot 69, +276)
INT UDummyClientsCommandlet::Main(const FString& Params)
{
	return HuxEngineMainLoop(HuxClientContextsTick);
}

// 0x1119F560 (slot 69, +276): identical body to UDummyClientsCommandlet::Main
INT UHuxleyServerCommandlet::Main(const FString& Params)
{
	return HuxEngineMainLoop(HuxClientContextsTick);
}

/*-----------------------------------------------------------------------------
	FHuxStatNotifyProvider_XML
-----------------------------------------------------------------------------*/

// 0x1119EF70: enable one stat group: remember its id, then every stat id of its seven stat lists
// (list 0 and 1 are the canonical/cycle stat lists whose Next is at +0x148, the other five use Next at +0x10)
void FHuxStatNotifyProvider_XML::EnableGroup(const FHuxStatGroupRaw* Group)
{
	EnabledGroups.Set(Group->GroupId, 1);
	for (INT List = 0; List < 7; List++)
	{
		const INT NextOffset = (List < 2) ? 328 : 16;
		for (BYTE* Stat = Group->FirstStat[List]; Stat; Stat = *(BYTE**)(Stat + NextOffset))
		{
			EnabledStats.Set(*(DWORD*)(Stat + 4), 1);
		}
	}
}

// 0x1119F0C0
FHuxStatNotifyProvider_XML::FHuxStatNotifyProvider_XML()
	: FHuxStatNotifyProviderFile3240(TEXT("HuxXmlStatNotifyProvider"))	// 0x10A18D50
{
	File = NULL;
	AppendedName = *GHuxStatAppendedName;
	StatFPS = 100.f;
	LastFrameTime = 0.0;
}

// 0x1119F130 (slot 0): "ENABLEDSTATS=A;B;C" on the command line selects stat groups (matched case-insensitively against
// the group description), "STATFPS=" sets the sample rate; then the base file init and the XML header
UBOOL FHuxStatNotifyProvider_XML::Init()
{
	TCHAR Names[1024];
	if (Parse(appCmdLine(), TEXT("ENABLEDSTATS="), Names, 1024))
	{
		TCHAR* Token = Names;
		TCHAR* Separator;
		do
		{
			Separator = appStrstr(Token, TEXT(";"));
			if (Separator)
			{
				*Separator = 0;
			}
			for (FStatManager::FStatGroupIterator GroupIt = GStatManager.GetGroupIterator(); GroupIt; ++GroupIt)
			{
				FHuxStatGroupRaw* Group = (FHuxStatGroupRaw*)*GroupIt;	// same layout as the engine's FStatGroup (see the type)
				if (appStricmp(Group->Desc, Token) == 0)
				{
					EnableGroup(Group);
				}
			}
			Token += appStrlen(Token) + 1;
		}
		while (Separator);
	}
	Parse(appCmdLine(), TEXT("STATFPS="), StatFPS);

	const UBOOL bOk = InitFile();		// 0x10A1F190
	if (bOk)
	{
		WriteString("<StatFile SecondsPerCycle=\"%e\">\r\n", GSecondsPerCycle);		// 0x10A1EDD0
	}
	return bOk;
}

// 0x1119F230 (factory vtable slot 0): operator new(80, 8) + constructor
FHuxStatNotifyProvider_XML* FStatNotifyProvider_HuxXMLFactory::CreateInstance()
{
	return new FHuxStatNotifyProvider_XML();
}

/*-----------------------------------------------------------------------------
	FArchiveTypedObjectReferenceCollector
-----------------------------------------------------------------------------*/

// 0x1119E940. The base constructor (inlined here) is TArchiveObjectReferenceCollector<UObject>'s: ObjectArray +116,
// ArIsObjectReferenceCollector (+88) = 1, ArIsPersistent (+28) = bShouldIgnoreTransient, ArIgnoreArchetypeRef (+68) =
// bShouldIgnoreArchetypes, LimitOuter +132, bRequireDirectOuter +136. The recursion argument is ignored: after the filter
// copy the exe forces bSerializeRecursively (+140) to 1 whatever LimitOuter is (the base would set it to
// bInSerializeRecursively && LimitOuter != NULL; the exe's own earlier store of "LimitOuter != NULL" is overwritten too).
FArchiveTypedObjectReferenceCollector::FArchiveTypedObjectReferenceCollector(TArray<UObject*>* InObjectArray, TArray<UClass*> InClassFilter,
	UObject* InOuter, UBOOL bInRequireDirectOuter, UBOOL bShouldIgnoreArchetypes, UBOOL bInSerializeRecursively, UBOOL bShouldIgnoreTransient)
	: TArchiveObjectReferenceCollector<UObject>(InObjectArray, InOuter, bInRequireDirectOuter, bShouldIgnoreArchetypes, FALSE, bShouldIgnoreTransient)
	, ClassFilter(InClassFilter)		// TArray copy, 0x1119E200
{
	bSerializeRecursively = TRUE;
}

// 0x1119EA10 (slot 6, +24)
FArchive& FArchiveTypedObjectReferenceCollector::operator<<(UObject*& Object)
{
	if (Object)
	{
		CollectObject(Object, 0);		// 0x1119BF70 (slice 01)
	}
	return *this;
}

// Retail class sizes (UClass::UClass InSize pushed by GetPrivateStaticClass; ctor addresses from Work/coverage/vtdiff_tools/retail_vt2.json)
static_assert( sizeof(UDummyClientsCommandlet) == 132, "UDummyClientsCommandlet: retail size 132 (ctor 0x111A61A0)" );
static_assert( sizeof(UHuxleyServerCommandlet) == 132, "UHuxleyServerCommandlet: retail size 132 (ctor 0x111A61B0)" );

// Layout checks against the retail exe (IDA HuxleyMMOGame_2010-06-21).
// FPrimitiveSceneProxy is the retail 3240 layout (ViewSpaceTranslation at +0x70, 144 bytes; engine Port3240_CheckLayout), so every
// proxy member below sits at the exe's own offset.
template<int Ours, int Exe> struct HxEngine02LayoutIs { static_assert(Ours == Exe, "layout differs from the exe"); };
template struct HxEngine02LayoutIs<sizeof(FTextSceneProxy), 208>;  // exe operator new(208) 0x1119DB70
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, Origin), 0x90>;  // ctor 0x1119D620
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, Size), 0xA4>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, Font), 0xA8>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, TextColor), 0xAC>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, Text), 0xB0>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, TextWidth), 0xBC>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FTextSceneProxy, bTranslucent), 0xC4>;
template struct HxEngine02LayoutIs<sizeof(FHuxleySpriteSceneProxy), 208>;  // exe: operator new(208) at 0x1119AFB0
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Origin), 0x90>;  // ctor 0x1119AB90 / 0x1119AFB0
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, SizeX), 0x9C>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, ReferenceSize), 0xA4>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Sprite), 0xA8>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Color), 0xAC>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, Coordinates), 0xBC>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxleySpriteSceneProxy, bTranslucent), 0xCC>;
template struct HxEngine02LayoutIs<sizeof(FHuxStatNotifyProviderFile3240), 24>;  // base ctor 0x10A18D50
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProviderFile3240, ProviderName), 4>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProviderFile3240, File), 16>;  // 0x1119F0C0
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProviderFile3240, AppendedName), 20>;  // 0x1119F0C0
template struct HxEngine02LayoutIs<sizeof(FHuxStatNotifyProvider_XML), 80>;  // 0x1119F230: operator new(80)
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProvider_XML, EnabledStats), 24>;  // 0x1119F0C0
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProvider_XML, EnabledGroups), 44>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProvider_XML, StatFPS), 64>;
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FHuxStatNotifyProvider_XML, LastFrameTime), 68>;
template struct HxEngine02LayoutIs<sizeof(TArchiveObjectReferenceCollector<UObject>), 144>;  // ctor 0x1119E940 writes up to +140
template struct HxEngine02LayoutIs<STRUCT_OFFSET(FArchiveTypedObjectReferenceCollector, ClassFilter), 144>;  // 0x1119E9C5: lea ecx,[esi+90h]
template struct HxEngine02LayoutIs<sizeof(FArchiveTypedObjectReferenceCollector), 156>;  // stack object in 0x111A2B50 spans 0x9C bytes
