/*=============================================================================
	Port3240_classes.cpp: Engine classes and members that exist only in Huxley's 3240 engine (absent from the Gears 490
	tree). Written from the retail exe (HuxleyMMOGame.exe 2010-06-21); addresses are the exe's. Engine port wave E2,
	agent "e2class".

	Where the exe's source file is known (it is baked into the asserts) it is named next to each class:
		AHuxleyUIAnimationActor, UHuxleyUIAnim*, UHuxleyUIAction_Animation   UnUIEventSystem.cpp
		UHuxleySeqVar_UIWidget                                              UnSequence.cpp
		AStaticMeshGroupActor                                               UnStaticMesh.cpp
		UStreamableActorInterface                                           UnLevTic.cpp
		ULevelStreamingStatic                                               UnWorld.cpp
		UAmbientOcclusionEffect                                             AmbientOcclusionRendering.cpp
		USunScatterEffect                                                   UberPostProcessEffect.cpp
=============================================================================*/

#include "EnginePrivate.h"
#include "ScenePrivate.h"
#include "Port3240_PostShaders.h"
#include "Port3240_PostPasses.h"
#include "EngineUserInterfaceClasses.h"
#include "EngineUIPrivateClasses.h"
#include "EngineSequenceClasses.h"
#include "EngineUISequenceClasses.h"
#include "EngineParticleClasses.h"
#include "EngineMaterialClasses.h"
#include "UnLazyLoad3240.h"
#include "LensFlare.h"

/*-----------------------------------------------------------------------------
	Class registration.
	Class constructors in the exe: size / class flags / config package as printed by the UClass ctor call of each class
	(0x10ADE6D0 LevelStreamingStatic 132/0, 0x10AF2CF0 StreamableActorInterface 68/CLASS_Abstract|CLASS_Interface,
	0x10B8BA00 HuxleySeqVar_UIWidget 160, 0x10C2E4F0 StaticMeshGroupActor 480, 0x10CC54B0 HuxleyUIAnimTrackInst 68,
	0x10CCAB70 HuxleyUIAnimTrack 88/abstract, 0x10CCC020 HuxleyUIAnimData 164, 0x10CCDDC0 HuxleyUIAnimationActor 456,
	0x10CCE630 HuxleyUIAnimTrackInstMove 80, 0x10CCE740 HuxleyUIAnimTrackInstOpacity 80, 0x10CD6110
	HuxleyUIAction_Animation 252, 0x10CDB1D0 HuxleyUIAnimTrackMove 100, 0x10CDB2E0 HuxleyUIAnimTrackOpacity 100,
	0x10EBF780 AmbientOcclusionEffect 196, 0x10ED3850 SunScatterEffect 132).
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(AHuxleyUIAnimationActor);
IMPLEMENT_CLASS(AStaticMeshGroupActor);
IMPLEMENT_CLASS(UAmbientOcclusionEffect);
IMPLEMENT_CLASS(USunScatterEffect);
IMPLEMENT_CLASS(UHuxleySeqVar_UIWidget);
IMPLEMENT_CLASS(UHuxleyUIAction_Animation);
IMPLEMENT_CLASS(UHuxleyUIAnimData);
IMPLEMENT_CLASS(UHuxleyUIAnimTrack);
IMPLEMENT_CLASS(UHuxleyUIAnimTrackInst);
IMPLEMENT_CLASS(UHuxleyUIAnimTrackInstMove);
IMPLEMENT_CLASS(UHuxleyUIAnimTrackInstOpacity);
IMPLEMENT_CLASS(UHuxleyUIAnimTrackMove);
IMPLEMENT_CLASS(UHuxleyUIAnimTrackOpacity);
IMPLEMENT_CLASS(ULevelStreamingStatic);
IMPLEMENT_CLASS(UStreamableActorInterface);

/*-----------------------------------------------------------------------------
	ULevelStreamingStatic (exe vtable 0x11D669B0, slots 69/70 = 0x10ADA670 / 0x10ADA680, both "return 1").
-----------------------------------------------------------------------------*/

/** exe 0x10ADA670 */
UBOOL ULevelStreamingStatic::ShouldBeLoaded( const FVector& ViewLocation )
{
	return TRUE;
}

/** exe 0x10ADA680 */
UBOOL ULevelStreamingStatic::ShouldBeVisible( const FVector& ViewLocation )
{
	return TRUE;
}

/*-----------------------------------------------------------------------------
	UHuxleySeqVar_UIWidget (exe vtable 0x11D9A910, slot 91 = 0x10B87C40).
-----------------------------------------------------------------------------*/

/** exe 0x10B87C40: runs the script event FindWidget the first time the variable's object is asked for. */
UObject** UHuxleySeqVar_UIWidget::GetObjectRef( INT Idx )
{
	if( Idx != 0 )
	{
		return NULL;
	}
	if( ObjValue == NULL )
	{
		eventFindWidget();
	}
	return &ObjValue;
}

/*-----------------------------------------------------------------------------
	UnUIEventSystem.cpp: Huxley UI animation (UHuxleyUIAnimData / Track / TrackInst / Action_Animation / actor).
	The animation edits the Position / Opacity of the widgets of a UIScene over time. A track keeps one state per
	widget of the scene (in the order of a depth first walk of UUIScreenObject::Children, the walk is the exe's
	0x10CC5FB0, the widget count is 0x10CC5F60).
-----------------------------------------------------------------------------*/

/** exe 0x10CC5F60: number of widgets below (and including the children of) a child list. */
static INT HxCountUIObjects( const TArray<UUIObject*>& Children )
{
	INT Count = Children.Num();
	for( INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++ )
	{
		Count += HxCountUIObjects( Children(ChildIndex)->Children );
	}
	return Count;
}

/** The exe's local visitor objects (vtables 0x11DE5908..0x11DE5930). Index is the running widget index (this+4). */
struct FHxUIObjectVisitor
{
	INT Index;
	FHxUIObjectVisitor() : Index(0) {}
	virtual ~FHxUIObjectVisitor() {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex ) = 0;
};

/** exe 0x10CC5FB0: visits the widgets depth first (a widget before its children); returns the last visit result of this level, -1 for none. */
static INT HxWalkUIObjects( FHxUIObjectVisitor& Visitor, const TArray<UUIObject*>& Children )
{
	INT Result = -1;
	for( INT ChildIndex = 0; ChildIndex < Children.Num(); ChildIndex++ )
	{
		UUIObject* pObject = Children(ChildIndex);
		check(NULL != pObject);		// PORT3240: retail 0x10cc5ff9
		Result = Visitor.Visit( pObject, Visitor.Index );
		Visitor.Index++;
		HxWalkUIObjects( Visitor, pObject->Children );
	}
	return Result;
}

/** exe 0x10CC6100 / 0x10CC6200: the animated position of a widget is its left / top face in viewport pixels. */
static FVector HxGetUIObjectPosition( UUIObject* Object )
{
	check(NULL != Object);		// PORT3240: retail 0x10cc6122 / 0x10cc6225
	// PORT3240: retail 0x10CC6166 / 0x10CC616F read the faces via UUIObject::GetPositionExtent(Face, FALSE) (0x10D130A0) =
	// GetPosition(Face, EVALPOS_PixelViewport)
	return FVector( Object->GetPositionExtent(UIFACE_Left,FALSE), Object->GetPositionExtent(UIFACE_Top,FALSE), 0.f );
}

static void HxSetUIObjectPosition( UUIObject* Object, FLOAT X, FLOAT Y )
{
	check(NULL != Object);		// PORT3240: retail 0x10cc6122 / 0x10cc6225
	Object->SetPosition( (FLOAT)(INT)X, (BYTE)UIFACE_Left, (BYTE)EVALPOS_PixelViewport, FALSE );
	Object->SetPosition( (FLOAT)(INT)Y, (BYTE)UIFACE_Top, (BYTE)EVALPOS_PixelViewport, FALSE );
}

/** Finds the state of Object (matched by name, case insensitive) in a track's state array; INDEX_NONE when there is none. */
template<class StateType>
static INT HxFindState( const TArray<StateType>& States, UObject* Object )
{
	const FString ObjectName = Object->GetName();
	for( INT StateIndex = 0; StateIndex < States.Num(); StateIndex++ )
	{
		if( appStricmp( *ObjectName, *States(StateIndex).ObjectName ) == 0 )
		{
			return StateIndex;
		}
	}
	return INDEX_NONE;
}

