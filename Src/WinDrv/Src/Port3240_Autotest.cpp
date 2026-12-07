/*=============================================================================
	Port3240_Autotest.cpp: in-process test driver for unattended runs.

	-AUTOTEST=<script>   (path without spaces)   [-AUTOTESTOUT=<dir>]   [-AUTOTESTTIMEOUT=<seconds, default 1200>]

	Everything happens inside the game process: keys, text and mouse clicks go straight to the viewport client, the mouse
	position the game sees is a fake one, screenshots are read back from the game's own back buffer. The game window is
	never activated, sits off-screen with no taskbar button (WinViewport.cpp / UnVcWin32.cpp), and the real keyboard,
	mouse, cursor and cursor clip are never touched -- so a run cannot disturb whoever is using the PC.

	Script: one command per line, '#' comments, blank lines ignored.
		wait <seconds>
		waitlog <timeout> <text>     wait until a log line logged after the previous waitlog match contains <text>;
		                             FAIL (shot + quit) on timeout. "waitlog?" continues instead of failing.
		key <KeyName> [hold]         press, hold (default 0.1 s), release. Names are UE3 key names: I, Enter, Tab, Escape, W ...
		type <text>                  InputChar for every character of the rest of the line
		move <x> <y>                 fake mouse position (client pixels)
		click <x> <y> [Right]        move + mouse button press/release
		look <dx> <dy>               raw mouse axis deltas (camera)
		exec <console command>       through the first local player (falls back to GEngine)
		shot <name>                  <out dir>/<name>.bmp from the back buffer
		fps <seconds>                measure the frame rate (logs "AUTOTEST: fps N")
		ui <0|1>                     stop / resume ticking and rendering the UI scenes (GTickAndRenderUI; for A/B of UI blending)
		hide <path substring>        SetVisibility(FALSE) on every live UI widget whose path name contains the text (UI layer bisecting)
		log <text>                   marker in the log
		quit                         "AUTOTEST: DONE" and exit
	Every step logs "AUTOTEST: ..." so the host script can follow along in Launch.log.
=============================================================================*/

#include "WinDrv.h"
#if PORT3240_TESTHOOKS
#include "EngineUserInterfaceClasses.h"
#include "EngineUIPrivateClasses.h"
#include "EngineAnimClasses.h"
extern INT GPort3240ScriptTrace;	// Core UnCorSc.cpp (TEMP diag)

/** The real window gets WM_KEYDOWN and TranslateMessage adds a WM_CHAR for these keys (the retail harness posts WM_KEYDOWN, so retail
	sees both); the autotest injects through the viewport client directly, so add the character the same way. */
static void Port3240_AutotestTranslatedChar( FViewportClient* Client, FViewport* Viewport, FName Key )
{
	TCHAR Ch = 0;
	if ( Key == KEY_Enter ) Ch = TEXT('');
	else if ( Key == KEY_Tab ) Ch = TEXT('	');
	else if ( Key == KEY_Escape ) Ch = 27;
	else if ( Key == KEY_BackSpace ) Ch = TEXT('');
	if ( Ch ) Client->InputChar( Viewport, 0, Ch );
}
extern UBOOL GTickAndRenderUI;		// UnPlayer.cpp (TOGGLEUI)

extern UBOOL appPort3240IsAutotest();
FIntPoint GPort3240AutotestMouse(400, 300);

void Port3240_StartProfiler( FLOAT Seconds );	// profile <seconds> (end of file)
extern volatile LONG GPort3240DrawStats[6];	// D3D9Commands.cpp (PORT3240 TEMP drawstats)
extern volatile LONG GPort3240FrameTrace;
void Port3240_D3DStatsReport();

namespace
{
	/** Collects every log line so waitlog can search lines logged after its cursor. */
	class FAutotestLogTap : public FOutputDevice
	{
	public:
		FAutotestLogTap()	{ InitializeCriticalSection(&Lock); }
		virtual void Serialize( const TCHAR* V, EName Event )
		{
			if ( appStrncmp(V, TEXT("AUTOTEST:"), 9) == 0 ) return;	// our own echo ("> waitlog ... <text>") must not match
			EnterCriticalSection(&Lock);
			new(Lines) FString(V);
			LeaveCriticalSection(&Lock);
		}
		/** Index of the first line at or after Start that contains Text, or INDEX_NONE. */
		INT Find( INT Start, const FString& Text )
		{
			INT Found = INDEX_NONE;
			EnterCriticalSection(&Lock);
			for ( INT i = Start; i < Lines.Num(); i++ )
			{
				if ( appStrstr(*Lines(i), *Text) != NULL ) { Found = i; break; }
			}
			LeaveCriticalSection(&Lock);
			return Found;
		}
	private:
		CRITICAL_SECTION Lock;
		TArray<FString> Lines;
	};

	struct FPendingRelease
	{
		FName Key;
		DOUBLE Time;
		UBOOL bPress;		// TRUE: a delayed press (click waits a few frames after the move so the UI sees the hover)
	};

	struct FAutotest
	{
		UBOOL bLoaded;
		UBOOL bFinished;
		TArray<FString> Commands;
		INT Next;
		FString OutDir;
		DOUBLE StartTime;
		DOUBLE Timeout;
		DOUBLE BusyUntil;				// plain wait / settle time after an action
		FString WaitText;				// active waitlog
		DOUBLE WaitDeadline;
		UBOOL bWaitOptional;
		INT LogCursor;
		INT FailCount;
		TArray<FPendingRelease> Releases;
		FAutotestLogTap* Tap;
		INT FpsFrames;					// fps <seconds>: frames counted since FpsStart (-1 = not measuring)
		DOUBLE FpsStart, FpsEnd;

