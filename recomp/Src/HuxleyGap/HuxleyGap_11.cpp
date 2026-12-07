// HuxleyGap_11.cpp - unattributed functions idx 789-995 of decomp/huxleygap.tags.tsv (0x111DA270 .. 0x111DC8B0 + body).
// 207 functions. This is the block of tiny huxleyui.cpp-adjacent code the linker put in front of the event-wrapper /
// IMPLEMENT_CLASS block of huxleyui.cpp (no __FILE__ assert in any of them). 63 are hand-written below (UI widget virtual
// overrides, the IUIDataStoreSubscriber interface thunks, a handful of natives' bodies). The other ~144 are generated
// (slot-0/1 IMPLEMENT_CLASS stubs, `return this` stubs, script event wrappers, TArray::operator() instantiations,
// StaticConfigName strings) and are listed in HuxleyGap_11.NOTES.md only. 0x111DAFD0 is already defined in HuxleyUI_15.cpp.
//
// Offsets are the exe's. Where the header (recomp\Inc) has the member elsewhere the comment says so. Everything that needs a
// declaration the header does not have sits in #if RECOMP_PENDING_DECLS and is listed in HuxleyGap_11.decls.
#include "RecompEngine.h"
#include "CanvasScene.h"	// FCanvasScene (UHuxleyUIMeshWidget::MeshCanvasScene)
#include "HuxleyGameClasses.h"
#include "HuxleyMMOGameClasses.h"
#include "HuxleyNativeOnly.h"

#ifndef RECOMP_PENDING_DECLS
#define RECOMP_PENDING_DECLS 0
#endif
#ifndef RECOMP_ENGINE_3240
#define RECOMP_ENGINE_3240 0
#endif

/*-----------------------------------------------------------------------------
	Engine routines / globals called from here that the reference headers do not have in this form.
	All 0xADDR are exe addresses. __fastcall(ecx = this, edx unused, ...) stands in for __thiscall on a free declaration.
-----------------------------------------------------------------------------*/

// vtable slot `Offset` (byte offset, as the decompile shows it) of an object, for 3240 engine virtuals the reference has no declaration for.
#define HX_VSLOT(Obj, Offset)	((*(void***)(Obj))[(Offset) / 4])

// 0x10D5AE80: UUIComp_DrawStringEditbox::SetCaretPosition(NewCaretPosition, bExtendSelection)
extern UBOOL __fastcall HxEditComp_SetCaretPosition(UUIComp_DrawStringEditbox* Comp, void* Edx, INT NewCaretPosition, UBOOL bExtendSelection);

// 0x10D04B80 = UUIObject::GetDefaultDataStores, 0x10E8B570 = UUIString::GetResolvedDataStores (engine API, called directly below)

// 0x10D515B0: UUIComp_DrawImage::SetImage(USurface*)  (BarGraph background / bar images use the same call)
// Engine API used directly below: 0x10D52010 UUIComp_DrawString::AddDockingNode, 0x10D525D0 ::ResolveFacePosition, 0x10D57530 ::Render_String,
// 0x10CEC210 UUILabelButton::RefreshPosition, 0x10CFE120 UUILabel::RefreshSubscriberValue (interface thunk), 0x10CFDFE0 UUILabel::SetValue,
// 0x10D1AAC0 UUIScene::ResolveScenePositions, 0x10CF7070 UUIScreenObject::GetViewportSize.

// 0x10D0E4B0: UUIObject::Initialize / 0x10D0E9E0: UUILabel::Initialize (base of the overrides below)

// UUIInteraction base input handlers (the reference UInteraction signatures; 3240 addresses in the comments)
// 0x10C44E60 InputKey, 0x10C44FD0 InputAxis, 0x10C42E70 InputChar

// UIKEY alias at 0x123DC2F8 (the editbox "drag" alias: ProcessInputAxis extends the selection to the cursor while it is held). Name is a guess.
extern FName HxUIKey_EditBoxDrag;	// 0x123DC2F8

// FUIStyleReference.DefaultStyleTag is the first member (UUIComp_DrawString +0x148 in 3240)