/*-----------------------------------------------------------------------------
	UHuxleyUIAnimData (exe vtable 0x11DE5C40, slot 92 = 0x10CCB0E0).
-----------------------------------------------------------------------------*/

/** exe 0x10CCB0E0 */
FString UHuxleyUIAnimData::GetValueStr()
{
	return FString::Printf( TEXT("UIAnimation Data (%3.1fs)"), AnimLength );
}

/*-----------------------------------------------------------------------------
	UHuxleyUIAnimTrackInst*. SaveTrackInst / RestoreTrackInst log and then walk the widgets of the track's scene
	(0x10CC5FB0 over Track->OwnerScene->Children) with a local visitor that stores / restores one state per widget:
	Move 0x11DE5938 / 0x11DE5940 (visit 0x10CC9610 / 0x10CC9740), Opacity 0x11DE5948 / 0x11DE5950 (visit 0x10CC98B0 / 0x10CC99D0).
	The Opacity variant logs the Move texts.
-----------------------------------------------------------------------------*/

/** exe 0x10CC9610 (visitor vtable 0x11DE5938): remembers the name and position of the widget in the state of its index. */
struct FHxMoveSaveVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackInstMoveState>& States;
	FHxMoveSaveVisitor( TArray<FHuxleyUIAnimTrackInstMoveState>& InStates ) : States(InStates) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		FHuxleyUIAnimTrackInstMoveState& State = States(ObjectIndex);
		State.ObjectName = Object->GetName();
		State.Position = HxGetUIObjectPosition( Object );
		return -1;
	}
};

/** exe 0x10CC9740 (visitor vtable 0x11DE5940): puts the widget back to the position stored under its name. */
struct FHxMoveRestoreVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackInstMoveState>& States;
	FHxMoveRestoreVisitor( TArray<FHuxleyUIAnimTrackInstMoveState>& InStates ) : States(InStates) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		const INT StateIndex = HxFindState( States, Object );
		if( StateIndex != INDEX_NONE )
		{
			HxSetUIObjectPosition( Object, States(StateIndex).Position.X, States(StateIndex).Position.Y );
		}
		return -1;
	}
};

/** exe 0x10CC98B0 (visitor vtable 0x11DE5948): remembers the name and opacity of the widget in the state of its index. */
struct FHxOpacitySaveVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackInstOpacityState>& States;
	FHxOpacitySaveVisitor( TArray<FHuxleyUIAnimTrackInstOpacityState>& InStates ) : States(InStates) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		FHuxleyUIAnimTrackInstOpacityState& State = States(ObjectIndex);
		State.ObjectName = Object->GetName();
		State.Opacity = Object->Opacity;		// exe 0x10CC65A0
		return -1;
	}
};

/** exe 0x10CC99D0 (visitor vtable 0x11DE5950): puts the widget back to the opacity stored under its name. */
struct FHxOpacityRestoreVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackInstOpacityState>& States;
	FHxOpacityRestoreVisitor( TArray<FHuxleyUIAnimTrackInstOpacityState>& InStates ) : States(InStates) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		const INT StateIndex = HxFindState( States, Object );
		if( StateIndex != INDEX_NONE )
		{
			Object->Opacity = States(StateIndex).Opacity;
		}
		return -1;
	}
};

/** exe 0x10CC6A20 (Move) */
void UHuxleyUIAnimTrackInstMove::SaveTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::SaveTrackInst") );
	FHxMoveSaveVisitor Visitor( Objects );
	HxWalkUIObjects( Visitor, Track->OwnerScene->Children );
}

/** exe 0x10CC6AA0 (Move) */
void UHuxleyUIAnimTrackInstMove::RestoreTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::RestoreTrackInst") );
	FHxMoveRestoreVisitor Visitor( Objects );
	HxWalkUIObjects( Visitor, Track->OwnerScene->Children );
}

/** exe 0x10CCD480 (Move): one zeroed state per widget of the track's scene. */
void UHuxleyUIAnimTrackInstMove::InitTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::InitTrackInst") );
	const INT NumObjects = HxCountUIObjects( Track->OwnerScene->Children );
	Objects.Empty();
	Objects.AddZeroed( NumObjects );
}

/** exe 0x10CC4250 (Move) */
void UHuxleyUIAnimTrackInstMove::TermTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::TermTrackInst") );
}

/** exe 0x10CC6BE0 (Opacity, logs the Move text) */
void UHuxleyUIAnimTrackInstOpacity::SaveTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::SaveTrackInst") );
	FHxOpacitySaveVisitor Visitor( Objects );
	HxWalkUIObjects( Visitor, Track->OwnerScene->Children );
}

/** exe 0x10CC6C60 (Opacity, the exe logs the SaveTrackInst text here) */
void UHuxleyUIAnimTrackInstOpacity::RestoreTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::SaveTrackInst") );
	FHxOpacityRestoreVisitor Visitor( Objects );
	HxWalkUIObjects( Visitor, Track->OwnerScene->Children );
}

/** exe 0x10CCD4F0 (Opacity, logs the Move text) */
void UHuxleyUIAnimTrackInstOpacity::InitTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::InitTrackInst") );
	const INT NumObjects = HxCountUIObjects( Track->OwnerScene->Children );
	Objects.Empty();
	Objects.AddZeroed( NumObjects );
}

/** exe 0x10CC4290 (Opacity, logs the Move text) */
void UHuxleyUIAnimTrackInstOpacity::TermTrackInst( UHuxleyUIAnimTrack* Track )
{
	debugf( TEXT("UIAnimInstMove::TermTrackInst") );
}

/*-----------------------------------------------------------------------------
	UHuxleyUIAnimTrackMove (exe vtable 0x11DEC100): slots 69..76 = 0x10CC62E0, 0x10CC62F0, 0x10CC6340, 0x10CC8EA0,
	0x10CC63D0, 0x10CCB250, 0x10CC8FD0, 0x10CC64A0.
-----------------------------------------------------------------------------*/

/** exe 0x10CC8EA0 helper visitor 0x11DE5908 (0x10CCB110): names the state of the widget and adds a keyframe at Time. */
struct FHxMoveAddKeyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackMoveState>& States;
	FLOAT Time;
	FHxMoveAddKeyVisitor( TArray<FHuxleyUIAnimTrackMoveState>& InStates, FLOAT InTime ) : States(InStates), Time(InTime) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		FHuxleyUIAnimTrackMoveState& State = States(ObjectIndex);
		State.ObjectName = Object->GetName();
		return State.Position.AddPoint( Time, FVector(0.f,0.f,0.f) );
	}
};

/** exe 0x10CC63D0 helper visitor 0x11DE5910 (0x10CC8B40): stores the widget's current position into keyframe KeyIndex. */
struct FHxMoveUpdateKeyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackMoveState>& States;
	INT KeyIndex;
	FHxMoveUpdateKeyVisitor( TArray<FHuxleyUIAnimTrackMoveState>& InStates, INT InKeyIndex ) : States(InStates), KeyIndex(InKeyIndex) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		const INT StateIndex = HxFindState( States, Object );
		if( StateIndex != INDEX_NONE )
		{
			States(StateIndex).Position.Points(KeyIndex).OutVal = HxGetUIObjectPosition( Object );
		}
		return KeyIndex;
	}
};

/** exe 0x10CC64A0 helper visitor 0x11DE5918 (0x10CC8CD0): samples the widget's curve and moves the widget. */
struct FHxMoveApplyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackMoveState>& States;
	FLOAT Time;
	FHxMoveApplyVisitor( TArray<FHuxleyUIAnimTrackMoveState>& InStates, FLOAT InTime ) : States(InStates), Time(InTime) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		for( INT StateIndex = 0; StateIndex < States.Num(); StateIndex++ )
		{
			const FHuxleyUIAnimTrackMoveState& State = States(StateIndex);
			if( appStricmp( *Object->GetName(), *State.ObjectName ) == 0 && State.Position.Points.Num() > 0 )
			{
				const FVector Value = State.Position.Eval( Time, FVector(0.f,0.f,0.f) );
				HxSetUIObjectPosition( Object, Value.X, Value.Y );
				break;
			}
		}
		return -1;
	}
};

