/*=============================================================================
	Port3240_HuxleyUIAnimationEditor.cpp: Huxley's "UIAnimation Editor" (exe source file HuxleyUIAnimationEditor.cpp, assert
	line numbers 21..1000), reconstructed from the Huxley 3240 executable (HuxleyMMOGame.exe). Not part of the 2007 reference.

	The editor edits the HuxleyUIAnimData variable of a HuxleyUIAction_Animation Kismet action (a Matinee-like timeline for
	UI widgets: one row per HuxleyUIAnimTrack, keys as small markers, a play head and a draggable animation end marker).
	It is opened through UUnrealEdEngine::CreateUIAnimationEditor (exe slot 217, 0x114911E0 -> constructor 0x1160E660).

	Retail classes (the exe has no RTTI names for them; the names below are ours) and addresses:
	  WxHuxleyUIAnimationEditor          wxFrame + FDockingParent, 484 bytes, constructor 0x1160E660, destructor 0x1160C090
	  FHuxleyUIAniEdViewportClient       FEditorLevelViewportClient + 28 bytes (744), constructor 0x1160A2A0
	  WxHuxleyUIAniEdVCHolder            wxWindow holding the viewport (336 bytes), constructor 0x1160A9B0
	  WxHuxleyUIAniEdToolBar             wxToolBar with 14 bitmaps (592 bytes), constructor 0x1160CA60
	  WxHuxleyUIAniEdTrackMenu           "Add new track" popup (116 bytes), constructor 0x1160BD60
	  WxHuxleyUIAniEdDeleteTrackMenu     "Delete track" popup, constructor 0x1160BFA0 (the exe never creates it)

	PORT3240 notes (retail behaviours kept on purpose):
	  - the exe parents the viewport holder to the editor frame, not to the splitter that manages it (0x1160E8D4);
	  - the property window is created but never gets an object (the exe never calls SetObject);
	  - the exe's retail docking code is the old wxLayoutManager one; this tree's FDockingParent is the wxAUI version, so
	    AddDockingWindow/LoadDockingLayout stand in for the exe's wxPane / SetLayout / wxLayoutManager calls (0x1160E9C1-0x1160EA6A);
	  - deleting a track does not remove its track instance (0x1160ADB0), deleting several keys removes them in index order.
=============================================================================*/

#include "UnrealEd.h"
#include "EngineSequenceClasses.h"
#include "EngineUISequenceClasses.h"
#include "Properties.h"

#if GAMENAME == HUXLEYGAME

/*-----------------------------------------------------------------------------
	Constants (menu / toolbar / splitter ids as the exe uses them, 0x1160BD60 ... 0x1160CA60; they are not the numbers of this tree's IDM_INTERP_* ids, only used inside this frame).
-----------------------------------------------------------------------------*/

enum
{
	ID_UIANI_NEW_TRACK_START	= 11586,		// first "add track" menu id (0x1160BF18: 11586 + class index)
	ID_UIANI_NEW_TRACK_END		= 11686,
	ID_UIANI_ADDKEY				= 11687,
	ID_UIANI_PLAY				= 11688,
	ID_UIANI_PLAYLOOPSECTION	= 11689,
	ID_UIANI_STOP				= 11690,
	ID_UIANI_TRACK_DELETE		= 11697,
	ID_UIANI_EDIT_UNDO			= 11765,
	ID_UIANI_EDIT_REDO			= 11766,
	ID_UIANI_TOGGLE_SNAP		= 11775,
	ID_UIANI_SNAPCOMBO			= 11776,
	ID_UIANI_SPLITTER			= 11800,
	ID_UIANI_VIEW_FITSEQUENCE	= 11801,
	ID_UIANI_VIEW_FITLOOP		= 11802
};


/** Width of the track name column and height of a track row in pixels (the exe uses the literals 200 and 30). */
#define UIANI_LABELWIDTH	200
#define UIANI_TRACKHEIGHT	30
/** Height of the time ruler at the bottom of the viewport (literal 50). */
#define UIANI_RULERHEIGHT	50

/** FColor tables at exe 0x1237C668..0x1237C690 (stored B,G,R,A in the exe). */
static const FColor GUIAniColorTrackBack		( 162, 162, 162 );		// 0x1237C668 track name column / animation range
static const FColor GUIAniColorBackground		(  80,  80,  80 );		// 0x1237C66C viewport clear colour
static const FColor GUIAniColorGridLine			( 125, 125, 125 );		// 0x1237C670 vertical grid lines
static const FColor GUIAniColorBlack			(   0,   0,   0 );		// 0x1237C674 ruler line
static const FColor GUIAniColorRulerText		( 200, 200, 200 );		// 0x1237C678 ruler labels
static const FColor GUIAniColorPlayHead			( 255, 255, 128 );		// 0x1237C67C play head
static const FColor GUIAniColorKey				( 255, 125, 125 );		// 0x1237C680 key marker
static const FColor GUIAniColorKeySelected		( 255, 255, 125 );		// 0x1237C684 selected key marker
static const FColor GUIAniColorTrackSelected	( 255, 128, 128 );		// 0x1237C688 selected track name background
static const FColor GUIAniColorWhite			( 255, 255, 255 );		// 0x1237C68C track name text
static const FColor GUIAniColorEndMarker		( 125, 125, 255 );		// 0x1237C690 animation end marker

/** Snap sizes of the toolbar combo (exe 0x1210BC00 floats, 0x1210BC10 ints). */
static const FLOAT GUIAniSnapSizes[4]	= { 0.01f, 0.05f, 0.1f, 0.5f };
static const INT GUIAniFPSSnapSizes[5]	= { 15, 24, 30, 45, 60 };

class WxHuxleyUIAnimationEditor;

/*-----------------------------------------------------------------------------
	FHuxleyUIAniEdViewportClient (exe vtable 0x1210D548: Draw 0x1160DE70, MouseMove 0x1160A3E0, GetCursor 0x11609E60,
	Tick 0x1160A3C0, InputKey 0x1160DF00, InputAxis 0x11609E50).
-----------------------------------------------------------------------------*/

class FHuxleyUIAniEdViewportClient : public FEditorLevelViewportClient
{
public:
	/** exe +716: the editor (asserted "NULL != UIAniEd", line 21) */
	WxHuxleyUIAnimationEditor*	UIAniEd;
	/** exe +720: pixels per second of animation time (100) */
	INT		PixelsPerSec;
	/** exe +724: seconds between two ruler labels / grid lines (0.5) */
	FLOAT	GridStep;
	/** exe +728: horizontal scroll in pixels */
	INT		ScrollX;
	/** exe +732 / +736: last mouse position (updated by MouseMove, the click tests use it) */
	INT		LastMouseX, LastMouseY;
	/** exe +740: 0 none, 1 scrubbing the play head, 2 panning, 3 dragging the animation end marker */
	INT		DragMode;

	FHuxleyUIAniEdViewportClient( WxHuxleyUIAnimationEditor* InUIAniEd );