/*-----------------------------------------------------------------------------
	UHuxleyUIBarGraph   (huxleyui.cpp)
	CurrentValue +0x49C, MaxValue +0x4A0, BarLeftGapX..BarBottomGapY +0x468..+0x474, BarType +0x478, BackGround component +0x44C
	(all agree with the header).
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA270  vtable +680 (slot 170) UUIObject::ResolveFacePosition(EUIWidgetFace). Base 0x10CEB910 (-> 0x10C398B0 = the face
// position resolver) then the bars are re-laid out: RefreshBarSections(CurrentValue, MaxValue) through vtable +732 (slot 183).
void UHuxleyUIBarGraph::ResolveFacePosition(EUIWidgetFace Face)
{
	UUIObject::ResolveFacePosition(Face);	// 0x10CEB910
	RefreshBarSections(CurrentValue, MaxValue);	// vtable +732
}
#endif

// 0x111DA2B0  vtable +748 (slot 187, name is a guess; declared by HuxleyUI_04.decls). QUIRK: __stdcall in the exe with `this` never used;
// returns the Bounds pointer in eax (the declared void return drops it). Bounds = {Left, Top, Right, Bottom}.
void UHuxleyUIBarGraph::GetBarExtents(const FLOAT* Bounds, FLOAT& OutWidth, FLOAT& OutHeight)
{
	OutWidth = (FLOAT)fabs(Bounds[2] - Bounds[0]);
	OutHeight = (FLOAT)fabs(Bounds[3] - Bounds[1]);
}

// 0x111DA300  vtable +704 (slot 176). Rejects anything <= -1.0 (so -1 clears nothing, not an "unset" marker).
UBOOL UHuxleyUIBarGraph::SetValue(FLOAT NewGraphValue)
{
	if (NewGraphValue <= -1.0f)
	{
		return FALSE;
	}
	CurrentValue = NewGraphValue;
	RefreshBarSections(NewGraphValue, MaxValue);	// vtable +732 (slot 183)
	return TRUE;
}

// 0x111DA350  vtable +708 (slot 177)
UBOOL UHuxleyUIBarGraph::SetMaxValue(FLOAT NewMaxGraphValue)
{
	if (NewMaxGraphValue <= -1.0f)
	{
		return FALSE;
	}
	MaxValue = NewMaxGraphValue;
	RefreshBarSections(CurrentValue, NewMaxGraphValue);
	return TRUE;
}

// 0x111DA3A0  vtable +712 (slot 178; corrected to virtual by HuxleyGame_08.decls). Result is undefined (eax) when there is no component.
void UHuxleyUIBarGraph::SetBackgroundImage(USurface* NewBackGroundImage)
{
	if (BackgroundImageComponent)
	{
		BackgroundImageComponent->SetImage(NewBackGroundImage);	// 0x10D515B0
	}
}

// 0x111DA3C0  vtable +720 (slot 180)
void UHuxleyUIBarGraph::SetBarGap(FLOAT NewBarLeftGapX, FLOAT NewBarRightGapX, FLOAT NewBarTopGapY, FLOAT NewBarBottomGapY)
{
	BarLeftGapX = NewBarLeftGapX;
	BarRightGapX = NewBarRightGapX;
	BarTopGapY = NewBarTopGapY;
	BarBottomGapY = NewBarBottomGapY;
}

// 0x111DA400  vtable +724 (slot 181)
void UHuxleyUIBarGraph::SetBarType(BYTE NewType)
{
	BarType = NewType;
}

/*-----------------------------------------------------------------------------
	UUIEventButton - IUIDataStorePublisher secondary vtable (interface at +0x46C; the exe's `this` is that subobject, hence
	ToolTipString at +0x38 and the markup string at +0x14). Shared by UHuxleyUIItemSlotButton and UHuxleyUILicenseButton.
	Slots: 3 = RefreshSubscriberValue, 4 = GetBoundDataStores, 6 = SaveSubscriberValue (0 = GetUObjectInterface, 1 = SetDataStoreBinding,
	2 = GetDataStoreBinding, 5 = ClearBoundDataStores).
-----------------------------------------------------------------------------*/

// 0x111DA410  interface slot 3. Pushes the tooltip markup (ToolTipDataSource.MarkupString, object +0x480) into the tooltip string
// through the string's vtable +280 (slot 70; name unknown, takes (const FString*, INT index)). Always TRUE.
UBOOL UUIEventButton::RefreshSubscriberValue(INT BindingIndex)
{
	if (ToolTipString)
	{
		((void (__thiscall*)(UUIString*, const FString*, INT))HX_VSLOT(ToolTipString, 280))(ToolTipString, &ToolTipDataSource.MarkupString, 0);
	}
	return TRUE;
}