/** exe 0x10CC62E0 */
INT UHuxleyUIAnimTrackMove::GetNumKeyframes() const
{
	return Objects.Num() ? Objects(0).Position.Points.Num() : 0;
}

/** exe 0x10CC62F0 */
void UHuxleyUIAnimTrackMove::GetTimeRange( FLOAT& StartTime, FLOAT& EndTime ) const
{
	StartTime = 0.f;
	EndTime = 0.f;
	if( Objects.Num() > 0 && Objects(0).Position.Points.Num() > 0 )
	{
		const TArray<FInterpCurvePoint<FVector> >& Points = Objects(0).Position.Points;
		StartTime = Points(0).InVal;
		EndTime = Points(Points.Num() - 1).InVal;
	}
}

/** exe 0x10CC6340 */
FLOAT UHuxleyUIAnimTrackMove::GetKeyframeTime( INT KeyIndex ) const
{
	if( Objects.Num() == 0 )
	{
		return 0.f;
	}
	check( KeyIndex < Objects( 0 ).Position.Points.Num() );
	return Objects(0).Position.Points(KeyIndex).InVal;
}

/** exe 0x10CC8EA0 */
INT UHuxleyUIAnimTrackMove::AddKeyframe( FLOAT Time )
{
	UUIScene* UIScene = OwnerScene;
	check( NULL != UIScene );		// PORT3240: retail 0x10cc8eec / 0x10cc641b
	if( Objects.Num() == 0 )
	{
		Objects.AddZeroed( HxCountUIObjects(UIScene->Children) );
	}
	FHxMoveAddKeyVisitor Visitor( Objects, Time );
	const INT KeyIndex = HxWalkUIObjects( Visitor, UIScene->Children );
	if( KeyIndex != -1 )
	{
		UpdateKeyframe( KeyIndex );
	}
	return KeyIndex;
}

/** exe 0x10CC63D0 */
void UHuxleyUIAnimTrackMove::UpdateKeyframe( INT KeyIndex )
{
	UUIScene* UIScene = OwnerScene;
	check( NULL != UIScene );		// PORT3240: retail 0x10cc8eec / 0x10cc641b
	FHxMoveUpdateKeyVisitor Visitor( Objects, KeyIndex );
	HxWalkUIObjects( Visitor, UIScene->Children );
}

/** exe 0x10CCB250 (the per state move is FInterpCurve::MovePoint, exe 0x10CC9DD0) */
INT UHuxleyUIAnimTrackMove::SetKeyframeTime( INT KeyIndex, FLOAT NewTime )
{
	INT Result = -1;
	for( INT StateIndex = 0; StateIndex < Objects.Num(); StateIndex++ )
	{
		FHuxleyUIAnimTrackMoveState& State = Objects(StateIndex);
		check( KeyIndex < State.Position.Points.Num() );		// PORT3240: retail 0x10ccb27c
		Result = State.Position.MovePoint( KeyIndex, NewTime );
	}
	return Result;
}

/** exe 0x10CC8FD0 */
void UHuxleyUIAnimTrackMove::RemoveKeyframe( INT KeyIndex )
{
	for( INT StateIndex = 0; StateIndex < Objects.Num(); StateIndex++ )
	{
		FHuxleyUIAnimTrackMoveState& State = Objects(StateIndex);
		check( KeyIndex < State.Position.Points.Num() );
		State.Position.Points.Remove( KeyIndex );
	}
}

/** exe 0x10CC64A0 */
void UHuxleyUIAnimTrackMove::UpdateTrack( FLOAT Time )
{
	FHxMoveApplyVisitor Visitor( Objects, Time );
	HxWalkUIObjects( Visitor, OwnerScene->Children );
}

/*-----------------------------------------------------------------------------
	UHuxleyUIAnimTrackOpacity (exe vtable 0x11DEC238): slots 69..76 = 0x10CC6730, 0x10CC6740, 0x10CC6790, 0x10CC9430,
	0x10CC6820, 0x10CCB430, 0x10CC9560, 0x10CC68F0. The widget opacity is UUIScreenObject::Opacity (+0xB8).
-----------------------------------------------------------------------------*/

/** exe 0x10CC9430 helper visitor 0x11DE5920 (0x10CCB300) */
struct FHxOpacityAddKeyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackOpacityState>& States;
	FLOAT Time;
	FHxOpacityAddKeyVisitor( TArray<FHuxleyUIAnimTrackOpacityState>& InStates, FLOAT InTime ) : States(InStates), Time(InTime) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		FHuxleyUIAnimTrackOpacityState& State = States(ObjectIndex);
		State.ObjectName = Object->GetName();
		return State.Opacity.AddPoint( Time, 0.f );
	}
};

/** exe 0x10CC6820 helper visitor 0x11DE5928 (0x10CC9080) */
struct FHxOpacityUpdateKeyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackOpacityState>& States;
	INT KeyIndex;
	FHxOpacityUpdateKeyVisitor( TArray<FHuxleyUIAnimTrackOpacityState>& InStates, INT InKeyIndex ) : States(InStates), KeyIndex(InKeyIndex) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		const INT StateIndex = HxFindState( States, Object );
		if( StateIndex != INDEX_NONE )
		{
			check( NULL != Object );		// PORT3240: retail 0x10cc65c1 / 0x10cc91d2
			States(StateIndex).Opacity.Points(KeyIndex).OutVal = Object->Opacity;
		}
		return KeyIndex;
	}
};

/** exe 0x10CC68F0 helper visitor 0x11DE5930 (0x10CC9240) */
struct FHxOpacityApplyVisitor : public FHxUIObjectVisitor
{
	TArray<FHuxleyUIAnimTrackOpacityState>& States;
	FLOAT Time;
	FHxOpacityApplyVisitor( TArray<FHuxleyUIAnimTrackOpacityState>& InStates, FLOAT InTime ) : States(InStates), Time(InTime) {}
	virtual INT Visit( UUIObject* Object, INT ObjectIndex )
	{
		for( INT StateIndex = 0; StateIndex < States.Num(); StateIndex++ )
		{
			const FHuxleyUIAnimTrackOpacityState& State = States(StateIndex);
			if( appStricmp( *Object->GetName(), *State.ObjectName ) == 0 && State.Opacity.Points.Num() > 0 )
			{
				check( NULL != Object );		// PORT3240: retail 0x10cc65c1 / 0x10cc91d2
				Object->Opacity = State.Opacity.Eval( Time, 0.f );
				break;
			}
		}
		return -1;
	}
};

/** exe 0x10CC6730 */
INT UHuxleyUIAnimTrackOpacity::GetNumKeyframes() const
{
	return Objects.Num() ? Objects(0).Opacity.Points.Num() : 0;
}

/** exe 0x10CC6740 */
void UHuxleyUIAnimTrackOpacity::GetTimeRange( FLOAT& StartTime, FLOAT& EndTime ) const
{
	StartTime = 0.f;
	EndTime = 0.f;
	if( Objects.Num() > 0 && Objects(0).Opacity.Points.Num() > 0 )
	{
		const TArray<FInterpCurvePoint<FLOAT> >& Points = Objects(0).Opacity.Points;
		StartTime = Points(0).InVal;
		EndTime = Points(Points.Num() - 1).InVal;
	}
}

/** exe 0x10CC6790 */
FLOAT UHuxleyUIAnimTrackOpacity::GetKeyframeTime( INT KeyIndex ) const
{
	if( Objects.Num() == 0 )
	{
		return 0.f;
	}
	check( KeyIndex < Objects( 0 ).Opacity.Points.Num() );
	return Objects(0).Opacity.Points(KeyIndex).InVal;
}