		FAutotest() : bLoaded(FALSE), bFinished(FALSE), Next(0), StartTime(0), Timeout(1200), BusyUntil(0), WaitDeadline(0),
			bWaitOptional(FALSE), LogCursor(0), FailCount(0), Tap(NULL), FpsFrames(-1), FpsStart(0), FpsEnd(0) {}
	};
	FAutotest GAutotest;

	void Say( const TCHAR* Fmt, const FString& A )
	{
		debugf( NAME_Log, Fmt, *A );
		GLog->Flush();
	}

	void SaveShot( FViewport* Viewport, const FString& Name )
	{
		TArray<FColor> Colors;
		const INT W = Viewport->GetSizeX(), H = Viewport->GetSizeY();
		if ( !Viewport->ReadPixels(Colors) || Colors.Num() < W * H )
		{
			Say( TEXT("AUTOTEST: shot %s FAILED (ReadPixels)"), Name );
			return;
		}
		const INT RowBytes = (W * 3 + 3) & ~3;
		TArray<BYTE> File;
		File.AddZeroed( 54 + RowBytes * H );
		BYTE* P = &File(0);
		*(WORD*)(P + 0) = 0x4D42; *(DWORD*)(P + 2) = File.Num(); *(DWORD*)(P + 10) = 54;
		*(DWORD*)(P + 14) = 40; *(INT*)(P + 18) = W; *(INT*)(P + 22) = H; *(WORD*)(P + 26) = 1; *(WORD*)(P + 28) = 24;
		*(DWORD*)(P + 34) = RowBytes * H;
		for ( INT Y = 0; Y < H; Y++ )
		{
			BYTE* Row = P + 54 + (H - 1 - Y) * RowBytes;		// bottom-up
			for ( INT X = 0; X < W; X++ )
			{
				const FColor& C = Colors(Y * W + X);
				Row[X * 3 + 0] = C.B; Row[X * 3 + 1] = C.G; Row[X * 3 + 2] = C.R;
			}
		}
		const FString Path = GAutotest.OutDir * (Name + TEXT(".bmp"));
		if ( appSaveArrayToFile(File, *Path) )	Say( TEXT("AUTOTEST: shot %s"), Path );
		else									Say( TEXT("AUTOTEST: shot %s FAILED (write)"), Path );
	}

	void Finish( const FString& Result )
	{
		GAutotest.bFinished = TRUE;
		Say( TEXT("AUTOTEST: %s"), Result );
		GLog->Flush();
		appRequestExit( TRUE );
	}

	void Fail( FViewport* Viewport, const FString& Why )
	{
		Say( TEXT("AUTOTEST: FAIL %s"), Why );
		SaveShot( Viewport, FString::Printf(TEXT("fail-%02d"), ++GAutotest.FailCount) );
		Finish( TEXT("DONE (failed)") );
	}

	void Load()
	{
		GAutotest.bLoaded = TRUE;
		FString Script;
		Parse( appCmdLine(), TEXT("AUTOTEST="), Script );
		FString Text;
		if ( !appLoadFileToString(Text, *Script) )
		{
			Say( TEXT("AUTOTEST: cannot read script %s"), Script );
			GAutotest.bFinished = TRUE;
			return;
		}
		Text = Text.Replace( TEXT("\r"), TEXT("") );		// scripts may have CRLF line ends (a trailing \r broke waitlog)
		Text.ParseIntoArray( &GAutotest.Commands, TEXT("\n"), TRUE );
		if ( !Parse(appCmdLine(), TEXT("AUTOTESTOUT="), GAutotest.OutDir) )
		{
			INT Slash = Max( Script.InStr(TEXT("\\"), TRUE), Script.InStr(TEXT("/"), TRUE) );
			GAutotest.OutDir = Slash >= 0 ? Script.Left(Slash) : FString(TEXT("."));
		}
		GFileManager->MakeDirectory( *GAutotest.OutDir, TRUE );
		INT Timeout = 1200;
		Parse( appCmdLine(), TEXT("AUTOTESTTIMEOUT="), Timeout );
		GAutotest.Timeout = Timeout;
		GAutotest.StartTime = appSeconds();
		GAutotest.Tap = new FAutotestLogTap;
		GLog->AddOutputDevice( GAutotest.Tap );
		Say( TEXT("AUTOTEST: script %s"), Script );
	}