// 0x111DA440  interface slot 4. (retn 4)
void UUIEventButton::GetBoundDataStores(TArray<UUIDataStore*>& out_BoundDataStores)
{
	UUIObject::GetDefaultDataStores(out_BoundDataStores);	// 0x10D04B80, ecx = esi - 0x46C
	if (ToolTipString)
	{
		ToolTipString->GetResolvedDataStores(out_BoundDataStores);	// 0x10E8B570
	}
}

// 0x111DA470  interface slot 6. Stub: __stdcall (a1, a2), returns 0 (an event button never publishes).
UBOOL UUIEventButton::SaveSubscriberValue(TArray<UUIDataStore*>& out_BoundDataStores, INT BindingIndex)
{
	return FALSE;
}

/*-----------------------------------------------------------------------------
	UHuxleyGameUISceneClient
-----------------------------------------------------------------------------*/

// 0x111DA480  vtable +428 (slot 107). DraggingObject +0x254, DragData +0x258, OldDragTarget +0x25C, bDragCursorSet +0x260 bit 0,
// DragCursorImage +0x264 (all agree with the header). Ignores a NULL widget and the widget that is already being dragged.
void UHuxleyGameUISceneClient::DoDragDrop(UUIObject* UIObject, UObject* Data)
{
	if (UIObject && UIObject != DraggingObject)
	{
		bDragCursorSet = FALSE;
		DraggingObject = UIObject;
		DragData = Data;
		OldDragTarget = NULL;
		DragCursorImage = NULL;
	}
}

// 0x111DA4C0  vtable +436 (slot 109). Tells the engine the render viewport changed: GCallbackEvent (0x1239AB88) vtable +8 with
// (callback id 41, UUISceneClient::RenderViewport at +0x4C, 0). The 3240 FCallbackEventDevice::Send overload order is not the reference's
// (the matching overload is Send(Type, FViewport*, UINT) there), so the slot is called raw.
void UHuxleyGameUISceneClient::NativeResetUISceneClientCanvasSize()
{
	// raw retail slot 2 (+8) = Send(Type, FViewport*, UINT); ours has that overload at slot 6 -> named call (41 = CALLBACK_ViewportResized)
	GCallbackEvent->Send(CALLBACK_ViewportResized, RenderViewport, 0);
}