/** exe 0x10CC9430 */
INT UHuxleyUIAnimTrackOpacity::AddKeyframe( FLOAT Time )
{
	UUIScene* UIScene = OwnerScene;
	check( NULL != UIScene );		// PORT3240: retail 0x10cc8eec / 0x10cc641b
	if( Objects.Num() == 0 )
	{
		Objects.AddZeroed( HxCountUIObjects(UIScene->Children) );
	}
	FHxOpacityAddKeyVisitor Visitor( Objects, Time );
	const INT KeyIndex = HxWalkUIObjects( Visitor, UIScene->Children );
	if( KeyIndex != -1 )
	{
		UpdateKeyframe( KeyIndex );
	}
	return KeyIndex;
}

/** exe 0x10CC6820 */
void UHuxleyUIAnimTrackOpacity::UpdateKeyframe( INT KeyIndex )
{
	UUIScene* UIScene = OwnerScene;
	check( NULL != UIScene );		// PORT3240: retail 0x10cc8eec / 0x10cc641b
	FHxOpacityUpdateKeyVisitor Visitor( Objects, KeyIndex );
	HxWalkUIObjects( Visitor, UIScene->Children );
}

/** exe 0x10CCB430: unlike the Move track an out of range key index is returned unchanged for that state. */
INT UHuxleyUIAnimTrackOpacity::SetKeyframeTime( INT KeyIndex, FLOAT NewTime )
{
	INT Result = -1;
	for( INT StateIndex = 0; StateIndex < Objects.Num(); StateIndex++ )
	{
		FHuxleyUIAnimTrackOpacityState& State = Objects(StateIndex);
		check( KeyIndex < State.Opacity.Points.Num() );		// PORT3240: retail 0x10ccb465
		if( KeyIndex < 0 || KeyIndex >= State.Opacity.Points.Num() )
		{
			Result = KeyIndex;
		}
		else
		{
			Result = State.Opacity.MovePoint( KeyIndex, NewTime );
		}
	}
	return Result;
}

/** exe 0x10CC9560 */
void UHuxleyUIAnimTrackOpacity::RemoveKeyframe( INT KeyIndex )
{
	for( INT StateIndex = 0; StateIndex < Objects.Num(); StateIndex++ )
	{
		FHuxleyUIAnimTrackOpacityState& State = Objects(StateIndex);
		check( KeyIndex < State.Opacity.Points.Num() );
		State.Opacity.Points.Remove( KeyIndex );
	}
}

/** exe 0x10CC68F0 */
void UHuxleyUIAnimTrackOpacity::UpdateTrack( FLOAT Time )
{
	FHxOpacityApplyVisitor Visitor( Objects, Time );
	HxWalkUIObjects( Visitor, OwnerScene->Children );
}

/*-----------------------------------------------------------------------------
	UHuxleyUIAction_Animation (exe vtable 0x11DE6738): overrides 75 OnCreated 0x10CCDF50, 83 CleanUp 0x10CC4120,
	86 UpdateOp 0x10CCE850, 87 Activated 0x10CDD6D0, 90 OnReceivedImpulse 0x10CC5EE0.
-----------------------------------------------------------------------------*/

/** exe 0x10CCDED0 */
UHuxleyUIAnimData* UHuxleyUIAction_Animation::GetAnimData()
{
	check( VariableLinks(0).LinkedVariables.Num() > 0 );
	return CastChecked<UHuxleyUIAnimData>( VariableLinks(0).LinkedVariables(0) );
}

/** exe 0x10CCE030: asks every track of the animation data to apply itself at Time. */
void UHuxleyUIAction_Animation::UpdateTracks( FLOAT Time )
{
	UHuxleyUIAnimData* AnimData = GetAnimData();
	for( INT TrackIndex = 0; TrackIndex < AnimData->Tracks.Num(); TrackIndex++ )
	{
		UHuxleyUIAnimTrack* Track = AnimData->Tracks(TrackIndex);
		check( NULL != Track );		// PORT3240: retail 0x10cce073 / 0x10cdd77d
		Track->UpdateTrack( Time );
	}
}

/** exe 0x10CCDF50: a new animation action creates and links its own HuxleyUIAnimData variable, 200 units below. */
void UHuxleyUIAction_Animation::OnCreated()
{
	ObjInstanceVersion = ObjClassVersion;

	USequence* ParentSeq = CastChecked<USequence>( GetOuter() );
	UHuxleyUIAnimData* NewData = ConstructObject<UHuxleyUIAnimData>( UHuxleyUIAnimData::StaticClass(), ParentSeq, NAME_None, RF_Transactional );
	if( ParentSeq->AddSequenceObject( NewData ) )
	{
		NewData->ObjPosX = ObjPosX;
		NewData->ObjPosY = ObjPosY + 200;
		NewData->OnCreated();
		NewData->Modify( FALSE );
		VariableLinks(0).LinkedVariables.AddItem( NewData );
	}
}

/** exe 0x10CCE850 */
UBOOL UHuxleyUIAction_Animation::UpdateOp( FLOAT deltaTime )
{
	if( !IsPlaying )
	{
		return FALSE;
	}
	const UBOOL bResult = Super::UpdateOp( deltaTime );
	if( bResult == TRUE )
	{
		Position += deltaTime;
		if( Position >= GetAnimData()->AnimLength )
		{
			// the exe activates the first output link directly
			FSeqOpOutputLink& OutLink = OutputLinks(0);
			if( !OutLink.bDisabled && ( !OutLink.bDisabledPIE || !GIsEditor ) )
			{
				OutLink.bHasImpulse = TRUE;
			}
			IsPlaying = FALSE;
		}
		if( IsPlaying )
		{
			UpdateTracks( Position );
		}
	}
	return bResult;
}

/** exe 0x10CDD6D0: spawns (or removes) the UIAnimActor that ticks the action while it plays. */
void UHuxleyUIAction_Animation::Activated()
{
	// the exe has UUIAction::Activated (auto target owner) and USequenceAction::Activated inlined here
	Super::Activated();

	if( IsPlaying )
	{
		if( UIAnimActor == NULL )
		{
			// give every track the scene the action lives in
			UUIScene* OwnerScene = GetOwnerScene();
			UHuxleyUIAnimData* AnimData = GetAnimData();
			for( INT TrackIndex = 0; TrackIndex < AnimData->Tracks.Num(); TrackIndex++ )
			{
				UHuxleyUIAnimTrack* Track = AnimData->Tracks(TrackIndex);
				check( NULL != Track );		// PORT3240: retail 0x10cce073 / 0x10cdd77d
				Track->OwnerScene = OwnerScene;
			}

			AHuxleyUIAnimationActor* NewActor = CastChecked<AHuxleyUIAnimationActor>(
				GWorld->SpawnActor( AHuxleyUIAnimationActor::StaticClass(), FName(TEXT("UIAnimActor")), FVector(0,0,0), FRotator(0,0,0) ) );
			UIAnimActor = NewActor;
			UIAnimActor->AnimAct = this;
			debugf( TEXT("Animation(%x): Spawn a UIAnimActor(%x)"), (DWORD)(PTRINT)this, (DWORD)(PTRINT)UIAnimActor );
		}
	}
	else if( UIAnimActor != NULL )
	{
		debugf( TEXT("Animation(%x): Destroy a UIAnimActor(%x)"), (DWORD)(PTRINT)this, (DWORD)(PTRINT)UIAnimActor );
		GWorld->DestroyActor( UIAnimActor, FALSE, TRUE );
		UIAnimActor = NULL;
	}
}

/** exe 0x10CC5EE0: input 0 starts the animation from the beginning, input 1 stops it. */
void UHuxleyUIAction_Animation::OnReceivedImpulse( USequenceOp* ActivatorOp, INT InputLinkIndex )
{
	// USequenceOp::OnReceivedImpulse followed by the GamepadID lookup of UUIAction::OnReceivedImpulse
	Super::OnReceivedImpulse( ActivatorOp, InputLinkIndex );

	if( InputLinkIndex == 0 )
	{
		IsPlaying = TRUE;
		Position = 0.f;
	}
	else if( InputLinkIndex == 1 )
	{
		IsPlaying = FALSE;
	}
	else
	{
		debugf( TEXT("Animation: Other Impulse (%d)"), InputLinkIndex );
	}
}

/*-----------------------------------------------------------------------------
	AHuxleyUIAnimationActor (exe vtable 0x11DE5DD8, slot 111 TickSpecial = 0x10CC4130).
-----------------------------------------------------------------------------*/