	/** The three rectangles of the viewport (exe 0x11609D90, 0x11609DD0, 0x11609E10) */
	wxRect GetTrackListRect() const;
	wxRect GetKeyAreaRect() const;
	wxRect GetTimelineRect() const;

	void DrawGridLines( FViewport* Viewport, FCanvas* Canvas );		// 0x1160A570
	void DrawRulerText( FViewport* Viewport, FCanvas* Canvas );		// 0x1160C840
	void DrawPlayHead( FViewport* Viewport, FCanvas* Canvas );		// 0x1160A8E0
	void DrawEndMarker( FViewport* Viewport, FCanvas* Canvas );		// 0x1160A700
	void DrawTrackKeys( FViewport* Viewport, FCanvas* Canvas, UHuxleyUIAnimTrack* Track );						// 0x1160B650
	void DrawTrack( FViewport* Viewport, FCanvas* Canvas, UHuxleyUIAnimTrack* Track, UBOOL bSelected );		// 0x1160B8C0
	void DrawTrackList( FViewport* Viewport, FCanvas* Canvas );		// 0x1160BA40

	virtual void Draw( FViewport* Viewport, FCanvas* Canvas );
	virtual UBOOL InputKey( FViewport* Viewport, INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed = 1.f, UBOOL bGamepad = FALSE );
	virtual UBOOL InputAxis( FViewport* Viewport, INT ControllerId, FName Key, FLOAT Delta, FLOAT DeltaTime, UBOOL bGamepad = FALSE );
	virtual void MouseMove( FViewport* Viewport, INT X, INT Y );
	virtual EMouseCursor GetCursor( FViewport* Viewport, INT X, INT Y );
	virtual void Tick( FLOAT DeltaSeconds );
};

/*-----------------------------------------------------------------------------
	WxHuxleyUIAniEdVCHolder (constructor 0x1160A9B0, destructor 0x1160ABC0, DestroyViewport 0x11609EE0, OnSize 0x11609F40,
	event table 0x1237C694).
-----------------------------------------------------------------------------*/

class WxHuxleyUIAniEdVCHolder : public wxWindow
{
public:
	/** exe +332 */
	FHuxleyUIAniEdViewportClient* UIAniEdVC;

	WxHuxleyUIAniEdVCHolder( wxWindow* InParent, wxWindowID InID, WxHuxleyUIAnimationEditor* InUIAniEd );
	virtual ~WxHuxleyUIAniEdVCHolder();

	/** exe 0x11609EE0 */
	void DestroyViewport();
	/** exe 0x11609F40 */
	void OnSize( wxSizeEvent& In );

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	Popup menus.
-----------------------------------------------------------------------------*/

/** exe constructor 0x1160BD60 (vtable 0x1210D5C8, 116 bytes): one "Add New <track class>" item per track class. */
class WxHuxleyUIAniEdTrackMenu : public wxMenu
{
public:
	WxHuxleyUIAniEdTrackMenu( WxHuxleyUIAnimationEditor* InUIAniEd );
};

/** exe constructor 0x1160BFA0 (vtable 0x1210D658): a single "Delete Track" item. The exe never creates this menu. */
class WxHuxleyUIAniEdDeleteTrackMenu : public wxMenu
{
public:
	WxHuxleyUIAniEdDeleteTrackMenu( WxHuxleyUIAnimationEditor* InUIAniEd );
};

/*-----------------------------------------------------------------------------
	WxHuxleyUIAniEdToolBar (constructor 0x1160CA60, destructor 0x1160AC20).
-----------------------------------------------------------------------------*/

class WxHuxleyUIAniEdToolBar : public wxToolBar
{
public:
	/** exe +420...+576: the exe has 14 bitmaps but only loads the first 9 (the other 5 are the unused speed buttons of the Matinee toolbar). */
	WxMaskedBitmap AddB, PlayB, LoopSectionB, StopB, UndoB, RedoB, SnapB, FitSequenceB, FitLoopB;
	WxMaskedBitmap UnusedB[5];
	/** exe +588 */
	wxComboBox* SnapCombo;

	WxHuxleyUIAniEdToolBar( wxWindow* InParent, wxWindowID InID );
};

/*-----------------------------------------------------------------------------
	WxHuxleyUIAnimationEditor.
-----------------------------------------------------------------------------*/

class WxHuxleyUIAnimationEditor : public wxFrame, public FDockingParent
{
public:
	/** exe +424: the action being edited */
	UHuxleyUIAction_Animation*			ActAni;
	/** exe +428: the non abstract HuxleyUIAnimTrack classes (0x1160E530) */
	TArray<UClass*>						TrackClasses;
	/** exe +440: row of the selected track, -1 for none */
	INT									SelectedTrackIndex;
	/** exe +444: selected key indices of the selected track */
	TArray<INT>							SelectedKeys;
	/** exe +456: one track instance per track of the animation data (same order) */
	TArray<UHuxleyUIAnimTrackInst*>		TrackInsts;
	/** exe +468 */
	WxHuxleyUIAniEdVCHolder*			TrackWindow;
	/** exe +472 */
	WxPropertyWindow*					PropertyWindow;
	/** exe +476 */
	wxSplitterWindow*					SplitterWnd;
	/** exe +480: whether the running playback loops (0x1160AEC0 sets it; the exe's constructor leaves it uninitialised) */
	INT									bLoopPlay;

	WxHuxleyUIAnimationEditor( wxWindow* InParent, wxWindowID InID, UHuxleyUIAction_Animation* InActAni );
	virtual ~WxHuxleyUIAnimationEditor();

	// FDockingParent interface (0x1160A120, 0x1160A130)
	virtual const TCHAR* GetDockingParentName() const;
	virtual const INT GetDockingParentVersion() const;

	/** @return the animation data of the action, asserted like the exe does at each call site */
	UHuxleyUIAnimData* GetAnimData() const;

	void Tick( FLOAT DeltaSeconds );							// 0x11609FF0
	void SetPosition( FLOAT NewPosition );						// 0x1160A0D0
	void Play( UBOOL bLoop );									// 0x1160AEC0
	void Stop();												// 0x1160AF70
	void SaveTrackInsts();										// 0x1160B010
	void RestoreTrackInsts();									// 0x1160B180
	wxMenu* CreateTrackMenu( FViewport* Viewport, void* HitProxy );	// 0x1160C180
	void SelectKey( INT KeyIndex, UBOOL bAddToSelection );		// 0x1160C210
	void SelectTrack( INT TrackIndex );							// 0x1160C2A0
	void DeleteSelectedKeys();									// 0x1160DCC0
	void InitTrackClasses();									// 0x1160E530
	/** Invalidates the viewport (exe 0x10B0D470 on the viewport) */
	void InvalidateViewport();