/*-----------------------------------------------------------------------------
	UHuxleyUIEditBox   (UUIEditBox flags at +0x494, StringRenderComponent +0x480; the Huxley members are 0x1C later in the header)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA500  vtable +540 (slot 135 = ProcessInputAxis, by the UUIEventButton precedent). While the editbox's drag alias (0x123DC2F8,
// compared at EventParms+0x20 = InputAliasName) is delivered: put the caret under the cursor and extend the selection. Everything else
// goes to the engine UUIEditBox (0x10CEC380, which contains the very same caret code first).
UBOOL UHuxleyUIEditBox::ProcessInputAxis(const FSubscribedInputEventParameters& EventParms)
{
	if (EventParms.InputAliasName == HxUIKey_EditBoxDrag)
	{
		INT CaretIndex = CalculateCaretPositionFromCursorLocation(EventParms.PlayerIndex);	// vtable +704 (slot 176)
		if (CaretIndex != INDEX_NONE)
		{
			HxEditComp_SetCaretPosition(StringRenderComponent, NULL, CaretIndex, TRUE);	// 0x10D5AE80
		}
		return TRUE;
	}
	return UUIEditBox::ProcessInputAxis(EventParms);	// 0x10CEC380
}
#endif

// 0x111DA5C0  vtable +744 (slot 186). QUIRK: bSecret is ignored; the exe sets bit 0 of the UUIEditBox flag dword (+0x494 = bReadOnly in the
// 3240 layout) and then calls SetValue(strValue, 0, FALSE) (0x10CEC5F0).
void UHuxleyUIEditBox::InitialValue(const FString& strValue, UBOOL bSecret)
{
	bReadOnly = TRUE;
	SetValue(strValue, 0, FALSE);
}

// 0x111DA5E0  vtable +752 (slot 188). Moves the caret of the string component (no selection extension).
void UHuxleyUIEditBox::SetCaretPosition(INT pos)
{
	if (StringRenderComponent)
	{
		HxEditComp_SetCaretPosition(StringRenderComponent, NULL, pos, TRUE);	// 0x10D5AE80 with the second argument 1
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIDynamicFieldProvider / UHuxleyControlSettingsDataProvider
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA620  vtable +368 (slot 92, shared with UHuxleyControlSettingsDataProvider). __stdcall tail jump with all five stack arguments to
// the engine's UUIDynamicFieldProvider::AddField (0x10D2EF70: adds a 60-byte field record to the runtime or the persistent array).
UBOOL UHuxleyUIDynamicFieldProvider::AddField(FName FieldName, BYTE FieldType, UBOOL bPersistent, INT* out_InsertPosition)
{
	return UUIDynamicFieldProvider::AddField(FieldName, FieldType, bPersistent, out_InsertPosition);	// 0x10D2EF70
}
#endif

// 0x111DA670  vtable +384 (slot 96). Owner is at +0xA0 (agrees with the header). Re-reads the settings through slot 91.
void UHuxleyControlSettingsDataProvider::OnRegister(ULocalPlayer* Player)
{
	Owner = Player;
	InitializeRuntimeFields();	// vtable +364 (slot 91)
}

// 0x111DA690  vtable +388 (slot 97)
void UHuxleyControlSettingsDataProvider::OnCommit()
{
	InitializeRuntimeFields();	// vtable +364 (slot 91)
}

/*-----------------------------------------------------------------------------
	UHuxleyUIComboBox   (StringRenderComponent +0x518 agrees with the header)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA710  vtable +676 (slot 169 = UUIObject::AddDockingNode). The component's own docking logic wins when there is one.
UBOOL UHuxleyUIComboBox::AddDockingNode(TArray<FUIDockingNode>& DockingStack, EUIWidgetFace Face)
{
	if (StringRenderComponent)
	{
		return StringRenderComponent->AddDockingNode(DockingStack, Face);	// 0x10D52010
	}
	return UUIObject::AddDockingNode(DockingStack, Face);	// 0x10CF8B60
}

// 0x111DA730  vtable +680 (slot 170 = UUIObject::ResolveFacePosition)
void UHuxleyUIComboBox::ResolveFacePosition(EUIWidgetFace Face)
{
	UUIObject::ResolveFacePosition(Face);	// 0x10CEB910
	if (StringRenderComponent)
	{
		StringRenderComponent->ResolveFacePosition(Face);	// 0x10D525D0
	}
}

// 0x111DA760  vtable +632 (slot 158 = Render_Widget)
void UHuxleyUIComboBox::Render_Widget(FCanvas* Canvas)
{
	UUIButton::Render_Widget(Canvas);	// 0x10CF1C90
	if (StringRenderComponent)
	{
		StringRenderComponent->Render_String(Canvas);	// 0x10D57530
	}
}

// 0x111DA790  vtable +488 (slot 122 = RefreshPosition)
void UHuxleyUIComboBox::RefreshPosition()
{
	UUIObject::RefreshPosition();	// 0x10CEA8D0
	RefreshFormatting();	// vtable +492
}

// 0x111DA7B0  vtable +492 (slot 123 = RefreshFormatting). The component's vtable +308 (slot 77) takes four arguments (0, 1, 0, 0) in
// 3240 (the reference ReapplyFormatting has two); name unknown.
void UHuxleyUIComboBox::RefreshFormatting()
{
	if (StringRenderComponent)
	{
		StringRenderComponent->ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);	// retail slot 77 (+308) = ReapplyFormatting (ours: slot 76) -> named
	}
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUICommButton
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA8B0  vtable +488 (slot 122 = RefreshPosition). Super (0x10CEC210) already ends in RefreshFormatting; the override calls it once more.
void UHuxleyUICommButton::RefreshPosition()
{
	UUILabelButton::RefreshPosition();	// 0x10CEC210
	RefreshFormatting();	// vtable +492
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIMeshWidget   (member offsets all agree with the header: MeshCanvasScene +0x44C, MeshViewport +0x450, flags +0x460,
	MeshRotation +0x47C, MeshTranslation +0x488, OriginalMeshTranslation +0x494, ViewportFov +0x4BC, ViewportOffset +0x4C0, ViewportScale +0x4C8)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DA900  vtable +512 (slot 128 = InitializePrimitives(FCanvasScene*)). Builds the widget's own canvas scene and mesh components,
// then lets the base initialise the children (0x10CF0070: calls InitializePrimitives on each child).
void UHuxleyUIMeshWidget::InitializePrimitives(FCanvasScene* CanvasScene)
{
	CreateMeshCanvasScene();	// vtable +772 (slot 193)
	SetupMeshComponents(MeshCanvasScene);	// vtable +764 (slot 191)
	UUIObject::InitializePrimitives(CanvasScene);	// 0x10CF0070
}

// 0x111DA930  vtable +524 (slot 131). Name judged by the neighbouring UHuxleyUIReferenceFrame override (HuxleyUI_15.decls calls the slot
// StopAllUIAnimations); what this override does is tear the widget's 3D state down: ClearSkeletalMeshComponents (+704), ReleaseCanvasScene
// (+780), ReleaseMeshViewport (+776). Called in that order.
void UHuxleyUIMeshWidget::StopAllUIAnimations()
{
	ClearSkeletalMeshComponents();	// vtable +704
	ReleaseCanvasScene();	// vtable +780
	ReleaseMeshViewport();	// vtable +776
}

// 0x111DAA10  vtable +776 (slot 194, new; name is a guess). Hands the viewport back to the client (GEngine +0x29C = UEngine::Client, its
// vtable +0x128 takes the viewport) and clears the pointer.
void UHuxleyUIMeshWidget::ReleaseMeshViewport()
{
	if (MeshViewport)
	{
		GEngine->Client->CloseViewport(MeshViewport);		// exe: UEngine +0x29C = Client, vtable +0x128 (named: our UClient vtable differs)
		MeshViewport = NULL;
	}
}

// 0x111DAA80  vtable +680 (slot 170 = ResolveFacePosition). Base 0x10CEB910, then bSetupComponents (bit 0 at +0x460) is set.
void UHuxleyUIMeshWidget::ResolveFacePosition(EUIWidgetFace Face)
{
	UUIObject::ResolveFacePosition(Face);	// 0x10CEB910
	bSetupComponents = TRUE;
}
#endif

// 0x111DA960  vtable +772 (slot 193, new; declared by HuxleyUI_05.decls). Creates the canvas scene once. QUIRK: the 3240 FCanvasScene is
// 0x38 bytes (the reference one is 0x30): two extra dwords at +0x30 / +0x34 are set to 0 / 1 here (names unknown). Malloc(56, 8) is
// NULL-checked by the exe, then the constructor 0x10FBD010 runs, then SetFOV(ViewportFov) (0x10FBCE20). The two dwords are the engine's
// FCanvasScene::bScaleScreenCoords / bFixedView (read by CalcSceneView 0x10FBD390).
void UHuxleyUIMeshWidget::CreateMeshCanvasScene()
{
	if (MeshCanvasScene == NULL)
	{
		FCanvasScene* Scene = new FCanvasScene();	// 64BIT: size 0x38
		MeshCanvasScene = Scene;
		Scene->SetFOV(ViewportFov);	// 0x10FBCE20
		Scene->bScaleScreenCoords = FALSE;	// exe ((DWORD*)Scene)[12] = 0 (+0x30)
		Scene->bFixedView = TRUE;			// exe ((DWORD*)Scene)[13] = 1 (+0x34)
	}
}

// 0x111DAA40  vtable +752 (slot 188)
void UHuxleyUIMeshWidget::SetViewportOffset(FLOAT InViewportOffsetX, FLOAT InViewportOffsetY)
{
	ViewportOffsetX = InViewportOffsetX;
	ViewportOffsetY = InViewportOffsetY;
}

// 0x111DAA60  vtable +756 (slot 189)
void UHuxleyUIMeshWidget::SetViewportScale(FLOAT InViewportScaleX, FLOAT InViewportScaleY)
{
	ViewportScaleX = InViewportScaleX;
	ViewportScaleY = InViewportScaleY;
}

// 0x111DAAA0  vtable +732 (slot 183)
void UHuxleyUIMeshWidget::SetMeshRotation(FRotator NewMeshRotation)
{
	MeshRotation = NewMeshRotation;
}

// 0x111DAAD0  vtable +736 (slot 184). Sets the working translation and the remembered original one.
void UHuxleyUIMeshWidget::SetMeshTranslation(FVector NewMeshTranslation)
{
	MeshTranslation = NewMeshTranslation;
	OriginalMeshTranslation = NewMeshTranslation;
}

// 0x111DAB10  vtable +760 (slot 190)
void UHuxleyUIMeshWidget::SetFOV(FLOAT FOV)
{
	ViewportFov = FOV;
	if (MeshCanvasScene)
	{
		((FCanvasScene*)MeshCanvasScene)->SetFOV(FOV);	// 0x10FBCE20
	}
}

/*-----------------------------------------------------------------------------
	UHuxleyUIRandomAnimMeshWidget
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DAF90  vtable +680 (slot 170 = ResolveFacePosition). QUIRK: calls UUIObject's resolver (0x10CEB910), not UHuxleyUIMeshWidget's,
// and restores bit 0 of the flag dword (bSetupComponents) afterwards - i.e. it is the mesh widget's override minus the flag change.
void UHuxleyUIRandomAnimMeshWidget::ResolveFacePosition(EUIWidgetFace Face)
{
	const UBOOL bSavedSetup = bSetupComponents;
	UUIObject::ResolveFacePosition(Face);	// 0x10CEB910
	bSetupComponents = bSavedSetup;
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUILabel   (interface at +0x44C: markup string +0x14 = object +0x460, StringRenderComponent +0x38 = object +0x484)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DAB50  vtable +704 (slot 176, UUILabel::SetValue(const FString&); the header's non-virtual declaration needs the virtual form).
// Base 0x10CFDFE0, then the scene that owns the string component is re-resolved (component vtable +384 = GetScene, 0x10D1AAC0).
void UHuxleyUILabel::SetValue(const FString& NewText)
{
	UUILabel::SetValue(NewText);	// 0x10CFDFE0
	if (StringRenderComponent)
	{
		// NOTE: the retail call (vtable +384, slot 96) is on the LABEL (this), not on the component: UUIScreenObject::GetScene().
		// The old raw call was on StringRenderComponent, whose vtable has only 89 slots in retail (96 is past its end).
		UUIScene* Scene = GetScene();
		if (Scene)
		{
			Scene->ResolveScenePositions();	// 0x10D1AAC0
		}
	}
}

// 0x111DAB90  IUIDataStoreSubscriber secondary vtable (??_7UHuxleyUILabel@@6B@_0) slot 3 = RefreshSubscriberValue. Pushes the bound markup
// string through SetValue (vtable +704), reformats the string, then runs the engine's own thunk (0x10CFE120, on the interface pointer).
UBOOL UHuxleyUILabel::RefreshSubscriberValue(INT BindingIndex)
{
	SetValue(DataSource.MarkupString);	// vtable +704, argument = interface +0x14
	StringRenderComponent->ReapplyFormatting(FALSE, TRUE, FALSE, FALSE);	// retail slot 77 (+308) = ReapplyFormatting (ours: slot 76) -> named	// no NULL check
	return UUILabel::RefreshSubscriberValue(BindingIndex);	// 0x10CFE120
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIResourceDataProvider / UHuxleyUIDataProvider_MenuOption  (bRemoveOnPC = bit 2 of the dword at +0x70)
-----------------------------------------------------------------------------*/