/** exe 0x10CC4130: the actor only exists to tick its action (UpdateOp is vtable slot 86 of the action). */
void AHuxleyUIAnimationActor::TickSpecial( FLOAT DeltaTime )
{
	Super::TickSpecial( DeltaTime );
	if( AnimAct )
	{
		AnimAct->UpdateOp( DeltaTime );
	}
}

/*-----------------------------------------------------------------------------
	AStaticMeshGroupActor (exe vtable 0x11DB8858, interface vtable 0x11DB8848).
	A group of static meshes that is shown as the single StaticMeshComponent while far away and divided into the
	SubMeshes (AStaticMeshActors whose components stream by LOD owner) when the viewer comes close.
-----------------------------------------------------------------------------*/

/**
 * exe 0x10C2FDC0: makes a submesh belong to this group: if its component is owned by another group's mesh it is unlinked
 * from that one first, then it streams with this group's setting and uses the group's mesh as LOD owner.
 */
#define PORT3240_SMC_STREAMING 1	// UStaticMeshComponent has LODOwner (+0x248) and bUseStreaming (+0x21C bit 0)

static void HxLinkSubMesh( AStaticMeshGroupActor* Group, AStaticMeshActor* SubMesh )
{
#if PORT3240_SMC_STREAMING
	if( SubMesh )
	{
		UStaticMeshComponent* SubComponent = SubMesh->StaticMeshComponent;
		if( SubComponent->LODOwner )
		{
			if( Cast<AStaticMeshGroupActor>( SubComponent->LODOwner->GetOuter() ) != Group )
			{
				// exe 0x10C26160 (unlink)
				SubComponent->LODOwner = NULL;
				SubComponent->bUseStreaming = FALSE;
			}
		}
		Group->SubMeshes.AddUniqueItem( SubMesh );
		SubComponent->bUseStreaming = Group->bUseStreamingForSubMeshes;
		SubComponent->LODOwner = Group->StaticMeshComponent;
	}
#endif
}

/** exe 0x10C26160 (as used by the editor's "Remove from LOD Group"): releases a submesh from its group. */
static void HxUnlinkSubMesh( AStaticMeshActor* SubMesh )
{
#if PORT3240_SMC_STREAMING
	if( SubMesh && SubMesh->StaticMeshComponent )
	{
		if( GWorld )
		{
			SubMesh->AttachComponent( SubMesh->StaticMeshComponent );
			SubMesh->StaticMeshComponent->SetHiddenEditor( FALSE );
			SubMesh->StaticMeshComponent->SetHiddenGame( FALSE );
		}
		SubMesh->StaticMeshComponent->LODOwner = NULL;
		SubMesh->StaticMeshComponent->bUseStreaming = FALSE;
	}
#endif
}

/** PORT3240: editor entry points for the actor popup (WxEditorFrame::MenuActorPopupAddToLODGroup / RemoveFromLODGroup). */
void Port3240_LinkSubMeshToGroup( AStaticMeshGroupActor* Group, AStaticMeshActor* SubMesh )
{
	HxLinkSubMesh( Group, SubMesh );
}

void Port3240_UnlinkSubMeshFromGroup( AStaticMeshActor* SubMesh )
{
	HxUnlinkSubMesh( SubMesh );
}

/** exe 0x10C30920 (UObject slot 7): drops dead submeshes and relinks the ones whose LOD owner is not this group's mesh. */
void AStaticMeshGroupActor::PostLoad()
{
	Super::PostLoad();

	for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
	{
		AStaticMeshActor* SubMesh = SubMeshes(SubIndex);
		if( SubMesh && SubMesh->StaticMeshComponent )
		{
#if PORT3240_SMC_STREAMING
			UStaticMeshComponent* LODOwner = SubMesh->StaticMeshComponent->LODOwner;
			if( LODOwner != StaticMeshComponent )
			{
				debugf( TEXT("Invalid Submesh %s of %s - It's LODOwner is %s"),
					*SubMesh->GetName(), *GetName(), LODOwner ? *LODOwner->GetOuter()->GetName() : TEXT("None") );
				HxLinkSubMesh( this, SubMesh );
			}
#endif
		}
		else
		{
			SubMeshes.Remove( SubIndex-- );
		}
	}
}

/** exe 0x10C2A1F0 (UObject slot 8): in the editor the submeshes are released from the group before it goes. */
void AStaticMeshGroupActor::BeginDestroy()
{
	if( GIsEditor )
	{
		while( SubMeshes.Num() > 0 )
		{
			AStaticMeshActor* SubMesh = SubMeshes(0);
#if PORT3240_SMC_STREAMING
			if( SubMesh && SubMesh->StaticMeshComponent && !SubMesh->IsPendingKill() && !SubMesh->HasAnyFlags( RF_Unreachable|RF_NeedPostLoad ) )
			{
				// exe 0x10C26160: the submesh component is reattached to the actor (0x10BBEB00 = AActor::AttachComponent) and made visible again
				// (vtable +480 / +476 = UPrimitiveComponent::SetHiddenEditor / SetHiddenGame)
				if( GWorld )
				{
					SubMesh->AttachComponent( SubMesh->StaticMeshComponent );
					SubMesh->StaticMeshComponent->SetHiddenEditor( FALSE );
					SubMesh->StaticMeshComponent->SetHiddenGame( FALSE );
				}
				SubMesh->StaticMeshComponent->LODOwner = NULL;
				SubMesh->StaticMeshComponent->bUseStreaming = FALSE;
			}
#endif
			// the exe's helper removes the entry; the loop would not end otherwise
			SubMeshes.Remove( 0 );
		}
	}
	Super::BeginDestroy();
}

/** exe 0x10C2FD10 (UObject slot 22): the streaming switch is pushed down to the submeshes. */
void AStaticMeshGroupActor::PostEditChange( UProperty* PropertyThatChanged )
{
	Super::PostEditChange( PropertyThatChanged );

	if( appStricmp( *PropertyThatChanged->GetName(), TEXT("bUseStreamingForSubMeshes") ) == 0 )
	{
		for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
		{
#if PORT3240_SMC_STREAMING
			AStaticMeshActor* SubMesh = Cast<AStaticMeshActor>( SubMeshes(SubIndex) );
			if( SubMesh )
			{
				SubMesh->StaticMeshComponent->bUseStreaming = bUseStreamingForSubMeshes;
			}
#endif
		}
	}
}

/** exe 0x10C2FC70 (AActor slot 120): the group's own mesh is shown, the submeshes start detached. */
void AStaticMeshGroupActor::PostBeginPlay()
{
	bScriptInitialized = TRUE;
	AttachComponent( StaticMeshComponent );
	for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
	{
		AStaticMeshActor* SubMesh = SubMeshes(SubIndex);
		if( SubMesh && SubMesh->StaticMeshComponent )
		{
			SubMesh->StaticMeshComponent->ConditionalDetach();
		}
	}
}

/** exe UWorld+0x274 (read at 0x10C2F926): 0 = by distance, 1 = always divide, 2 = always merge. Never written in the exe. */

/** exe 0x123DC0E4: every third group update that waits for submeshes sets the first submesh's load priority. */
static DWORD GGroupStreamPriorityCounter = 0;