	/** Runs one command. Returns FALSE when it leaves the driver waiting (later commands run on later ticks). */
	UBOOL Run( const FString& Line, FViewport* Viewport, FViewportClient* Client )
	{
		FString Cmd = Line, Rest;
		const INT Space = Line.InStr(TEXT(" "));
		if ( Space >= 0 ) { Cmd = Line.Left(Space); Rest = Line.Mid(Space + 1); }
		Rest = Rest.Trim().TrimTrailing();
		TArray<FString> Args;
		Rest.ParseIntoArray( &Args, TEXT(" "), TRUE );
		const DOUBLE Now = appSeconds();
		Say( TEXT("AUTOTEST: > %s"), Line );

		if ( Cmd == TEXT("wait") )
		{
			GAutotest.BusyUntil = Now + appAtof(*Rest);
			return FALSE;
		}
		if ( Cmd == TEXT("waitlog") || Cmd == TEXT("waitlog?") )
		{
			const INT Space2 = Rest.InStr(TEXT(" "));
			GAutotest.WaitDeadline = Now + appAtof(*Rest.Left(Space2));
			GAutotest.WaitText = Rest.Mid(Space2 + 1);
			GAutotest.bWaitOptional = Cmd == TEXT("waitlog?");
			return FALSE;
		}
		if ( Cmd == TEXT("key") && Args.Num() >= 1 )
		{
			const FName Key( *Args(0) );
			const FLOAT Hold = Args.Num() >= 2 ? appAtof(*Args(1)) : 0.1f;
			Client->InputKey( Viewport, 0, Key, IE_Pressed );
			Port3240_AutotestTranslatedChar( Client, Viewport, Key );
			FPendingRelease R; R.Key = Key; R.Time = Now + Hold; R.bPress = FALSE;
			GAutotest.Releases.AddItem(R);
			GAutotest.BusyUntil = Now + Hold + 0.3;
			return FALSE;
		}
		if ( (Cmd == TEXT("keydown") || Cmd == TEXT("keyup")) && Args.Num() >= 1 )	// chords, like the retail harness
		{
			Client->InputKey( Viewport, 0, FName(*Args(0)), Cmd == TEXT("keydown") ? IE_Pressed : IE_Released );
			if ( Cmd == TEXT("keydown") ) Port3240_AutotestTranslatedChar( Client, Viewport, FName(*Args(0)) );
			GAutotest.BusyUntil = Now + 0.1;
			return FALSE;
		}
		if ( Cmd == TEXT("type") )
		{
			for ( INT i = 0; i < Rest.Len(); i++ )
			{
				Client->InputChar( Viewport, 0, Rest[i] );
			}
			GAutotest.BusyUntil = Now + 0.3;
			return FALSE;
		}
		if ( (Cmd == TEXT("move") || Cmd == TEXT("click")) && Args.Num() >= 2 )
		{
			GPort3240AutotestMouse = FIntPoint( appAtoi(*Args(0)), appAtoi(*Args(1)) );
			Client->MouseMove( Viewport, GPort3240AutotestMouse.X, GPort3240AutotestMouse.Y );
			if ( Cmd == TEXT("click") )
			{
				const FName Button = (Args.Num() >= 3 && Args(2) == TEXT("Right")) ? KEY_RightMouseButton : KEY_LeftMouseButton;
				FPendingRelease P; P.Key = Button; P.Time = Now + 0.3; P.bPress = TRUE;
				FPendingRelease R; R.Key = Button; R.Time = Now + 0.45; R.bPress = FALSE;
				GAutotest.Releases.AddItem(P);
				GAutotest.Releases.AddItem(R);
				GAutotest.BusyUntil = Now + 0.9;
				return FALSE;
			}
			GAutotest.BusyUntil = Now + 0.2;
			return FALSE;
		}
		if ( Cmd == TEXT("look") && Args.Num() >= 2 )
		{
			Client->InputAxis( Viewport, 0, KEY_MouseX, appAtof(*Args(0)), 0.016f );
			Client->InputAxis( Viewport, 0, KEY_MouseY, appAtof(*Args(1)), 0.016f );
			return TRUE;
		}
		if ( Cmd == TEXT("exec") )
		{
			UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
			if ( GameEngine && GameEngine->GamePlayers.Num() && GameEngine->GamePlayers(0) && GameEngine->GamePlayers(0)->Exec(*Rest, *GLog) ) {}
			else if ( GEngine ) { GEngine->Exec( *Rest, *GLog ); }
			GAutotest.BusyUntil = Now + 0.3;
			return FALSE;
		}
		if ( Cmd == TEXT("shot") )
		{
			SaveShot( Viewport, Rest.Len() ? Rest : FString(TEXT("shot")) );
			return TRUE;
		}
		if ( Cmd == TEXT("dumpsettings") )
		{
			// the same view as the retail harness' "dumpmem 123DA2B0 100": vtable pointer then the FSystemSettingsData dwords
			const DWORD* P = (const DWORD*)&GSystemSettings;
			for ( INT i = 0; i < 100; i += 8 )
			{
				FString Line = FString::Printf( TEXT("AUTOTEST: mem [%3d]:"), i );
				for ( INT j = i; j < i + 8 && j < 100; j++ ) Line += FString::Printf( TEXT(" %08x"), P[j] );
				debugf( NAME_Log, *Line );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("hide") && Rest.Len() )
		{
			INT Count = 0;
			for ( TObjectIterator<UUIScreenObject> It; It; ++It )
			{
				if ( !It->IsTemplate() && It->GetPathName().InStr( *Rest ) != INDEX_NONE )
				{
					It->eventSetVisibility( FALSE );
					Count++;
				}
			}
			debugf( NAME_Log, TEXT("AUTOTEST: hid %i widgets matching '%s'"), Count, *Rest );
			return TRUE;
		}
		if ( Cmd == TEXT("propat") && Args.Num() >= 2 )	// PORT3240 TEMP: propat <ClassName> <offset> -> properties of GEngine covering that byte
		{
			const INT Off = appAtoi(*Args(1));
			for ( TFieldIterator<UProperty> P(GEngine->GetClass()); P; ++P )
			{
				if ( P->Offset <= Off && Off < P->Offset + P->ElementSize * P->ArrayDim )
				{
					debugf( NAME_Log, TEXT("AUTOTEST: propat %d = %s.%s (offset %d size %d)"), Off, *P->GetOwnerClass()->GetName(), *P->GetName(), P->Offset, P->ElementSize );
				}
			}
			return TRUE;
		}
		if ( Cmd == TEXT("actors") && Args.Num() )	// PORT3240 TEMP: actors whose class name contains the argument
		{
			for ( FActorIterator It; It; ++It )
			{
				AActor* A = *It;
				if ( A && A->GetClass()->GetName().InStr(Args(0)) != INDEX_NONE )
					debugf( NAME_Log, TEXT("AUTOTEST: actor %s loc %.0f %.0f %.0f hidden %d phys %d base %s ctrl %s vel %.0f %.0f %.0f accel %.0f %.0f"), *A->GetPathName(), A->Location.X, A->Location.Y, A->Location.Z, (INT)A->bHidden, (INT)A->Physics, A->Base ? *A->Base->GetName() : TEXT("-"), (A->GetAPawn() && A->GetAPawn()->Controller) ? *A->GetAPawn()->Controller->GetName() : TEXT("-"), A->Velocity.X, A->Velocity.Y, A->Velocity.Z, A->Acceleration.X, A->Acceleration.Y );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("props") && Args.Num() )	// PORT3240 TEMP: property offsets of a class (layout mapping against exe offsets)
		{
			UClass* C = FindObject<UClass>(ANY_PACKAGE, *Args(0));
			if ( Args(0) == TEXT("ULinker") ) debugf( NAME_Log, TEXT("AUTOTEST: linker Summary %d NameMap %d ImportMap %d ExportMap %d sizeofSummary %d"), (INT)STRUCT_OFFSET(ULinker, Summary), (INT)STRUCT_OFFSET(ULinker, NameMap), (INT)STRUCT_OFFSET(ULinker, ImportMap), (INT)STRUCT_OFFSET(ULinker, ExportMap), (INT)sizeof(FPackageFileSummary) );
			for ( TFieldIterator<UProperty> It(C); C && It; ++It )
			{
				UBoolProperty* B = Cast<UBoolProperty>(*It);
				debugf( NAME_Log, TEXT("AUTOTEST: prop %s.%s off %d (0x%X) size %d mask %08X"), *It->GetOwnerClass()->GetName(), *It->GetName(), It->Offset, It->Offset, It->ElementSize * It->ArrayDim, B ? B->BitMask : 0 );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("levels") )	// PORT3240 TEMP: streaming level states of the current world
		{
			AWorldInfo* WI = GWorld ? GWorld->GetWorldInfo() : NULL;
			for ( INT i = 0; WI && i < WI->StreamingLevels.Num(); i++ )
			{
				ULevelStreaming* L = WI->StreamingLevels(i);
				if ( L ) debugf( NAME_Log, TEXT("AUTOTEST: level %s (%s) load %d vis %d loaded %d isvis %d"), *L->PackageName.ToString(), *L->GetClass()->GetName(), (INT)L->bShouldBeLoaded, (INT)L->bShouldBeVisible, L->LoadedLevel != NULL, (INT)L->bIsVisible );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("scripttrace") )	// PORT3240 TEMP: log the next N script function executions (Core UnCorSc.cpp)
		{
			GPort3240ScriptTrace = Args.Num() ? appAtoi(*Args(0)) : 0;
			return TRUE;
		}
		if ( Cmd == TEXT("findfunc") && Args.Num() )	// PORT3240 TEMP: every UFunction with that name (outer class, flags)
		{
			for ( TObjectIterator<UFunction> It; It; ++It )
			{
				if ( appStricmp(*It->GetName(), *Args(0)) == 0 )
				{
					debugf( NAME_Log, TEXT("AUTOTEST: func %s flags %08X native %d"), *It->GetPathName(), It->FunctionFlags, (INT)(It->FunctionFlags & FUNC_Native) );
				}
			}
			return TRUE;
		}
		if ( Cmd == TEXT("uitree") )		// PORT3240 TEMP: recursive widget dump of every active scene (state, opacity, bounds, anim)
		{
			UGameUISceneClient* SC = Cast<UGameUISceneClient>(UUIRoot::GetSceneClient());
			if ( SC )
			{
				struct FLocal
				{
					static void Dump( UUIScreenObject* W, INT Depth )
					{
						UUIObject* O = Cast<UUIObject>(W);
						UUIState* St = W->GetCurrentState();
						FString Anim;
						if ( O ) for ( INT a = 0; a < O->AnimStack.Num(); a++ ) Anim += FString::Printf( TEXT(" anim[%s t%.2f play%d loop%d]"), O->AnimStack(a).SeqRef ? *O->AnimStack(a).SeqRef->SeqName.ToString() : TEXT("?"), O->AnimStack(a).AnimTime, (INT)O->AnimStack(a).bIsPlaying, (INT)O->AnimStack(a).bIsLooping );
						debugf( NAME_Log, TEXT("AUTOTEST: ui %*s%s (%s) hidden %d vis %d op %.3f state %s bounds %.1f,%.1f-%.1f,%.1f%s"), Depth*2, TEXT(""), *W->GetName(), *W->GetClass()->GetName(),
							(INT)W->IsHidden(), (INT)W->eventIsVisibleObject(), W->Opacity, St ? *St->GetClass()->GetName() : TEXT("-"),
							O ? O->RenderBounds[0] : 0.f, O ? O->RenderBounds[1] : 0.f, O ? O->RenderBounds[2] : 0.f, O ? O->RenderBounds[3] : 0.f, *Anim );
						if ( UUIImage* Img = Cast<UUIImage>(W) )
						{
							UUIComp_DrawImage* IC = Img->ImageComponent;
							if ( IC )
							{
								const FUIImageStyleOverride& SO = IC->StyleCustomization;
								const DWORD Bits = *(const DWORD*)((const BYTE*)&SO.Formatting[1] + sizeof(FUIImageAdjustmentData));
								USurface* Surf = IC->ImageRef ? IC->ImageRef->ImageTexture : NULL;
								UUIStyle* ImgStyle = IC->ImageStyle.GetResolvedStyle();
								debugf( NAME_Log, TEXT("AUTOTEST: ui %*s  img %s style %s color %.2f,%.2f,%.2f,%.2f op %.2f coords %.1f,%.1f,%.1f,%.1f bits %x"), Depth*2, TEXT(""),
									Surf ? *Surf->GetPathName() : TEXT("None"), ImgStyle ? *ImgStyle->GetPathName() : TEXT("None"),
									SO.DrawColor.R, SO.DrawColor.G, SO.DrawColor.B, SO.DrawColor.A, SO.Opacity, SO.Coordinates.U, SO.Coordinates.V, SO.Coordinates.UL, SO.Coordinates.VL, Bits );
							}
						}
						for ( INT c = 0; c < W->Children.Num(); c++ ) if ( W->Children(c) ) Dump( W->Children(c), Depth + 1 );
					}
				};
				for ( INT i = 0; i < SC->ActiveScenes.Num(); i++ ) FLocal::Dump( SC->ActiveScenes(i), 0 );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("scrollbars") )	// PORT3240 TEMP: every visible scrollbar: owner chain, bounds, docking, buttons
		{
			for ( TObjectIterator<UUIScrollbar> It; It; ++It )
			{
				UUIScrollbar* S = *It;
				if ( S->HasAnyFlags(RF_ClassDefaultObject) || !S->GetScene() || S->IsHidden() || S->RenderBounds[2] <= S->RenderBounds[0] ) continue;
				debugf( NAME_Log, TEXT("AUTOTEST: scrollbar %s bounds %.1f,%.1f-%.1f,%.1f orient %d corner %d barwidth %.2f(%d) buttons %.2f(%d)"), *S->GetWidgetPathName(),
					S->RenderBounds[0], S->RenderBounds[1], S->RenderBounds[2], S->RenderBounds[3], S->ScrollbarOrientation, (INT)S->bAddCornerPadding,
					S->BarWidth.Value, S->BarWidth.ScaleType, S->ButtonsExtent.Value, S->ButtonsExtent.ScaleType );
				for ( INT f = 0; f < 4; f++ )
				{
					UUIScreenObject* T = S->DockTargets.GetDockTarget((EUIWidgetFace)f);
					debugf( NAME_Log, TEXT("AUTOTEST:   face %d dock %s face %d pad %.2f"), f,
						T ? *T->GetName() : TEXT("-"), (INT)S->DockTargets.GetDockFace((EUIWidgetFace)f), S->DockTargets.GetDockPadding((EUIWidgetFace)f) );
				}
				UUIObject* O = Cast<UUIObject>(S->GetParent());
				if ( O ) debugf( NAME_Log, TEXT("AUTOTEST:   parent %s class %s bounds %.1f,%.1f-%.1f,%.1f"), *O->GetName(), *O->GetClass()->GetName(), O->RenderBounds[0], O->RenderBounds[1], O->RenderBounds[2], O->RenderBounds[3] );
				if ( S->IncrementButton ) debugf( NAME_Log, TEXT("AUTOTEST:   inc %.1f,%.1f-%.1f,%.1f hidden %d"), S->IncrementButton->RenderBounds[0], S->IncrementButton->RenderBounds[1], S->IncrementButton->RenderBounds[2], S->IncrementButton->RenderBounds[3], (INT)S->IncrementButton->IsHidden() );
				if ( S->DecrementButton ) debugf( NAME_Log, TEXT("AUTOTEST:   dec %.1f,%.1f-%.1f,%.1f hidden %d"), S->DecrementButton->RenderBounds[0], S->DecrementButton->RenderBounds[1], S->DecrementButton->RenderBounds[2], S->DecrementButton->RenderBounds[3], (INT)S->DecrementButton->IsHidden() );
			}
			return TRUE;
		}
		if ( Cmd == TEXT("animdump") )		// PORT3240 TEMP: every skeletal mesh's anim tree nodes (class, name, weight, sequence state)
		{
			for ( TObjectIterator<USkeletalMeshComponent> It; It; ++It )
			{
				USkeletalMeshComponent* Comp = *It;
				if ( !Comp->IsAttached() || !Comp->Animations || !Comp->SkeletalMesh ) continue;
				debugf( NAME_Log, TEXT("AUTOTEST: anim comp %s mesh %s owner %s"), *Comp->GetPathName(), *Comp->SkeletalMesh->GetName(), Comp->GetOwner() ? *Comp->GetOwner()->GetName() : TEXT("None") );
				TArray<UAnimNode*> Nodes;
				Comp->Animations->GetNodes( Nodes );
				for ( INT n = 0; n < Nodes.Num(); n++ )
				{
					UAnimNode* N = Nodes(n);
					FString Extra;
					if ( UAnimNodeSequence* Seq = Cast<UAnimNodeSequence>(N) )
					{
						Extra = FString::Printf( TEXT(" seq %s rate %.3f playing %d loop %d time %.3f len %.3f"), *Seq->AnimSeqName.ToString(), Seq->Rate, (INT)Seq->bPlaying, (INT)Seq->bLooping, Seq->CurrentTime, Seq->AnimSeq ? Seq->AnimSeq->SequenceLength : -1.f );
					}
					if ( UAnimNodeAimOffset* Aim = Cast<UAnimNodeAimOffset>(N) )
					{
						Extra += FString::Printf( TEXT(" aim %.3f %.3f"), Aim->Aim.X, Aim->Aim.Y );
					}
					if ( UAnimNodeBlendBase* Blend = Cast<UAnimNodeBlendBase>(N) )
					{
						for ( INT c = 0; c < Blend->Children.Num(); c++ ) Extra += FString::Printf( TEXT(" [%s %.3f]"), *Blend->Children(c).Name.ToString(), Blend->Children(c).Weight );
					}
					// numeric properties declared below UAnimNodeBlendBase / UAnimNodeSequence (Huxley node state)
					for ( TFieldIterator<UProperty> P(N->GetClass()); P; ++P )
					{
						UClass* Owner = P->GetOwnerClass();
						if ( Owner == UAnimNode::StaticClass() || Owner == UAnimNodeBlendBase::StaticClass() || Owner == UAnimNodeSequence::StaticClass() || Owner == UObject::StaticClass() ) continue;
						BYTE* Addr = (BYTE*)N + P->Offset;
						if ( P->IsA(UFloatProperty::StaticClass()) ) Extra += FString::Printf( TEXT(" %s=%.3f"), *P->GetName(), *(FLOAT*)Addr );
						else if ( P->IsA(UIntProperty::StaticClass()) ) Extra += FString::Printf( TEXT(" %s=%d"), *P->GetName(), *(INT*)Addr );
						else if ( P->IsA(UBoolProperty::StaticClass()) ) Extra += FString::Printf( TEXT(" %s=%d"), *P->GetName(), (*(DWORD*)Addr & ((UBoolProperty*)*P)->BitMask) ? 1 : 0 );
						else if ( P->IsA(UStructProperty::StaticClass()) && P->ElementSize == 8 ) Extra += FString::Printf( TEXT(" %s=(%.3f,%.3f)"), *P->GetName(), ((FLOAT*)Addr)[0], ((FLOAT*)Addr)[1] );
					}
					debugf( NAME_Log, TEXT("AUTOTEST:   %s %s w %.3f%s"), *N->GetClass()->GetName(), *N->NodeName.ToString(), N->NodeTotalWeight, *Extra );
				}
			}
			return TRUE;
		}
		if ( Cmd == TEXT("ui") )
		{
			GTickAndRenderUI = Args.Num() ? appAtoi(*Args(0)) != 0 : !GTickAndRenderUI;
			return TRUE;
		}
		if ( Cmd == TEXT("d3dstats") )		// PORT3240 TEMP: D3D9 calls per frame since the last d3dstats (needs -D3DSTATS)
		{
			Port3240_D3DStatsReport();
			return TRUE;
		}
		if ( Cmd == TEXT("frametrace") )		// PORT3240 TEMP: log every draw of the next frame (D3D9Commands.cpp)
		{
			GPort3240FrameTrace = 2;
			return TRUE;
		}
		if ( Cmd == TEXT("drawstats") )		// PORT3240 TEMP: per-frame D3D9 draw calls since the last drawstats
		{
			const LONG Frames = Max<LONG>( 1, GPort3240DrawStats[5] );
			debugf( TEXT("AUTOTEST: drawstats frames %d per frame: DP %.1f DIP %.1f DPUP %.1f DIPUP %.1f prims %.0f"), (INT)GPort3240DrawStats[5],
				(FLOAT)GPort3240DrawStats[0]/Frames, (FLOAT)GPort3240DrawStats[1]/Frames, (FLOAT)GPort3240DrawStats[2]/Frames, (FLOAT)GPort3240DrawStats[3]/Frames, (FLOAT)GPort3240DrawStats[4]/Frames );
			for ( INT i = 0; i < 6; i++ ) GPort3240DrawStats[i] = 0;
			return TRUE;
		}
		if ( Cmd == TEXT("profile") )
		{
			Port3240_StartProfiler( Args.Num() ? appAtof(*Args(0)) : 5.f );
			return TRUE;
		}
		if ( Cmd == TEXT("fps") )
		{
			GAutotest.FpsFrames = 0;
			GAutotest.FpsStart = Now;
			GAutotest.FpsEnd = Now + (Args.Num() ? appAtof(*Args(0)) : 5.0);
			return FALSE;
		}
		if ( Cmd == TEXT("log") )
		{
			return TRUE;
		}
		if ( Cmd == TEXT("quit") )
		{
			Finish( TEXT("DONE") );
			return FALSE;
		}
		Say( TEXT("AUTOTEST: unknown command %s"), Line );
		return TRUE;
	}
}

void appPort3240AutotestTick( FViewport* Viewport, FViewportClient* ViewportClient, FLOAT DeltaTime )
{
	if ( !appPort3240IsAutotest() || GAutotest.bFinished || !Viewport || !ViewportClient )
	{
		return;
	}
	if ( !GAutotest.bLoaded )
	{
		// same start as the retail harness fake cursor (client-dll Autotest.cpp g_fakeCursor) so A/B screenshots match
		GPort3240AutotestMouse = FIntPoint( 400, 300 );
		Load();
		if ( GAutotest.bFinished ) return;
	}
	const DOUBLE Now = appSeconds();

	if ( GAutotest.FpsFrames >= 0 )
	{
		GAutotest.FpsFrames++;
		if ( Now < GAutotest.FpsEnd )
		{
			return;
		}
		const DOUBLE Span = Now - GAutotest.FpsStart;
		debugf( NAME_Log, TEXT("AUTOTEST: fps %.1f (%i frames in %.2f s)"), GAutotest.FpsFrames / Span, GAutotest.FpsFrames, Span );
		GAutotest.FpsFrames = -1;
	}

	for ( INT i = 0; i < GAutotest.Releases.Num(); )		// in order: a click's press comes before its release
	{
		if ( Now >= GAutotest.Releases(i).Time )
		{
			ViewportClient->InputKey( Viewport, 0, GAutotest.Releases(i).Key, GAutotest.Releases(i).bPress ? IE_Pressed : IE_Released );
			GAutotest.Releases.Remove(i);
			continue;
		}
		i++;
	}
	if ( Now - GAutotest.StartTime > GAutotest.Timeout )
	{
		Fail( Viewport, TEXT("overall timeout") );
		return;
	}
	if ( GAutotest.WaitText.Len() )
	{
		const INT Found = GAutotest.Tap->Find( GAutotest.LogCursor, GAutotest.WaitText );
		if ( Found != INDEX_NONE )
		{
			GAutotest.LogCursor = Found + 1;
			Say( TEXT("AUTOTEST: seen \"%s\""), GAutotest.WaitText );
			GAutotest.WaitText.Empty();
		}
		else if ( Now > GAutotest.WaitDeadline )
		{
			const FString What = GAutotest.WaitText;
			GAutotest.WaitText.Empty();
			if ( !GAutotest.bWaitOptional )
			{
				Fail( Viewport, FString::Printf(TEXT("timeout waiting for \"%s\""), *What) );
				return;
			}
			Say( TEXT("AUTOTEST: (optional) not seen \"%s\""), What );
		}
		else
		{
			return;
		}
	}
	if ( Now < GAutotest.BusyUntil )
	{
		return;
	}
	while ( GAutotest.Next < GAutotest.Commands.Num() && !GAutotest.bFinished )
	{
		FString Line = GAutotest.Commands(GAutotest.Next++).Trim().TrimTrailing();
		if ( Line.Len() == 0 || Line[0] == '#' ) continue;
		if ( !Run(Line, Viewport, ViewportClient) ) return;
	}
	if ( !GAutotest.bFinished && GAutotest.Next >= GAutotest.Commands.Num() && GAutotest.Releases.Num() == 0 )
	{
		Finish( TEXT("DONE (end of script)") );
	}
}


/*-----------------------------------------------------------------------------
	profile <seconds>: statistical profiler (autotest only). A sampler thread suspends every other thread of the process ~1000 times a
	second, records its EIP, and at the end logs, for the busiest threads, the functions their samples fell in (dbghelp + PDB).
-----------------------------------------------------------------------------*/
#include <tlhelp32.h>
#include <dbghelp.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dbghelp.lib")

static DWORD WINAPI Port3240ProfilerThread( LPVOID Param )
{
	const DWORD DurationMs = (DWORD)(PTRINT)Param;
	const DWORD Self = GetCurrentThreadId();
	const DWORD Pid = GetCurrentProcessId();
	TMap<DWORD, TMap<DWORD, INT> > Samples;		// thread id -> (eip -> count)
	const DWORD ExeBase = (DWORD)(PTRINT)GetModuleHandleW( NULL );
	const DWORD ExeEnd = ExeBase + ((IMAGE_NT_HEADERS*)(ExeBase + ((IMAGE_DOS_HEADER*)ExeBase)->e_lfanew))->OptionalHeader.SizeOfImage;
	timeBeginPeriod( 1 );
	const DWORD Start = GetTickCount();
	TArray<DWORD> ThreadIds;
	TArray<HANDLE> Handles;
	DWORD LastRefresh = 0;
	while( GetTickCount() - Start < DurationMs )
	{
		if( GetTickCount() - LastRefresh > 500 )
		{
			for( INT i = 0; i < Handles.Num(); i++ ) CloseHandle( Handles(i) );
			Handles.Empty(); ThreadIds.Empty();
			HANDLE Snap = CreateToolhelp32Snapshot( TH32CS_SNAPTHREAD, 0 );
			THREADENTRY32 Entry; Entry.dwSize = sizeof(Entry);
			if( Snap != INVALID_HANDLE_VALUE && Thread32First( Snap, &Entry ) )
			{
				do
				{
					if( Entry.th32OwnerProcessID != Pid || Entry.th32ThreadID == Self ) continue;
					HANDLE Thread = OpenThread( THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, Entry.th32ThreadID );
					if( Thread ) { Handles.AddItem( Thread ); ThreadIds.AddItem( Entry.th32ThreadID ); }
				}
				while( Thread32Next( Snap, &Entry ) );
			}
			if( Snap != INVALID_HANDLE_VALUE ) CloseHandle( Snap );
			LastRefresh = GetTickCount();
		}
		for( INT i = 0; i < Handles.Num(); i++ )
		{
			if( SuspendThread( Handles(i) ) == (DWORD)-1 ) continue;
			// nothing that can allocate or take a lock may run while the thread is suspended (it may own the heap lock):
			// copy the registers and walk the stack with plain reads only, resume, then record
			CONTEXT Ctx; Ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
			DWORD Attributed = 0;
			if( GetThreadContext( Handles(i), &Ctx ) )
			{
				Attributed = Ctx.Eip;
				if( Ctx.Eip < ExeBase || Ctx.Eip >= ExeEnd )
				{
					DWORD* Frame = (DWORD*)Ctx.Ebp;
					for( INT Depth = 0; Depth < 24 && Frame; Depth++ )
					{
						DWORD Pair[2];
						SIZE_T Read = 0;
						if( !ReadProcessMemory( GetCurrentProcess(), Frame, Pair, sizeof(Pair), &Read ) || Read != sizeof(Pair) ) break;
						if( Pair[1] >= ExeBase && Pair[1] < ExeEnd ) { Attributed = Pair[1]; break; }
						Frame = (DWORD*)Pair[0];
					}
				}
			}
			ResumeThread( Handles(i) );
			if( Attributed )
			{
				TMap<DWORD, INT>* PerThread = Samples.Find( ThreadIds(i) );
				if( !PerThread ) { Samples.Set( ThreadIds(i), TMap<DWORD, INT>() ); PerThread = Samples.Find( ThreadIds(i) ); }
				INT* Count = PerThread->Find( Attributed );
				if( Count ) { (*Count)++; } else { PerThread->Set( Attributed, 1 ); }
			}
		}
		Sleep( 1 );
	}
	for( INT i = 0; i < Handles.Num(); i++ ) CloseHandle( Handles(i) );
	timeEndPeriod( 1 );

	HANDLE Process = GetCurrentProcess();
	SymSetOptions( SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS );
	SymInitialize( Process, NULL, TRUE );
	for( TMap<DWORD, TMap<DWORD, INT> >::TIterator ThreadIt( Samples ); ThreadIt; ++ThreadIt )
	{
		// fold samples into functions
		TMap<FString, INT> Functions;
		INT Total = 0, Idle = 0;
		for( TMap<DWORD, INT>::TIterator It( ThreadIt.Value() ); It; ++It )
		{
			BYTE Buffer[sizeof(SYMBOL_INFO) + 256]; SYMBOL_INFO* Symbol = (SYMBOL_INFO*)Buffer;
			Symbol->SizeOfStruct = sizeof(SYMBOL_INFO); Symbol->MaxNameLen = 255;
			DWORD64 Displacement = 0;
			FString Name;
			if( SymFromAddr( Process, It.Key(), &Displacement, Symbol ) ) { Name = ANSI_TO_TCHAR(Symbol->Name); }
			else { Name = FString::Printf( TEXT("?%08X"), It.Key() & 0xFFFFF000 ); }
			IMAGEHLP_MODULE64 Module; Module.SizeOfStruct = sizeof(Module);
			if( SymGetModuleInfo64( Process, It.Key(), &Module ) ) { Name = FString(ANSI_TO_TCHAR(Module.ModuleName)) + TEXT("!") + Name; }
			if( Name.InStr(TEXT("Wait")) != INDEX_NONE || Name.InStr(TEXT("Sleep")) != INDEX_NONE || Name.InStr(TEXT("ZwRemove")) != INDEX_NONE || Name.InStr(TEXT("NtRemove")) != INDEX_NONE || Name.InStr(TEXT("ntdll!Nt")) != INDEX_NONE || Name.InStr(TEXT("ntdll!Zw")) != INDEX_NONE ) { Idle += It.Value(); }
			Total += It.Value();
			INT* Count = Functions.Find( Name );
			if( Count ) { *Count += It.Value(); } else { Functions.Set( *Name, It.Value() ); }
		}
		if( Total - Idle < Total / 10 || Total < 50 ) continue;		// mostly idle thread
		debugf( TEXT("PROFILE thread %u: %i samples, %i in wait/sleep"), ThreadIt.Key(), Total, Idle );
		TArray<FString> Lines;
		for( INT Round = 0; Round < 40; Round++ )
		{
			FString Best; INT BestCount = 0;
			for( TMap<FString, INT>::TIterator It( Functions ); It; ++It ) { if( It.Value() > BestCount ) { BestCount = It.Value(); Best = It.Key(); } }
			if( BestCount == 0 ) break;
			debugf( TEXT("PROFILE   %5.1f%% %6i %s"), 100.f * BestCount / Total, BestCount, *Best );
			Functions.Remove( *Best );
		}
	}
	SymCleanup( Process );
	debugf( TEXT("PROFILE done") );
	return 0;
}

void Port3240_StartProfiler( FLOAT Seconds )
{
	CreateThread( NULL, 0, Port3240ProfilerThread, (LPVOID)(PTRINT)(DWORD)(Seconds * 1000.f), 0, NULL );
}

#endif // PORT3240_TESTHOOKS