// 0x111DABE0  vtable +316 (slot 79; declared virtual by HuxleyGame_08.decls)
UBOOL UHuxleyUIResourceDataProvider::IsFiltered()
{
	return bRemoveOnPC;
}

// 0x111DAC10  vtable +316 (slot 79 override). QUIRK: the exe first calls 0x10CE9D00 and throws the result away (GetCursorSource-style
// lookup of GEngine's game viewport object), then returns the same flag.
UBOOL UHuxleyUIDataProvider_MenuOption::IsFiltered()
{
	// 0x10CE9D00 (GetCursorSource lookup, result unused) has no side effects and is not called.
	return bRemoveOnPC;
}

/*-----------------------------------------------------------------------------
	UHuxleyProfileSettings
-----------------------------------------------------------------------------*/

// 0x111DAC60  vtable +380 (slot 95). Returns the engine's HSV -> linear conversion for the three bytes (hidden return pointer + three dwords,
// retn 0x10).
FLinearColor UHuxleyProfileSettings::ConvertHSVColor(BYTE H, BYTE S, BYTE V)
{
	return FLinearColor::FGetHSV(H, S, V);	// 0x10A1E7A0
}

/*-----------------------------------------------------------------------------
	UHuxleyUIRangeAnimation
-----------------------------------------------------------------------------*/