/** exe 0x10C2F860 (interface slot 1, this = actor + 0x1C4): swaps between the group's single mesh and the submeshes by view distance. */
void AStaticMeshGroupActor::UpdateStreaming( APlayerController* Viewer, const FVector& ViewLocation, const FRotator& ViewRotation )
{
	UBOOL bMerge = TRUE;
	if( SubMeshes.Num() > 0 )
	{
		if( GIsEditor )
		{
			for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
			{
				if( !SubMeshes(SubIndex) || SubMeshes(SubIndex)->IsPendingKill() )
				{
					SubMeshes.Remove( SubIndex-- );
				}
			}
		}

		const FVector Delta = StaticMeshComponent->Bounds.Origin - ViewLocation;
		FLOAT Distance = Delta.Size();
		if( Viewer )
		{
			Distance *= Viewer->LODDistanceFactor;
		}
		extern UBOOL GStreamingFirstHalfSecond;
		FLOAT Threshold = MinSubdivisionDistance;
		if( GStreamingFirstHalfSecond )
		{
			Threshold *= 0.5f;
		}

		// exe 0x10C2F920: the int at UWorld+0x274 (UWorld::StaticMeshGroupMode, written by the editor's LOD display combo box, 0 in play)
		// forces the decision: 1 = always divide (near path), 2 = always merge (far path).
		const INT GroupMode = GWorld ? GWorld->StaticMeshGroupMode : 0;
		const UBOOL bFar = GroupMode == 1 ? FALSE : ( GroupMode == 2 ? TRUE : Threshold <= Distance );
		if( bFar )
		{
			// far: release the submesh streams, then merge
			if( !bDivided )
			{
				return;
			}
			for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
			{
				UStaticMeshComponent* SubComponent = SubMeshes(SubIndex) ? SubMeshes(SubIndex)->StaticMeshComponent : NULL;
				if( SubComponent )
				{
					SubComponent->StreamOut();
				}
			}
		}
		else
		{
			// near: stream every submesh in (one batch); divide only once all of them have their mesh
			if( bDivided )
			{
				return;
			}
			UBOOL bAllLoaded = TRUE;
			for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
			{
				UStaticMeshComponent* SubComponent = SubMeshes(SubIndex) ? SubMeshes(SubIndex)->StaticMeshComponent : NULL;
				if( SubComponent && !SubComponent->StaticMesh )
				{
					if( bAllLoaded )
					{
						bAllLoaded = FALSE;
						GLazyLoadAsyncManager.BeginBatch();
					}
					SubComponent->StreamIn( TRUE );
				}
			}
			if( !bAllLoaded )
			{
				GLazyLoadAsyncManager.EndBatch();
				if( ++GGroupStreamPriorityCounter % 3 == 0 )
				{
					UStaticMeshComponent* FirstComponent = SubMeshes(0) ? SubMeshes(0)->StaticMeshComponent : NULL;
					const FVector Forward = ViewRotation.Vector();
					const FLOAT InvDistance = 1.f / Distance;
					const INT Priority = appTrunc( ( ( Forward | Delta ) * InvDistance + 1.5f ) * ( StaticMeshComponent->Bounds.SphereRadius * InvDistance * 100.f ) );
					if( FirstComponent && FirstComponent->StreamData.AsyncLoadObject )
					{
						GLazyLoadAsyncManager.SetPriority( (FAsyncLoadObject*)FirstComponent->StreamData.AsyncLoadObject, Priority );
					}
				}
				return;
			}
			if( GIsGame )
			{
				DetachComponent( StaticMeshComponent );
			}
			for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
			{
				AStaticMeshActor* SubMesh = SubMeshes(SubIndex);
				if( SubMesh && SubMesh->IsA(AStaticMeshActor::StaticClass()) && GIsGame )
				{
					SubMesh->AttachComponent( SubMesh->StaticMeshComponent );
				}
			}
			bDivided = TRUE;
			return;
		}
	}

	// far (or no submeshes): back to the single group mesh
	if( bMerge && bDivided )
	{
		if( GIsGame )
		{
			AttachComponent( StaticMeshComponent );
		}
		for( INT SubIndex = 0; SubIndex < SubMeshes.Num(); SubIndex++ )
		{
			AStaticMeshActor* SubMesh = SubMeshes(SubIndex);
			if( SubMesh && SubMesh->IsA(AStaticMeshActor::StaticClass()) && GIsGame )
			{
				SubMesh->DetachComponent( SubMesh->StaticMeshComponent );
			}
		}
		bDivided = FALSE;
	}
}

/** exe 0x10C2B740 (interface slot 2) */
UBOOL AStaticMeshGroupActor::IsStreamable()
{
	return TRUE;
}

/*-----------------------------------------------------------------------------
	Post process effects: UAmbientOcclusionEffect (exe vtable 0x11E7C8A8), USunScatterEffect (exe vtable 0x11E81F10).
-----------------------------------------------------------------------------*/

/** Scene proxy of the sun scatter effect (exe size 36, vtable 0x11E822C8; built by 0x10ED2A60). */
class FSunScatterPostProcessSceneProxy : public FPostProcessSceneProxy
{
public:
	const USunScatterEffect* Effect;
	FRotator SunDirection;
	FColor ScatteringColor;
	FLOAT Falloff;
	FLOAT MaxOcclusionDepth;

	/** exe 0x10ED2A60: the values come from the world's post process settings when given, from the effect otherwise. */
	FSunScatterPostProcessSceneProxy( const USunScatterEffect* InEffect, const FPostProcessSettings* WorldSettings )
		:	FPostProcessSceneProxy( InEffect )
		,	Effect( InEffect )
	{
		if( WorldSettings )
		{
			SunDirection = WorldSettings->Scatter_SunDirection;
			ScatteringColor = WorldSettings->Scatter_ScatteringColor;
			Falloff = WorldSettings->Scatter_Falloff;
			MaxOcclusionDepth = WorldSettings->Scatter_MaxOcclusionDepth;
		}
		else
		{
			SunDirection = InEffect->SunDirection;
			ScatteringColor = InEffect->ScatteringColor;
			Falloff = InEffect->Falloff;
			MaxOcclusionDepth = InEffect->MaxOcclusionDepth;
		}
	}

	/** exe 0x10ED5020 (ported in Port3240_PostPasses.cpp). */
	virtual UBOOL Render( UINT InDepthPriorityGroup, class FViewInfo& View, const FMatrix& CanvasTransform )
	{
		return Port3240_RenderSunScatter( View, SunDirection, ScatteringColor, Falloff, MaxOcclusionDepth );
	}
};

/** Scene proxy of the ambient occlusion effect (exe size 96, vtable 0x11E7CB28; ctor 0x10EB9A00). */
class FAmbientOcclusionPostProcessSceneProxy : public FPostProcessSceneProxy
{
public:
	const UAmbientOcclusionEffect* Effect;
	/** exe +8 .. +95: render thread copy of the effect tweakables (constructor 0x10EB9A00) */
	FAmbientOcclusionSettings Settings;

	FAmbientOcclusionPostProcessSceneProxy( const UAmbientOcclusionEffect* InEffect )
		:	FPostProcessSceneProxy( InEffect )
		,	Effect( InEffect )
	{
		Settings.OcclusionColor = InEffect->OcclusionColor;
		Settings.OcclusionPower = InEffect->OcclusionPower;
		Settings.OcclusionScale = InEffect->OcclusionScale;
		Settings.OcclusionBias = InEffect->OcclusionBias;
		Settings.MinOcclusion = InEffect->MinOcclusion;
		Settings.OcclusionRadius = InEffect->OcclusionRadius;
		Settings.OcclusionAttenuation = InEffect->OcclusionAttenuation;
		Settings.OcclusionQuality = InEffect->OcclusionQuality;
		Settings.OcclusionFadeoutMinDistance = InEffect->OcclusionFadeoutMinDistance;
		Settings.OcclusionFadeoutMaxDistance = InEffect->OcclusionFadeoutMaxDistance;
		Settings.HaloDistanceThreshold = InEffect->HaloDistanceThreshold;
		Settings.HaloDistanceScale = InEffect->HaloDistanceScale;
		Settings.HaloOcclusion = InEffect->HaloOcclusion;
		Settings.EdgeDistanceThreshold = InEffect->EdgeDistanceThreshold;
		Settings.EdgeDistanceScale = InEffect->EdgeDistanceScale;
		Settings.FilterDistanceScale = InEffect->FilterDistanceScale;
		Settings.FilterSize = InEffect->FilterSize;
		Settings.HistoryConvergenceTime = InEffect->HistoryConvergenceTime;
		Settings.HistoryWeightConvergenceTime = InEffect->HistoryWeightConvergenceTime;
	}

	/** exe 0x10ECB0E0 (ported in Port3240_PostPasses.cpp). */
	virtual UBOOL Render( UINT InDepthPriorityGroup, class FViewInfo& View, const FMatrix& CanvasTransform )
	{
		return Port3240_RenderAmbientOcclusion( InDepthPriorityGroup, View, Settings );
	}