	// wx events
	void OnSize( wxSizeEvent& In );								// 0x11609FE0
	void OnClose( wxCloseEvent& In );							// 0x1160B410
	void OnPlay( wxCommandEvent& In );							// 0x1160B4F0 (ids 11688 and 11689)
	void OnStop( wxCommandEvent& In );							// 0x1160B520
	void OnAddKey( wxCommandEvent& In );						// 0x1160E640 -> 0x1160DAE0
	void OnAddTrack( wxCommandEvent& In );						// 0x1160D6F0
	void OnDeleteTrack( wxCommandEvent& In );					// 0x1160ADB0

	DECLARE_EVENT_TABLE()
};

/*-----------------------------------------------------------------------------
	FHuxleyUIAniEdViewportClient implementation.
-----------------------------------------------------------------------------*/

/** exe 0x1160A2A0 */
FHuxleyUIAniEdViewportClient::FHuxleyUIAniEdViewportClient( WxHuxleyUIAnimationEditor* InUIAniEd )
	: FEditorLevelViewportClient( NULL )
	, UIAniEd( InUIAniEd )
	, PixelsPerSec( 100 )
	, GridStep( 0.5f )
	, ScrollX( 0 )
	, LastMouseX( 0 )
	, LastMouseY( 0 )
	, DragMode( 0 )
{
	check( NULL != UIAniEd );		// "NULL != UIAniEd", HuxleyUIAnimationEditor.cpp:21
}

/** exe 0x11609D90: the track name column */
wxRect FHuxleyUIAniEdViewportClient::GetTrackListRect() const
{
	return wxRect( 0, 0, UIANI_LABELWIDTH, Viewport->GetSizeY() - UIANI_RULERHEIGHT );
}

/** exe 0x11609DD0: the key area right of the track names */
wxRect FHuxleyUIAniEdViewportClient::GetKeyAreaRect() const
{
	return wxRect( UIANI_LABELWIDTH, 0, Viewport->GetSizeX() - UIANI_LABELWIDTH, Viewport->GetSizeY() - UIANI_RULERHEIGHT );
}

/** exe 0x11609E10: the time ruler along the bottom */
wxRect FHuxleyUIAniEdViewportClient::GetTimelineRect() const
{
	return wxRect( UIANI_LABELWIDTH, Viewport->GetSizeY() - UIANI_RULERHEIGHT, Viewport->GetSizeX() - UIANI_LABELWIDTH, UIANI_RULERHEIGHT );
}

/** exe 0x11609E50 */
UBOOL FHuxleyUIAniEdViewportClient::InputAxis( FViewport* Viewport, INT ControllerId, FName Key, FLOAT Delta, FLOAT DeltaTime, UBOOL bGamepad )
{
	return TRUE;
}

/** exe 0x11609E60: the cursor over the key area is MC_Cross (3), elsewhere MC_Arrow (2) */
EMouseCursor FHuxleyUIAniEdViewportClient::GetCursor( FViewport* InViewport, INT X, INT Y )
{
	const wxRect KeyArea( UIANI_LABELWIDTH, 0, InViewport->GetSizeX() - UIANI_LABELWIDTH, InViewport->GetSizeY() - UIANI_RULERHEIGHT );
	return KeyArea.Inside( X, Y ) ? MC_Cross : MC_Arrow;
}

/** exe 0x1160A3C0 */
void FHuxleyUIAniEdViewportClient::Tick( FLOAT DeltaSeconds )
{
	UIAniEd->Tick( DeltaSeconds );
}

/** exe 0x1160A3E0 */
void FHuxleyUIAniEdViewportClient::MouseMove( FViewport* InViewport, INT X, INT Y )
{
	switch( DragMode )
	{
	case 1:
		{
			// scrubbing: the play head follows the mouse inside the animation length
			const wxRect Timeline = GetTimelineRect();
			INT PixelX = X + ScrollX - Timeline.GetLeft();
			if( PixelX < 0 )
			{
				PixelX = 0;
			}
			FLOAT NewTime = (FLOAT)PixelX / (FLOAT)PixelsPerSec;
			const FLOAT AnimLength = UIAniEd->GetAnimData()->AnimLength;
			if( AnimLength < NewTime )
			{
				NewTime = AnimLength;
			}
			UIAniEd->SetPosition( NewTime );
			InViewport->Invalidate();
			LastMouseX = X;
			LastMouseY = Y;
		}
		break;

	case 2:
		// panning
		ScrollX += LastMouseX - X;
		InViewport->Invalidate();
		LastMouseX = X;
		LastMouseY = Y;
		break;

	case 3:
		{
			// dragging the animation end marker
			const wxRect Timeline = GetTimelineRect();
			INT PixelX = X + ScrollX - Timeline.GetLeft();
			if( PixelX < 0 )
			{
				PixelX = 0;
			}
			UIAniEd->GetAnimData()->AnimLength = (FLOAT)PixelX / (FLOAT)PixelsPerSec;
			InViewport->Invalidate();
			LastMouseX = X;
			LastMouseY = Y;
		}
		break;

	default:
		LastMouseX = X;
		LastMouseY = Y;
		break;
	}
}

/** exe 0x1160A570: the animation range is painted in the track colour, a vertical line every GridStep seconds */
void FHuxleyUIAniEdViewportClient::DrawGridLines( FViewport* InViewport, FCanvas* Canvas )
{
	const INT SizeX = InViewport->GetSizeX();
	const FLOAT SizeY = (FLOAT)InViewport->GetSizeY();
	const FLOAT AnimLength = UIAniEd->GetAnimData()->AnimLength;

	const INT StepPixels = (INT)( (FLOAT)PixelsPerSec * GridStep );
	const INT RangePixels = (INT)( (FLOAT)PixelsPerSec * AnimLength );
	DrawTile( Canvas, (FLOAT)( UIANI_LABELWIDTH - ScrollX ), 0.f, (FLOAT)RangePixels, SizeY, 0.f, 0.f, 1.f, 1.f, FLinearColor( GUIAniColorTrackBack ) );

	for( INT PixelX = UIANI_LABELWIDTH - ScrollX; PixelX < SizeX; PixelX += StepPixels )
	{
		DrawLine2D( Canvas, FVector2D( (FLOAT)PixelX, 0.f ), FVector2D( (FLOAT)PixelX, SizeY ), FLinearColor( GUIAniColorGridLine ) );
	}
}

/** exe 0x1160C840: the ruler line and the time labels */
void FHuxleyUIAniEdViewportClient::DrawRulerText( FViewport* InViewport, FCanvas* Canvas )
{
	const INT SizeX = InViewport->GetSizeX();
	const FLOAT RulerY = (FLOAT)( InViewport->GetSizeY() - UIANI_RULERHEIGHT );
	UIAniEd->GetAnimData();		// the exe fetches (and ignores) the animation data here

	const INT StepPixels = (INT)( (FLOAT)PixelsPerSec * GridStep );
	DrawLine2D( Canvas, FVector2D( 0.f, RulerY ), FVector2D( (FLOAT)SizeX, RulerY ), FLinearColor( GUIAniColorBlack ) );

	FLOAT Time = 0.f;
	for( INT PixelX = UIANI_LABELWIDTH - ScrollX; PixelX < SizeX; PixelX += StepPixels, Time += GridStep )
	{
		const FString Label = FString::Printf( TEXT("%.2f"), Time );
		DrawString( Canvas, (FLOAT)PixelX, RulerY, *Label, GEngine->SmallFont, FLinearColor( GUIAniColorRulerText ), 1.f, 1.f );
	}
}

/** exe 0x1160A8E0: the play head (the action's Position) */
void FHuxleyUIAniEdViewportClient::DrawPlayHead( FViewport* InViewport, FCanvas* Canvas )
{
	const FLOAT SizeY = (FLOAT)InViewport->GetSizeY();
	const INT PixelX = (INT)( (FLOAT)PixelsPerSec * UIAniEd->ActAni->Position ) - ScrollX + UIANI_LABELWIDTH;
	DrawLine2D( Canvas, FVector2D( (FLOAT)PixelX, 0.f ), FVector2D( (FLOAT)PixelX, SizeY ), FLinearColor( GUIAniColorPlayHead ) );
}

/** exe 0x1160A700: the two triangles of the animation end marker (above and below the ruler) */
void FHuxleyUIAniEdViewportClient::DrawEndMarker( FViewport* InViewport, FCanvas* Canvas )
{
	const INT SizeY = InViewport->GetSizeY();
	const INT PixelX = (INT)( (FLOAT)PixelsPerSec * UIAniEd->GetAnimData()->AnimLength ) - ScrollX + UIANI_LABELWIDTH;
	const FLinearColor Color( GUIAniColorEndMarker );
	const FVector2D NoUV( 0.f, 0.f );

	// pointing down from the top of the ruler
	DrawTriangle2D( Canvas,
		FVector2D( (FLOAT)( PixelX - 7 ), (FLOAT)( SizeY - 50 ) ), NoUV,
		FVector2D( (FLOAT)( PixelX + 7 ), (FLOAT)( SizeY - 50 ) ), NoUV,
		FVector2D( (FLOAT)PixelX, (FLOAT)( SizeY - 43 ) ), NoUV,
		Color, NULL, TRUE );
	// pointing up from the bottom edge
	DrawTriangle2D( Canvas,
		FVector2D( (FLOAT)( PixelX - 7 ), (FLOAT)SizeY ), NoUV,
		FVector2D( (FLOAT)( PixelX + 7 ), (FLOAT)SizeY ), NoUV,
		FVector2D( (FLOAT)PixelX, (FLOAT)( SizeY - 7 ) ), NoUV,
		Color, NULL, TRUE );
}

/** exe 0x1160B650: the key markers of a track, drawn relative to the track's row */
void FHuxleyUIAniEdViewportClient::DrawTrackKeys( FViewport* InViewport, FCanvas* Canvas, UHuxleyUIAnimTrack* Track )
{
	const FVector2D NoUV( 0.f, 0.f );
	for( INT KeyIndex = 0; KeyIndex < Track->GetNumKeyframes(); KeyIndex++ )
	{
		const INT PixelX = (INT)( Track->GetKeyframeTime( KeyIndex ) * (FLOAT)PixelsPerSec ) - ScrollX + UIANI_LABELWIDTH;
		const FLinearColor Color( UIAniEd->SelectedKeys.FindItemIndex( KeyIndex ) != INDEX_NONE ? GUIAniColorKeySelected : GUIAniColorKey );

		// upper marker (pointing up)
		DrawTriangle2D( Canvas,
			FVector2D( (FLOAT)( PixelX - 7 ), 0.f ), NoUV,
			FVector2D( (FLOAT)( PixelX + 7 ), 0.f ), NoUV,
			FVector2D( (FLOAT)PixelX, 7.f ), NoUV,
			Color, NULL, TRUE );
		// lower marker (pointing up)
		DrawTriangle2D( Canvas,
			FVector2D( (FLOAT)( PixelX - 7 ), 29.f ), NoUV,
			FVector2D( (FLOAT)( PixelX + 7 ), 29.f ), NoUV,
			FVector2D( (FLOAT)PixelX, 22.f ), NoUV,
			Color, NULL, TRUE );
	}
}

/** exe 0x1160B8C0: one track row (keys, then the name column on top of them) */
void FHuxleyUIAniEdViewportClient::DrawTrack( FViewport* InViewport, FCanvas* Canvas, UHuxleyUIAnimTrack* Track, UBOOL bSelected )
{
	const FString TrackTitle = Track->TrackTitle;
	DrawTrackKeys( InViewport, Canvas, Track );
	DrawTile( Canvas, 0.f, 0.f, (FLOAT)UIANI_LABELWIDTH, (FLOAT)UIANI_TRACKHEIGHT, 0.f, 0.f, 1.f, 1.f,
		FLinearColor( bSelected ? GUIAniColorTrackSelected : GUIAniColorTrackBack ) );
	DrawString( Canvas, 5.f, 5.f, *TrackTitle, GEngine->SmallFont, FLinearColor( GUIAniColorWhite ), 1.f, 1.f );
}

/** exe 0x1160BA40 */
void FHuxleyUIAniEdViewportClient::DrawTrackList( FViewport* InViewport, FCanvas* Canvas )
{
	const INT SizeX = InViewport->GetSizeX();
	const INT SizeY = InViewport->GetSizeY();
	UHuxleyUIAnimData* AnimData = UIAniEd->GetAnimData();		// "NULL != AnimData", line 435

	DrawTile( Canvas, 0.f, 0.f, (FLOAT)UIANI_LABELWIDTH, (FLOAT)SizeY, 0.f, 0.f, 1.f, 1.f, FLinearColor( GUIAniColorTrackBack ) );

	// the exe passes the colour (255,255,255,1) as a FLinearColor (components above 1)
	const FLinearColor LineColor( 255.f, 255.f, 255.f, 1.f );
	INT RowBottom = UIANI_TRACKHEIGHT;
	for( INT TrackIndex = 0; TrackIndex < AnimData->Tracks.Num(); TrackIndex++, RowBottom += UIANI_TRACKHEIGHT )
	{
		UHuxleyUIAnimTrack* Track = AnimData->Tracks( TrackIndex );
		check( NULL != Track );		// "NULL != Track", line 443

		Canvas->PushRelativeTransform( FTranslationMatrix( FVector( 0.f, (FLOAT)( RowBottom - UIANI_TRACKHEIGHT ), 0.f ) ) );
		DrawTrack( InViewport, Canvas, Track, TrackIndex == UIAniEd->SelectedTrackIndex );
		Canvas->PopTransform();

		DrawLine2D( Canvas, FVector2D( 0.f, (FLOAT)RowBottom ), FVector2D( (FLOAT)SizeX, (FLOAT)RowBottom ), LineColor );
	}
	DrawLine2D( Canvas, FVector2D( (FLOAT)UIANI_LABELWIDTH, 0.f ), FVector2D( (FLOAT)UIANI_LABELWIDTH, (FLOAT)SizeY ), LineColor );
}

/** exe 0x1160DE70 */
void FHuxleyUIAniEdViewportClient::Draw( FViewport* InViewport, FCanvas* Canvas )
{
	Canvas->PushRelativeTransform( FMatrix::Identity );
	Clear( Canvas, FLinearColor( GUIAniColorBackground ) );
	DrawGridLines( InViewport, Canvas );
	DrawRulerText( InViewport, Canvas );
	DrawPlayHead( InViewport, Canvas );
	DrawEndMarker( InViewport, Canvas );
	DrawTrackList( InViewport, Canvas );
	Canvas->PopTransform();
}

/** exe 0x1160DF00 */
UBOOL FHuxleyUIAniEdViewportClient::InputKey( FViewport* InViewport, INT ControllerId, FName Key, EInputEvent Event, FLOAT AmountDepressed, UBOOL bGamepad )
{
	const INT SizeX = InViewport->GetSizeX();
	const INT SizeY = InViewport->GetSizeY();

	if( Key == KEY_LeftMouseButton )
	{
		if( Event == IE_Released )
		{
			DragMode = 0;
		}
		else if( Event == IE_Pressed )
		{
			if( GetTrackListRect().Inside( LastMouseX, LastMouseY ) )
			{
				// select the track row under the mouse
				UHuxleyUIAnimData* AnimData = UIAniEd->ActAni->GetAnimData();
				INT RowTop = 0;
				for( INT TrackIndex = 0; TrackIndex < AnimData->Tracks.Num(); TrackIndex++, RowTop += UIANI_TRACKHEIGHT )
				{
					UHuxleyUIAnimTrack* Track = AnimData->Tracks( TrackIndex );
					check( NULL != Track );		// "NULL != Track", line 129
					if( wxRect( 0, RowTop, UIANI_LABELWIDTH, UIANI_TRACKHEIGHT ).Inside( LastMouseX, LastMouseY ) )
					{
						UIAniEd->SelectTrack( TrackIndex );
						break;
					}
				}
			}
			else if( GetTimelineRect().Inside( LastMouseX, LastMouseY ) )
			{
				// the end marker handles are the two 14x7 boxes of DrawEndMarker
				UHuxleyUIAnimData* AnimData = UIAniEd->ActAni->GetAnimData();
				const INT HandleX = appRound( (FLOAT)PixelsPerSec * AnimData->AnimLength ) - ScrollX + 193;
				if( wxRect( HandleX, SizeY - UIANI_RULERHEIGHT, 14, 7 ).Inside( LastMouseX, LastMouseY )
				 || wxRect( HandleX, SizeY - 7, 14, 7 ).Inside( LastMouseX, LastMouseY ) )
				{
					DragMode = 3;
				}
				else
				{
					// otherwise the ruler scrubs the play head
					INT PixelX = LastMouseX + ScrollX - GetTimelineRect().GetLeft();
					if( PixelX < 0 )
					{
						PixelX = 0;
					}
					UIAniEd->SetPosition( Min( (FLOAT)PixelX / (FLOAT)PixelsPerSec, AnimData->AnimLength ) );
					DragMode = 1;
				}
			}
			else if( GetKeyAreaRect().Inside( LastMouseX, LastMouseY ) )
			{
				// a click on a key marker of the selected track selects it and moves the play head there
				UBOOL bHitKey = FALSE;
				if( UIAniEd->SelectedTrackIndex != -1
				 && wxRect( UIANI_LABELWIDTH, UIANI_TRACKHEIGHT * UIAniEd->SelectedTrackIndex, SizeX - UIANI_LABELWIDTH, UIANI_TRACKHEIGHT ).Inside( LastMouseX, LastMouseY ) )
				{
					UHuxleyUIAnimTrack* Track = UIAniEd->ActAni->GetAnimData()->Tracks( UIAniEd->SelectedTrackIndex );
					check( NULL != Track );		// "NULL != Track", line 175
					for( INT KeyIndex = 0; KeyIndex < Track->GetNumKeyframes(); KeyIndex++ )
					{
						const FLOAT KeyTime = Track->GetKeyframeTime( KeyIndex );
						const INT KeyX = appRound( KeyTime * (FLOAT)PixelsPerSec ) - ScrollX + 193;
						if( wxRect( KeyX, UIANI_TRACKHEIGHT * UIAniEd->SelectedTrackIndex, 14, 7 ).Inside( LastMouseX, LastMouseY )
						 || wxRect( KeyX, UIANI_TRACKHEIGHT * UIAniEd->SelectedTrackIndex + 23, 14, 7 ).Inside( LastMouseX, LastMouseY ) )
						{
							UIAniEd->SetPosition( KeyTime );
							UIAniEd->SelectKey( KeyIndex, IsCtrlDown( InViewport ) );
							bHitKey = TRUE;
							break;
						}
					}
				}
				if( !bHitKey )
				{
					DragMode = 2;
				}
			}
		}
	}
	else if( Key == KEY_RightMouseButton )
	{
		if( Event == IE_Pressed )
		{
			const INT MouseX = InViewport->GetMouseX();
			const INT MouseY = InViewport->GetMouseY();
			HHitProxy* HitProxy = InViewport->GetHitProxy( MouseX, MouseY );		// the exe asks for it and passes it on unused
			if( wxRect( 0, 0, UIANI_LABELWIDTH, SizeY ).Inside( LastMouseX, LastMouseY ) )
			{
				wxMenu* Menu = UIAniEd->CreateTrackMenu( InViewport, HitProxy );
				if( Menu )
				{
					FTrackPopupMenu tpm( UIAniEd, Menu );
					tpm.Show( -1, -1 );
					delete Menu;
				}
			}
		}
	}
	else if( Key == FName( TEXT("Delete") ) )
	{
		// no event test in the exe: pressed and released both delete
		UIAniEd->DeleteSelectedKeys();
	}

	InViewport->Invalidate();
	return TRUE;
}

/*-----------------------------------------------------------------------------
	WxHuxleyUIAniEdVCHolder implementation.
-----------------------------------------------------------------------------*/

BEGIN_EVENT_TABLE( WxHuxleyUIAniEdVCHolder, wxWindow )
	EVT_SIZE( WxHuxleyUIAniEdVCHolder::OnSize )
END_EVENT_TABLE()

/** exe 0x1160A9B0 */
WxHuxleyUIAniEdVCHolder::WxHuxleyUIAniEdVCHolder( wxWindow* InParent, wxWindowID InID, WxHuxleyUIAnimationEditor* InUIAniEd )
	: wxWindow( InParent, InID )
{
	SetMinSize( wxSize( 2, 2 ) );

	UIAniEdVC = new FHuxleyUIAniEdViewportClient( InUIAniEd );
	FHuxleyUIAniEdViewportClient* EdVC = UIAniEdVC;
	check( NULL != EdVC );		// "NULL != EdVC", line 478
	UIAniEdVC->Viewport = GEngine->Client->CreateWindowChildViewport( UIAniEdVC, (HWND)GetHandle() );
	check( NULL != EdVC->Viewport );		// "NULL != EdVC->Viewport", line 482
	UIAniEdVC->Viewport->CaptureJoystickInput( FALSE );
}

/** exe 0x1160ABC0 */
WxHuxleyUIAniEdVCHolder::~WxHuxleyUIAniEdVCHolder()
{
	DestroyViewport();
}

/** exe 0x11609EE0 */
void WxHuxleyUIAniEdVCHolder::DestroyViewport()
{
	if( UIAniEdVC )
	{
		if( UIAniEdVC->Viewport )
		{
			GEngine->Client->CloseViewport( UIAniEdVC->Viewport );
			UIAniEdVC->Viewport = NULL;
		}
		delete UIAniEdVC;
		UIAniEdVC = NULL;
	}
}

/** exe 0x11609F40: the viewport fills the whole holder */
void WxHuxleyUIAniEdVCHolder::OnSize( wxSizeEvent& In )
{
	const wxRect rc = GetClientRect();
	::MoveWindow( (HWND)UIAniEdVC->Viewport->GetWindow(), rc.x, rc.y, rc.GetWidth(), rc.GetHeight(), 1 );
}

/*-----------------------------------------------------------------------------
	Popup menus.
-----------------------------------------------------------------------------*/

/** exe 0x1160BD60 */
WxHuxleyUIAniEdTrackMenu::WxHuxleyUIAniEdTrackMenu( WxHuxleyUIAnimationEditor* InUIAniEd )
	: wxMenu( 0 )
{
	for( INT ClassIndex = 0; ClassIndex < InUIAniEd->TrackClasses.Num(); ClassIndex++ )
	{
		UClass* TrackClass = InUIAniEd->TrackClasses( ClassIndex );
		check( NULL != TrackClass );		// "NULL != TrackClass", line 608
		const FString Caption = FString::Printf( *LocalizeUnrealEd("AddNew_F"), *TrackClass->GetName() );
		Append( ID_UIANI_NEW_TRACK_START + ClassIndex, *Caption, TEXT("") );
	}
}

/** exe 0x1160BFA0 */
WxHuxleyUIAniEdDeleteTrackMenu::WxHuxleyUIAniEdDeleteTrackMenu( WxHuxleyUIAnimationEditor* InUIAniEd )
	: wxMenu( 0 )
{
	Append( ID_UIANI_TRACK_DELETE, *LocalizeUnrealEd("DeleteTrack"), TEXT("") );
}

/*-----------------------------------------------------------------------------
	WxHuxleyUIAniEdToolBar implementation.
-----------------------------------------------------------------------------*/

/** exe 0x1160CA60 */
WxHuxleyUIAniEdToolBar::WxHuxleyUIAniEdToolBar( wxWindow* InParent, wxWindowID InID )
	: wxToolBar( InParent, InID, wxDefaultPosition, wxDefaultSize, wxTB_HORIZONTAL | wxTB_3DBUTTONS )
{
	AddB.Load( TEXT("MAT_AddKey") );
	PlayB.Load( TEXT("MAT_Play") );
	LoopSectionB.Load( TEXT("MAT_PlayLoopSection") );
	StopB.Load( TEXT("MAT_Stop") );
	UndoB.Load( TEXT("MAT_Undo") );
	RedoB.Load( TEXT("MAT_Redo") );
	SnapB.Load( TEXT("MAT_ToggleSnap") );
	FitSequenceB.Load( TEXT("MAT_FitSequence") );
	FitLoopB.Load( TEXT("MAT_FitLoop") );

	SetToolBitmapSize( wxSize( 18, 18 ) );

	AddTool( ID_UIANI_ADDKEY, AddB, *LocalizeUnrealEd("AddKey") );
	AddSeparator();

	AddTool( ID_UIANI_PLAY, PlayB, *LocalizeUnrealEd("Play") );
	AddTool( ID_UIANI_PLAYLOOPSECTION, LoopSectionB, *LocalizeUnrealEd("LoopSection") );
	AddTool( ID_UIANI_STOP, StopB, *LocalizeUnrealEd("Stop") );
	AddSeparator();

	AddTool( ID_UIANI_EDIT_UNDO, UndoB, *LocalizeUnrealEd("Undo") );
	AddTool( ID_UIANI_EDIT_REDO, RedoB, *LocalizeUnrealEd("Redo") );
	AddSeparator();

	AddCheckTool( ID_UIANI_TOGGLE_SNAP, *LocalizeUnrealEd("ToggleSnap"), SnapB, wxNullBitmap, *LocalizeUnrealEd("ToggleSnap") );

	// snap size combo: 4 second sizes, 5 frame rates and "Key" (the Matinee list minus its 1 second entry)
	SnapCombo = new WxComboBox( this, ID_UIANI_SNAPCOMBO, TEXT(""), wxDefaultPosition, wxSize( 60, -1 ), 0, NULL, wxCB_READONLY );
	for( INT i = 0; i < ARRAY_COUNT(GUIAniSnapSizes); i++ )
	{
		const FString Caption = FString::Printf( TEXT("%1.2fs"), GUIAniSnapSizes[i] );
		SnapCombo->Append( *Caption );
	}
	for( INT i = 0; i < ARRAY_COUNT(GUIAniFPSSnapSizes); i++ )
	{
		const FString Caption = FString::Printf( TEXT("%d FPS"), GUIAniFPSSnapSizes[i] );
		SnapCombo->Append( *Caption );
	}
	SnapCombo->Append( TEXT("Key") );
	SnapCombo->SetSelection( 2 );
	AddControl( SnapCombo );
	AddSeparator();

	AddTool( ID_UIANI_VIEW_FITSEQUENCE, *LocalizeUnrealEd("ViewFitSequence"), FitSequenceB );
	AddTool( ID_UIANI_VIEW_FITLOOP, *LocalizeUnrealEd("ViewFitLoop"), FitLoopB );

	Realize();
}

/*-----------------------------------------------------------------------------
	WxHuxleyUIAnimationEditor implementation.
-----------------------------------------------------------------------------*/

BEGIN_EVENT_TABLE( WxHuxleyUIAnimationEditor, wxFrame )
	EVT_SIZE( WxHuxleyUIAnimationEditor::OnSize )
	EVT_CLOSE( WxHuxleyUIAnimationEditor::OnClose )
	EVT_MENU( ID_UIANI_PLAY, WxHuxleyUIAnimationEditor::OnPlay )
	EVT_MENU( ID_UIANI_PLAYLOOPSECTION, WxHuxleyUIAnimationEditor::OnPlay )
	EVT_MENU( ID_UIANI_STOP, WxHuxleyUIAnimationEditor::OnStop )
	EVT_MENU( ID_UIANI_ADDKEY, WxHuxleyUIAnimationEditor::OnAddKey )
	EVT_MENU_RANGE( ID_UIANI_NEW_TRACK_START, ID_UIANI_NEW_TRACK_END, WxHuxleyUIAnimationEditor::OnAddTrack )
	EVT_MENU( ID_UIANI_TRACK_DELETE, WxHuxleyUIAnimationEditor::OnDeleteTrack )
END_EVENT_TABLE()

/** exe 0x1160E660 (the wxFrame style 541072970 is wxDEFAULT_FRAME_STYLE|wxFRAME_FLOAT_ON_PARENT|wxFRAME_NO_TASKBAR) */
WxHuxleyUIAnimationEditor::WxHuxleyUIAnimationEditor( wxWindow* InParent, wxWindowID InID, UHuxleyUIAction_Animation* InActAni )
	: wxFrame( InParent, InID, TEXT("UIAnimation Editor"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_FRAME_STYLE | wxFRAME_FLOAT_ON_PARENT | wxFRAME_NO_TASKBAR )
	, FDockingParent( this )
	, ActAni( InActAni )
	, SelectedTrackIndex( -1 )
	, TrackWindow( NULL )
	, PropertyWindow( NULL )
	, SplitterWnd( NULL )
	, bLoopPlay( 0 )
{
	check( NULL != ActAni );		// "NULL != ActAni", line 656
	ActAni->IsOpenedEditor = TRUE;

	// the exe makes the splitter, the viewport holder (parented to the frame, not to the splitter) and the property window
	SplitterWnd = new wxSplitterWindow( this, ID_UIANI_SPLITTER, wxDefaultPosition, wxSize( 100, 100 ) );
	SplitterWnd->SetMinimumPaneSize( 40 );

	TrackWindow = new WxHuxleyUIAniEdVCHolder( this, -1, this );

	PropertyWindow = new WxPropertyWindow;
	PropertyWindow->Create( this, NULL );

	SplitterWnd->Initialize( TrackWindow );

	// 0x1160E95F...0x1160EA6A: the property window in the bottom dock host, the splitter in the centre, no title, no close button
	AddDockingWindow( PropertyWindow, FDockingParent::DH_Bottom, *LocalizeUnrealEd("Properties") );
	AddDockingWindow( SplitterWnd, FDockingParent::DH_None, NULL );
	LoadDockingLayout();

	SetToolBar( new WxHuxleyUIAniEdToolBar( this, -1 ) );

	FWindowUtil::LoadPosSize( TEXT("UIAnimationEd"), this, -1, -1, 800, 400 );

	// show the first frame
	SetPosition( 0.f );
	SaveTrackInsts();
	InitTrackClasses();
}

/** exe 0x1160C090 (called through 0x1160D6B0) */
WxHuxleyUIAnimationEditor::~WxHuxleyUIAnimationEditor()
{
	FWindowUtil::SavePosSize( TEXT("UIAnimationEd"), this );
	SaveDockingLayout();
}

/** exe 0x1160A120 */
const TCHAR* WxHuxleyUIAnimationEditor::GetDockingParentName() const
{
	return TEXT("UIAnimationEd");
}

/** exe 0x1160A130 */
const INT WxHuxleyUIAnimationEditor::GetDockingParentVersion() const
{
	return 0;
}

UHuxleyUIAnimData* WxHuxleyUIAnimationEditor::GetAnimData() const
{
	check( NULL != ActAni );
	UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
	check( NULL != AnimData );
	return AnimData;
}

void WxHuxleyUIAnimationEditor::InvalidateViewport()
{
	TrackWindow->UIAniEdVC->Viewport->Invalidate();
}

/** exe 0x11609FF0: advances a playing animation, looping when asked to */
void WxHuxleyUIAnimationEditor::Tick( FLOAT DeltaSeconds )
{
	check( NULL != ActAni );		// "NULL != ActAni", line 829
	if( ActAni->IsPlaying )
	{
		ActAni->UpdateOp( DeltaSeconds );
		if( bLoopPlay == 1 )
		{
			UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
			if( ActAni->Position >= AnimData->AnimLength )
			{
				ActAni->IsPlaying = TRUE;
				ActAni->Position = 0.f;
			}
		}
	}
}

/** exe 0x1160A0D0: evaluates the animation at NewPosition */
void WxHuxleyUIAnimationEditor::SetPosition( FLOAT NewPosition )
{
	ActAni->Position = NewPosition;
	ActAni->IsPlaying = TRUE;
	ActAni->UpdateOp( 0.f );
	ActAni->IsPlaying = FALSE;
}

/** exe 0x1160AEC0 (called with Id == 11689 from the play handler) */
void WxHuxleyUIAnimationEditor::Play( UBOOL bLoop )
{
	check( NULL != ActAni );		// "NULL != ActAni", line 856
	if( !ActAni->IsPlaying )
	{
		ActAni->IsPlaying = TRUE;
		ActAni->Position = 0.f;
		bLoopPlay = bLoop;
		TrackWindow->UIAniEdVC->SetRealtime( TRUE );		// exe: VC +704 = 1
	}
}

/** exe 0x1160AF70 */
void WxHuxleyUIAnimationEditor::Stop()
{
	check( NULL != ActAni );		// "NULL != ActAni", line 871
	if( ActAni->IsPlaying )
	{
		ActAni->IsPlaying = FALSE;
		TrackWindow->UIAniEdVC->SetRealtime( FALSE );		// exe: VC +704 = 0
	}
}

/** exe 0x1160B010: every track instance remembers the current state of the UI objects */
void WxHuxleyUIAnimationEditor::SaveTrackInsts()
{
	check( NULL != ActAni );		// "NULL != ActAni", line 972
	UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
	for( INT Index = 0; Index < TrackInsts.Num(); Index++ )
	{
		UHuxleyUIAnimTrack* Track = AnimData->Tracks( Index );
		UHuxleyUIAnimTrackInst* Inst = TrackInsts( Index );
		check( NULL != Track );		// "NULL != Track", line 981
		check( NULL != Inst );		// "NULL != Inst", line 982
		Inst->SaveTrackInst( Track );
	}
}

/** exe 0x1160B180: every track instance puts the UI objects back */
void WxHuxleyUIAnimationEditor::RestoreTrackInsts()
{
	check( NULL != ActAni );		// "NULL != ActAni", line 990
	UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
	for( INT Index = 0; Index < TrackInsts.Num(); Index++ )
	{
		UHuxleyUIAnimTrack* Track = AnimData->Tracks( Index );
		UHuxleyUIAnimTrackInst* Inst = TrackInsts( Index );
		check( NULL != Track );		// "NULL != Track", line 999
		check( NULL != Inst );		// "NULL != Inst", line 1000
		Inst->RestoreTrackInst( Track );
	}
}

/** exe 0x1160C180: the "add track" menu of a right click on the track names (the hit proxy is unused) */
wxMenu* WxHuxleyUIAnimationEditor::CreateTrackMenu( FViewport* Viewport, void* HitProxy )
{
	return new WxHuxleyUIAniEdTrackMenu( this );
}

/** exe 0x1160C210 */
void WxHuxleyUIAnimationEditor::SelectKey( INT KeyIndex, UBOOL bAddToSelection )
{
	if( !bAddToSelection )
	{
		SelectedKeys.Empty();
	}
	if( KeyIndex != -1 )
	{
		SelectedKeys.AddItem( KeyIndex );
	}
	InvalidateViewport();
}

/** exe 0x1160C2A0 */
void WxHuxleyUIAnimationEditor::SelectTrack( INT TrackIndex )
{
	if( SelectedTrackIndex != TrackIndex )
	{
		SelectedKeys.Empty();
		InvalidateViewport();
	}
	SelectedTrackIndex = TrackIndex;
	InvalidateViewport();
}

/** exe 0x1160DCC0 */
void WxHuxleyUIAnimationEditor::DeleteSelectedKeys()
{
	check( NULL != ActAni );		// "NULL != ActAni", line 910
	if( SelectedTrackIndex != -1 )
	{
		UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
		check( NULL != AnimData );		// "NULL != AnimData", line 916
		UHuxleyUIAnimTrack* Track = AnimData->Tracks( SelectedTrackIndex );
		check( NULL != Track );		// "NULL != Track", line 920
		for( INT Index = 0; Index < SelectedKeys.Num(); Index++ )
		{
			Track->RemoveKeyframe( SelectedKeys( Index ) );
		}
		InvalidateViewport();
	}
	SelectedKeys.Empty();
	InvalidateViewport();
}

/** exe 0x1160E530: every non abstract HuxleyUIAnimTrack class */
void WxHuxleyUIAnimationEditor::InitTrackClasses()
{
	TrackClasses.Empty();
	for( TObjectIterator<UClass> It; It; ++It )
	{
		if( It->IsChildOf( UHuxleyUIAnimTrack::StaticClass() ) && !( It->ClassFlags & CLASS_Abstract ) )
		{
			TrackClasses.AddItem( *It );
		}
	}
}

/** exe 0x11609FE0 */
void WxHuxleyUIAnimationEditor::OnSize( wxSizeEvent& In )
{
	In.Skip( true );
}

/** exe 0x1160B410: puts the UI objects back, clears the editor-open flag and closes the frame (virtual slot 23 = Destroy) */
void WxHuxleyUIAnimationEditor::OnClose( wxCloseEvent& In )
{
	check( NULL != ActAni );		// "NULL != ActAni", line 723
	UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
	check( NULL != AnimData );		// "NULL != AnimData", line 727
	RestoreTrackInsts();
	ActAni->IsOpenedEditor = FALSE;
	Destroy();
}

/** exe 0x1160B4F0 */
void WxHuxleyUIAnimationEditor::OnPlay( wxCommandEvent& In )
{
	Play( In.GetId() == ID_UIANI_PLAYLOOPSECTION );
}

/** exe 0x1160B520 */
void WxHuxleyUIAnimationEditor::OnStop( wxCommandEvent& In )
{
	Stop();
}

/** exe 0x1160E640 -> 0x1160DAE0: adds a key at the play head of the selected track */
void WxHuxleyUIAnimationEditor::OnAddKey( wxCommandEvent& In )
{
	check( NULL != ActAni );		// "NULL != ActAni", line 883
	if( SelectedTrackIndex != -1 )
	{
		UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
		check( NULL != AnimData );		// "NULL != AnimData", line 891
		UHuxleyUIAnimTrack* Track = AnimData->Tracks( SelectedTrackIndex );
		check( NULL != Track );		// "NULL != Track", line 895
		const INT KeyIndex = Track->AddKeyframe( ActAni->Position );
		SelectedKeys.Empty();
		if( KeyIndex != -1 )
		{
			SelectedKeys.AddItem( KeyIndex );
		}
		InvalidateViewport();
		if( KeyIndex != -1 )
		{
			InvalidateViewport();
		}
	}
}

/** exe 0x1160D6F0: creates a track (and its track instance) of the chosen class, one track per class */
void WxHuxleyUIAnimationEditor::OnAddTrack( wxCommandEvent& In )
{
	const INT ClassIndex = In.GetId() - ID_UIANI_NEW_TRACK_START;
	const INT TRACK_INDEX = ClassIndex;
	check( TRACK_INDEX < TrackClasses.Num() );		// "TRACK_INDEX < TrackClasses.Num()", line 762
	UClass* TrackClass = TrackClasses( ClassIndex );
	check( NULL != TrackClass );		// "NULL != TrackClass", line 766

	UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
	if( !AnimData )
	{
		return;
	}

	for( INT Index = 0; Index < AnimData->Tracks.Num(); Index++ )
	{
		UHuxleyUIAnimTrack* ExistingTrack = AnimData->Tracks( Index );
		UHuxleyUIAnimTrack* Track = ExistingTrack;
		check( NULL != Track );		// "NULL != Track", line 776
		if( ExistingTrack->GetClass()->IsChildOf( TrackClass ) )
		{
			GLog->Logf( TEXT("already track class in AnimData '%s'"), *ExistingTrack->GetClass()->GetName() );
			return;
		}
	}

	RestoreTrackInsts();

	UHuxleyUIAnimTrack* Track = CastChecked<UHuxleyUIAnimTrack>( UObject::StaticConstructObject( TrackClass, AnimData, NAME_None, 0, NULL, GError ) );
	UHuxleyUIAnimTrackInst* Inst = CastChecked<UHuxleyUIAnimTrackInst>( UObject::StaticConstructObject( Track->TrackInstClass, Track, NAME_None, 0, NULL, GError ) );
	Track->OwnerScene = ActAni->GetOwnerScene();

	AnimData->Tracks.AddItem( Track );
	TrackInsts.AddItem( Inst );
	Inst->InitTrackInst( Track );

	SaveTrackInsts();

	// select the new track
	SelectTrack( AnimData->Tracks.Num() - 1 );

	// evaluate the animation once at the current position
	ActAni->IsPlaying = TRUE;
	ActAni->UpdateOp( 0.f );
	ActAni->IsPlaying = FALSE;
	InvalidateViewport();
}

/** exe 0x1160ADB0: removes the selected track from the animation data (its track instance stays, as in the exe) */
void WxHuxleyUIAnimationEditor::OnDeleteTrack( wxCommandEvent& In )
{
	if( SelectedTrackIndex != -1 )
	{
		UHuxleyUIAnimData* AnimData = ActAni->GetAnimData();
		check( NULL != AnimData );		// "NULL != AnimData", line 815
		check( SelectedTrackIndex < AnimData->Tracks.Num() );		// "SelectedTrackIndex < AnimData->Tracks.Num()", line 817
		AnimData->Tracks.Remove( SelectedTrackIndex, 1 );
		SelectedTrackIndex = -1;
		InvalidateViewport();
	}
}

/**
 * Creates the editor (exe 0x114911E0 allocates 484 bytes and runs the constructor 0x1160E660).
 * Called by UUnrealEdEngine::CreateUIAnimationEditor.
 */
wxFrame* Port3240_CreateHuxleyUIAnimationEditor( wxWindow* InParent, wxWindowID InID, UHuxleyUIAction_Animation* InAnimAction )
{
	return new WxHuxleyUIAnimationEditor( InParent, InID, InAnimAction );
}

#endif	//#if GAMENAME == HUXLEYGAME