// 0x111DACA0  native body of execGetCurrentTime (non-virtual, `this` unused). World time in seconds, 0.0 without a world.
FLOAT UHuxleyUIRangeAnimation::GetCurrentTime()
{
	if (GWorld)
	{
		return GWorld->GetTimeSeconds();	// 0x10AD2FD0
	}
	return 0.0f;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIIndexImage / UHuxleyUIColorPanel / UHuxleyUIHueSlider / UHuxleyBattleInfoPanel / UHuxleyUINumericLabel :: Initialize
	(UUIScreenObject::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner), vtable +436 = slot 109)
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DADB0  shared with UHuxleyUIArrayImage and UHuxleyUIBattleFieldLink. QUIRK: the widget's own setup (vtable +708 = InitializeImage)
// runs BEFORE the base Initialize (0x10D0E4B0).
void UHuxleyUIIndexImage::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	InitializeImage();	// vtable +708
	UUIObject::Initialize(inOwnerScene, inOwner);	// 0x10D0E4B0
}

// 0x111DB0A0  same shape: InitializeChildWidgets() (vtable +704) first, then the base.
void UHuxleyUIColorPanel::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	InitializeChildWidgets();	// vtable +704
	UUIObject::Initialize(inOwnerScene, inOwner);	// 0x10D0E4B0
}