	/** PORT3240: retail 0x10EBAF80 (vtable slot 3): the history pass reprojects with the previous frame's view transforms.
	    Same test as the history gate in 0x10ECB0E0 (dword_12370780 is always 1; dword_123DB9C0 = GIsTiledScreenshot). */
	virtual UBOOL RequiresPrevTransforms( const class FViewInfo& View ) const
	{
		extern UBOOL GIsTiledScreenshot;
		return Settings.HistoryConvergenceTime > 0.01f && !GIsTiledScreenshot;
	}
};

/** exe 0x10EBB1D0 (UObject slot 22): clamps every tweakable to the range the renderer supports. */
void UAmbientOcclusionEffect::PostEditChange( UProperty* PropertyThatChanged )
{
	Super::PostEditChange( PropertyThatChanged );

	SceneDPG = SDPG_World;
	OcclusionPower = Clamp( OcclusionPower, 0.0001f, 50.f );
	MinOcclusion = Clamp( MinOcclusion, 0.f, 1.f );
	OcclusionRadius = Max( OcclusionRadius, 0.f );
	OcclusionAttenuation = Clamp( OcclusionAttenuation, 1.f, 5000.f );
	EdgeDistanceThreshold = Clamp( EdgeDistanceThreshold, 0.f, 5000.f );
	EdgeDistanceScale = Clamp( EdgeDistanceScale, 0.f, 1.f );
	HaloDistanceThreshold = Clamp( HaloDistanceThreshold, 0.f, 5000.f );
	HaloOcclusion = Clamp( HaloOcclusion, 0.f, 100.f );
	HaloDistanceScale = Clamp( HaloDistanceScale, 0.f, 1.f );
	if( OcclusionFadeoutMinDistance >= 0.f )
	{
		OcclusionFadeoutMinDistance = Min( OcclusionFadeoutMinDistance, OcclusionFadeoutMaxDistance );
	}
	else
	{
		OcclusionFadeoutMinDistance = 0.f;
	}
	if( OcclusionFadeoutMinDistance <= OcclusionFadeoutMaxDistance )
	{
		OcclusionFadeoutMaxDistance = Min( OcclusionFadeoutMaxDistance, 262144.f );
	}
	else
	{
		OcclusionFadeoutMaxDistance = OcclusionFadeoutMinDistance;
	}
	FilterDistanceScale = Clamp( FilterDistanceScale, 1.f, 5000.f );
	FilterSize = Clamp( FilterSize, 0, 60 );
	HistoryConvergenceTime = Clamp( HistoryConvergenceTime, 0.f, 30.f );
	HistoryWeightConvergenceTime = Clamp( HistoryWeightConvergenceTime, 0.0001f, 30.f );
}

/** exe 0x10EBB120: no proxy when the world settings switch the effect off (FPostProcessSettings::bAllowAmbientOcclusion). */
FPostProcessSceneProxy* UAmbientOcclusionEffect::CreateSceneProxy( const FPostProcessSettings* WorldSettings )
{
	if( WorldSettings && !WorldSettings->bAllowAmbientOcclusion )
	{
		return NULL;
	}
	return new FAmbientOcclusionPostProcessSceneProxy( this );
}

/**
 * exe 0x10EB9AC0: shown when the view family is the deferred-clear (main) view family (flag at View->Family + 0x2C, the first flag of the 3240 family
 * constructor, bRealtimeUpdate) and UPostProcessEffect::IsShown (0x10EB8860) agrees, and the ambient occlusion system setting is on: the game
 * thread reads the setting itself (0x123DA2E4), the render thread its copy in the render thread settings (0x123DA43C).
 */
UBOOL UAmbientOcclusionEffect::IsShown( const FSceneView* View ) const
{
	const UBOOL bShown = View->Family->bRealtimeUpdate && Super::IsShown( View );
	if( !bShown )
	{
		return FALSE;
	}
	return IsInGameThread() ? GSystemSettings.bAllowAmbientOcclusion : GSystemSettings.RenderThreadSettings.bAllowAmbientOcclusion;
}

/** exe 0x10ED2CF0: no proxy when the world settings switch the sun scatter effect off (bEnableSunScatterEffect). */
FPostProcessSceneProxy* USunScatterEffect::CreateSceneProxy( const FPostProcessSettings* WorldSettings )
{
	if( bUseWorldSettings && ( WorldSettings == NULL || !WorldSettings->bEnableSunScatterEffect ) )
	{
		return NULL;
	}
	return new FSunScatterPostProcessSceneProxy( this, WorldSettings );
}

/** exe 0x10ED2020: the sun scatter system setting (0x123DA2EC) and UPostProcessEffect::IsShown. */
UBOOL USunScatterEffect::IsShown( const FSceneView* View ) const
{
	return GSystemSettings.bAllowSunScatter && Super::IsShown( View );
}

/*-----------------------------------------------------------------------------
	AEmitterPool (natives in the exe: exec wrappers 0x10A62C90 .. 0x10A631F0; members 0x10BC0790 .. 0x10BC1170).
	The pool keeps UParticleSystemComponents (PoolComponents = idle, ActiveComponents = in use) and the static mesh
	components / material instances that mesh emitters need (FreeSMComponents, FreeMatInstConsts) so spawning an
	effect does not create objects every time.
-----------------------------------------------------------------------------*/

/** Whether a pooled object is still usable: not unreachable and not pending kill. */
static FORCEINLINE UBOOL HxIsLiveObject( const UObject* Object )
{
	return !Object->HasAnyFlags( RF_Unreachable ) && !Object->IsPendingKill();
}

// PORT3240: retail 0x11C6C8AA: "Particle Pool Time" (cycle counter); scoped in the exe's pool functions 0x10BC0790, 0x10BC08B0, 0x10BC0A00, 0x10BC0B10, 0x10BC1050
DECLARE_CYCLE_STAT(TEXT("Particle Pool Time"),STAT_ParticlePoolTime,STATGROUP_Particles);

/** exe 0x10BC0A00: a free material instance owned by the pool, a new one when none is free and bCreateNewObject. */
UMaterialInstanceConstant* AEmitterPool::GetFreeMatInstConsts( UBOOL bCreateNewObject )
{
	SCOPE_CYCLE_COUNTER(STAT_ParticlePoolTime);
	UMaterialInstanceConstant* MIC = NULL;
	while( FreeMatInstConsts.Num() > 0 )
	{
		MIC = FreeMatInstConsts.Pop();
		if( MIC && MIC->GetOuter() == this && HxIsLiveObject( MIC ) )
		{
			return MIC;
		}
		MIC = NULL;
	}
	if( bCreateNewObject )
	{
		MIC = ConstructObject<UMaterialInstanceConstant>( UMaterialInstanceConstant::StaticClass(), this );
	}
	return MIC;
}

/** exe 0x10BC0790: a free static mesh component owned by the pool; new ones have decals and collision off. */
UStaticMeshComponent* AEmitterPool::GetFreeStaticMeshComponent( UBOOL bCreateNewObject )
{
	SCOPE_CYCLE_COUNTER(STAT_ParticlePoolTime);
	UStaticMeshComponent* SMC = NULL;
	while( FreeSMComponents.Num() > 0 )
	{
		SMC = FreeSMComponents.Pop();
		if( SMC && SMC->GetOuter() == this && HxIsLiveObject( SMC ) )
		{
			return SMC;
		}
		SMC = NULL;
	}
	if( bCreateNewObject )
	{
		SMC = ConstructObject<UStaticMeshComponent>( UStaticMeshComponent::StaticClass(), this );
		SMC->bAcceptsDecals = FALSE;
		SMC->CollideActors = FALSE;
		SMC->BlockActors = FALSE;
		SMC->BlockZeroExtent = FALSE;
		SMC->BlockNonZeroExtent = FALSE;
		SMC->BlockRigidBody = FALSE;
	}
	return SMC;
}

/** exe 0x10BC08B0: moves the pool's material instances of a mesh component back to the free list and clears the component's materials. */
void AEmitterPool::FreeMaterialInstanceConstants( UStaticMeshComponent* SMC )
{
	SCOPE_CYCLE_COUNTER(STAT_ParticlePoolTime);
	for( INT MaterialIndex = 0; MaterialIndex < SMC->Materials.Num(); MaterialIndex++ )
	{
		UMaterialInstanceConstant* MIC = Cast<UMaterialInstanceConstant>( SMC->Materials(MaterialIndex) );
		if( MIC && MIC->GetOuter() == this && HxIsLiveObject( MIC ) )
		{
			FreeMatInstConsts.AddItem( MIC );
		}
		SMC->Materials(MaterialIndex) = NULL;
	}
	SMC->Materials.Empty();
}