// 0x111DB0F0  InitializeSliderWidget() (vtable +712) first, then the base.
void UHuxleyUIHueSlider::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	InitializeSliderWidget();	// vtable +712
	UUIObject::Initialize(inOwnerScene, inOwner);	// 0x10D0E4B0
}

// 0x111DB050  InitializeChildWidgets(inOwnerScene, inOwner) (vtable +720; the second parameter is an unused INT in HuxleyUI_15) first,
// then the base. The same two arguments are handed to both.
void UHuxleyBattleInfoPanel::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	InitializeChildWidgets(inOwnerScene, (INT)inOwner);	// vtable +720  64BIT: pointer passed as INT
	UUIObject::Initialize(inOwnerScene, inOwner);	// 0x10D0E4B0
}

// 0x111DB230  base UUILabel::Initialize (0x10D0E9E0), then LastRenderTime (+0x4A0, agrees) = world time. GWorld is not NULL-checked.
void UHuxleyUINumericLabel::Initialize(UUIScene* inOwnerScene, UUIObject* inOwner)
{
	UUILabel::Initialize(inOwnerScene, inOwner);	// 0x10D0E9E0
	LastRenderTime = GWorld->GetTimeSeconds();	// 0x10AD2FD0
}
#endif

/*-----------------------------------------------------------------------------
	UHuxleyUIScene_MessageBox / UHuxleyUIInteraction / UHuxleyUIHueSlider / UHuxleyUIEditBox_Chat / IsEditor panels
-----------------------------------------------------------------------------*/

#if RECOMP_PENDING_DECLS
// 0x111DADF0  vtable +508 (slot 127 = UUIScreenObject::PreRenderCallback; the reference order puts it right after
// InvalidatePositionDependencies (+504) and InitializePrimitives follows at +512). The base (0x10CF0B00) re-checks the viewport size.
// With bRepositionMessageToCenter (+0x23C bit 0, agrees) set in a game the BackPanel (+0x240) is centred in the viewport:
// the new Left/Top come from (viewport size - BackPanel's right/bottom edge) / 2, both in type-3 units (viewport pixels), and are
// applied with SetPosition(value, Face, 1, 0). QUIRK: 0.5 is the double constant 0x11CC8880 and the right/bottom reads use the
// face numbers 2 and 3.
void UHuxleyUIScene_MessageBox::PreRenderCallback()
{
	UHuxleyUIScene::PreRenderCallback();	// 0x10CF0B00
	if (GIsGame && bRepositionMessageToCenter && BackPanel)
	{
		FVector2D ViewportSize;
		GetViewportSize(ViewportSize);	// 0x10CF7070 (result unchecked)

		typedef FLOAT (__thiscall* FHxGetPosition)(void*, INT Face, INT OutputType, INT bZeroOrigin, INT bIgnoreDockPadding);
		const FLOAT Bottom = ((FHxGetPosition)HX_VSLOT(BackPanel, 364))(BackPanel, 3, 3, 0, 0);	// vtable +364
		const FLOAT Right = ((FHxGetPosition)HX_VSLOT(BackPanel, 364))(BackPanel, 2, 3, 0, 0);
		const FLOAT NewTop = (FLOAT)((ViewportSize.Y - Bottom) * 0.5);
		const FLOAT NewLeft = (FLOAT)(0.5 * (ViewportSize.X - Right));
		BackPanel->SetPosition(NewLeft, (BYTE)0, (BYTE)1, FALSE);	// 0x10D02C30, Face 0 = Left, input type 1
		BackPanel->SetPosition(NewTop, (BYTE)1, (BYTE)1, FALSE);	// Face 1 = Top
	}
}
#endif