/** exe 0x10BC1050: moves the mesh components of a particle system to the free list (their materials first). */
void AEmitterPool::FreeStaticMeshComponents( UParticleSystemComponent* PSC )
{
	SCOPE_CYCLE_COUNTER(STAT_ParticlePoolTime);
	for( INT ComponentIndex = 0; ComponentIndex < PSC->SMComponents.Num(); ComponentIndex++ )
	{
		UStaticMeshComponent* SMC = PSC->SMComponents(ComponentIndex);
		if( SMC && SMC->GetOuter() == this && HxIsLiveObject( SMC ) )
		{
			FreeMaterialInstanceConstants( SMC );
			SMC->Materials.Empty();
			FreeSMComponents.AddItem( SMC );
		}
		PSC->SMComponents(ComponentIndex) = NULL;
	}
	PSC->SMComponents.Empty();
}

/**
 * exe 0x10BC1170: takes a finished component out of use: its mesh components are freed, its system detached and its
 * OnSystemFinished delegate cleared. 0x10E37370 = GParticleDataManager.RemoveParticleSystemComponent; the final 0x10BBC880 adds
 * PSC to PoolComponents (this+0x1C8, verified from the call).
 */
void AEmitterPool::ReturnToPool( UParticleSystemComponent* PSC )
{
	if( PSC && !PSC->IsPendingKill() )
	{
		extern FParticleDataManager GParticleDataManager;
		GParticleDataManager.RemoveParticleSystemComponent( PSC );
		FreeStaticMeshComponents( PSC );
		// PORT3240: retail 0x10BC119E - DetachFromAny (0x10BC2E50), so a component attached through its owner / a skeletal mesh is detached there.
		PSC->DetachFromAny();
		PSC->__OnSystemFinished__Delegate.Object = NULL;
		PSC->__OnSystemFinished__Delegate.FunctionName = NAME_None;
		PoolComponents.AddItem( PSC );
	}
}

/**
 * exe 0x10BC0B10: a component to play EmitterTemplate on: from the pool, else the oldest active one when MaxActiveEffects is
 * reached, else a new one made from PSCTemplate. The exe also removes the taken active component from the particle data manager
 * (0x10E37370) and, for a component whose template already matches, calls vtable +520 (RewindEmitterInstances) before KillParticlesForced.
 */
UParticleSystemComponent* AEmitterPool::GetPooledComponent( UParticleSystem* EmitterTemplate )
{
	SCOPE_CYCLE_COUNTER(STAT_ParticlePoolTime);
	UParticleSystemComponent* PSC = NULL;

	// a usable component from the pool
	while( PoolComponents.Num() > 0 )
	{
		PSC = PoolComponents.Pop();
		if( PSC && !PSC->IsPendingKill() )
		{
			break;
		}
		PSC = NULL;
	}

	if( PSC == NULL )
	{
		// forget destroyed active components
		for( INT ActiveIndex = 0; ActiveIndex < ActiveComponents.Num(); )
		{
			if( ActiveComponents(ActiveIndex) == NULL || ActiveComponents(ActiveIndex)->IsPendingKill() )
			{
				ActiveComponents.Remove( ActiveIndex );
			}
			else
			{
				ActiveIndex++;
			}
		}

		if( MaxActiveEffects > 0 && ActiveComponents.Num() >= MaxActiveEffects )
		{
			if( bLogPoolOverflow )
			{
				debugf( NAME_Warning, TEXT("Exceeded max active pooled emitters!") );
				if( bLogPoolOverflowList )
				{
					debugf( TEXT("Effect list:") );
					for( INT ListIndex = 0; ListIndex < MaxActiveEffects && ListIndex < ActiveComponents.Num(); ListIndex++ )
					{
						debugf( TEXT("%s"), *ActiveComponents(ListIndex)->GetFullName() );
					}
				}
			}

			// take the oldest active effect
			PSC = ActiveComponents(0);
			PSC->DeactivateSystem();
			extern FParticleDataManager GParticleDataManager;
			GParticleDataManager.RemoveParticleSystemComponent( PSC );
			if( PSC->__OnSystemFinished__Delegate.IsCallable( PSC ) )
			{
				if( PSC->__OnSystemFinished__Delegate.Object && PSC->__OnSystemFinished__Delegate.Object != this )
				{
					PSC->delegateOnSystemFinished( PSC );
				}
			}
			PSC->__OnSystemFinished__Delegate.Object = NULL;
			PSC->__OnSystemFinished__Delegate.FunctionName = NAME_None;
			ActiveComponents.Remove( 0 );
		}
		else if( PSCTemplate )
		{
			PSC = ConstructObject<UParticleSystemComponent>( PSCTemplate->GetClass(), this, NAME_None, 0, PSCTemplate );
		}
		else
		{
			debugf( NAME_Error, TEXT("%s is missing its PSCTemplate so it cannot spawn emitters!"), *GetName() );
			return NULL;
		}
	}

	if( PSC->Template == EmitterTemplate )
	{
		PSC->RewindEmitterInstances();
		PSC->KillParticlesForced();
		PSC->bJustAttached = TRUE;
		PSC->ActivateSystem();
	}
	else
	{
		PSC->ResetToDefaults();
		PSC->SetTemplate( EmitterTemplate );
	}
	ActiveComponents.AddItem( PSC );
	return PSC;
}

/*-----------------------------------------------------------------------------
	Small 3240 members of existing classes.
-----------------------------------------------------------------------------*/

/** exe 0x10CADBD0 (UFont vtable 0x11DDB408, slot 71): the height the font's size was authored for. */
FLOAT UFont::GetAuthoredViewportHeight( FLOAT ViewportHeight ) const
{
	return 600.f;
}

/** exe 0x10C32350: native wrapper of the (pure virtual) IsUIActive; Flags is optional and defaults to 0. */
void UUISceneClient::execIsUIActive( FFrame& Stack, RESULT_DECL )
{
	P_GET_INT_OPTX(Flags,0);
	P_FINISH;

	*(UBOOL*)Result = IsUIActive( Flags );
}
// (registered by UnEngine.cpp AUTOGENERATE_FUNCTION)

// UDynamicLightEnvironmentComponent::ForceUpdateLightEnvironment lives in DynamicLightEnvironmentComponent.cpp (that file owns the stats its header defines).

/**
 * exe 0x10F81D70 (ULensFlareComponent vtable 0x11EB5290, slot 128): flips bIsActive; when the primitive is in the scene
 * the new value is pushed to the scene proxy directly (0x110A7B00; the proxy only draws while active).
 */
extern void Port3240_LensFlareSetProxyActive( FPrimitiveSceneInfo* SceneInfo, UBOOL bIsActive );
void ULensFlareComponent::SetIsActive( UBOOL bInIsActive )
{
	if( bIsActive != bInIsActive )
	{
		bIsActive = bInIsActive;
		Port3240_LensFlareSetProxyActive( SceneInfo, bIsActive );
	}
}

/*-----------------------------------------------------------------------------
	Overrides whose exe body is a single jump (2026-11-25 vtable diff)
-----------------------------------------------------------------------------*/

// 0x10ED2000 / 0x10ED2010: vtable slots 7 / 22, jmp UObject::PostLoad / UObject::PostEditChange
void USunScatterEffect::PostLoad()
{
	Super::PostLoad();
}

void USunScatterEffect::PostEditChange( UProperty* PropertyThatChanged )
{
	Super::PostEditChange( PropertyThatChanged );
}

// 0x10CDD900 / 0x10CC8B30: vtable slots 88 / 91, jmp UUIAction::DeActivated / UUIAction::InitializeLinkedVariableValues
void UHuxleyUIAction_Animation::DeActivated()
{
	Super::DeActivated();
}

void UHuxleyUIAction_Animation::InitializeLinkedVariableValues()
{
	Super::InitializeLinkedVariableValues();
}