// 0x111DAED0  native body of execShouldProcessUIInput (non-virtual). QUIRK: reads +0x150, the header puts BlockUIInputSemaphore at
// +0x14C (HuxleyGame_08.NOTES item 4); the raw exe offset is used for all four readers below.
#define HX_INTERACTION_BLOCK_SEMAPHORE(Interaction)	(*(INT*)((BYTE*)(Interaction) + 0x150))

UBOOL UHuxleyUIInteraction::ShouldProcessUIInput() const
{
	return HX_INTERACTION_BLOCK_SEMAPHORE(this) == 0;
}

#if RECOMP_PENDING_DECLS
// 0x111DAEE0  vtable +284 (slot 71 = UInteraction::InputKey). While the input block semaphore is held the key is reported as handled.
UBOOL UHuxleyUIInteraction::InputKey(INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad)
{
	if (HX_INTERACTION_BLOCK_SEMAPHORE(this))
	{
		return TRUE;
	}
	return UUIInteraction::InputKey(ControllerId, Key, Event, AmountDepressed, bGamepad);	// 0x10C44E60
}

// 0x111DAF20  vtable +288 (slot 72 = UInteraction::InputAxis)
UBOOL UHuxleyUIInteraction::InputAxis(INT ControllerId, FName Key, FLOAT Delta, FLOAT DeltaTime, UBOOL bGamepad)
{
	if (HX_INTERACTION_BLOCK_SEMAPHORE(this))
	{
		return TRUE;
	}
	return UUIInteraction::InputAxis(ControllerId, Key, Delta, DeltaTime, bGamepad);	// 0x10C44FD0
}

// 0x111DAF60  vtable +292 (slot 73 = UInteraction::InputChar)
UBOOL UHuxleyUIInteraction::InputChar(INT ControllerId, TCHAR Character)
{
	if (HX_INTERACTION_BLOCK_SEMAPHORE(this))
	{
		return TRUE;
	}
	return UUIInteraction::InputChar(ControllerId, Character);	// 0x10C42E70
}
#endif

// 0x111DAFC0 / 0x111DB1F0 / 0x111DB210  vtable +708 (slot 177) of UHuxleyBattleInfoPanel / UHuxleyBattleFieldInfoPanel / UHuxleyBattleAxisPanel
UBOOL UHuxleyBattleInfoPanel::IsEditor()
{
	return GIsEditor;
}

UBOOL UHuxleyBattleFieldInfoPanel::IsEditor()
{
	return GIsEditor;
}

UBOOL UHuxleyBattleAxisPanel::IsEditor()
{
	return GIsEditor;
}

// 0x111DB120  vtable +704 (slot 176, new; header name GetHue). The slider's value as a percentage (0..1) scaled to a byte; 0 without a slider.
BYTE UHuxleyUIHueSlider::GetHue()
{
	if (HueSlider)
	{
		return (BYTE)(INT)(HueSlider->GetValue(TRUE) * 255.0);	// 0x10CECB70
	}
	return 0;
}

// 0x111DB180  vtable +768 (slot 192)
void UHuxleyUIEditBox_Chat::SubmitText()
{
	NotifySubmitText(INDEX_NONE);	// vtable +724
}

// 0x111DB190  vtable +776 (slot 194). The string style tag lives at UUIComp_DrawString +0x148 (FUIStyleReference.DefaultStyleTag, 8 bytes)
// in the 3240 layout; the exe does not NULL-check the component beyond the +0x480 pointer test.
void UHuxleyUIEditBox_Chat::SetStringStyle(FName NewStyleTag)
{
	if (StringRenderComponent)
	{
		StringRenderComponent->StringStyle.DefaultStyleTag = NewStyleTag;
	}
}
