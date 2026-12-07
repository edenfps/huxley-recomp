/*=============================================================================
	UBuildPatchedShaderStatesCommandlet.cpp - Builds patched shader state lists for a world.
	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EditorPrivate.h"
#include "..\..\Engine\Src\PatchedShaderStateProxyRHI.h"
#include "EngineParticleClasses.h"
#include "EngineSequenceClasses.h"

FPatchedShaderStateProxyRHI* PatchedShaderStateProxyRHI = NULL;

/** Set to true while a patched shader state set is being built. (Kept outside the #if 0: Engine/BasePassRendering.cpp references it.) */
UBOOL GIsBuildingPatchedShaderSet = FALSE;

#if 0 // not in the Huxley exe: the commandlet itself is not registered (see AutoInitializeRegistrantsEditor 0x11287C50)

/** Provides a scoped lifetime for components that are temporarily attached to the world without an owner actor. */
class FTemporaryComponentScope
{
public:

	/** Initialization constructor. */
	FTemporaryComponentScope(UWorld* InWorld):
		World(InWorld)
	{}

	/** Destructor */
	~FTemporaryComponentScope()
	{
		Detach();
	}

	/** Attaches a component to the world temporarily. */
	void Add(UActorComponent* Component,const FMatrix& Transform = FMatrix::Identity)
	{
		Component->ConditionalAttach(GWorld->Scene,GWorld->GetWorldInfo(),Transform);
		Component->AddToRoot();
		Components.AddItem(Component);
	}

	/** Adds the different light types to the world as dynamic lights. */
	void AddDynamicLights()
	{
		UPointLightComponent* PointLightComponent = new UPointLightComponent;
		PointLightComponent->Radius = appSqrt(3.0f) * WORLD_MAX;
		PointLightComponent->bForceDynamicLight = TRUE;
		PointLightComponent->LightingChannels.SetAllChannels();
		Add(PointLightComponent);

		USpotLightComponent* SpotLightComponent = new USpotLightComponent;
		SpotLightComponent->Radius = appSqrt(3.0f) * WORLD_MAX;
		SpotLightComponent->OuterConeAngle = 90.0f;
		SpotLightComponent->bForceDynamicLight = TRUE;
		SpotLightComponent->LightingChannels.SetAllChannels();
		Add(SpotLightComponent,FTranslationMatrix(FVector(-HALF_WORLD_MAX,0,0)));

		USkyLightComponent* SkyLightComponent = new USkyLightComponent;
		SkyLightComponent->bForceDynamicLight = TRUE;
		SkyLightComponent->LightingChannels.SetAllChannels();
		Add(SkyLightComponent,FMatrix::Identity);
	}

	/** Forces the components to be detached. */
	void Detach()
	{
		// Detach the temporarily attached components, and allow them to be garbage collected.
		for(INT ComponentIndex = 0;ComponentIndex < Components.Num();ComponentIndex++)
		{
			Components(ComponentIndex)->ConditionalDetach();
			Components(ComponentIndex)->RemoveFromRoot();

			// Stop FaceFX animation when Component is a USkeletalMeshComponent
			// This isnormally done in AActor::ClearComponents, but these components aren't attached to an actor.
			USkeletalMeshComponent* SkeletalComponent = Cast<USkeletalMeshComponent>(Components(ComponentIndex));
			if( SkeletalComponent )
			{
				SkeletalComponent->StopFaceFXAnim();

				// Remove FaceFX animation instance
				if( SkeletalComponent->FaceFXActorInstance )
				{
					delete SkeletalComponent->FaceFXActorInstance;
					SkeletalComponent->FaceFXActorInstance = NULL;
				}
			}
		}
		Components.Empty();
	}

private:

	/** The world the components are attached to. */
	UWorld* World;

	/** A list of the components which are owned by this scope. */
	TArray<UActorComponent*> Components;
};

/** Draws a view of the entire world. */
static void DrawWholeWorldView(UWorld* World)
{
	// Setup a dummy render target to draw the world to.
	class FDummyRenderTarget : public FRenderTarget
	{
	public:
		virtual UINT GetSizeX() const { return 1; }
		virtual UINT GetSizeY() const { return 1; }
		virtual FLOAT GetDisplayGamma() const { return 2.2f; }
	};
	FDummyRenderTarget DummyRenderTarget;

	// Setup a view of the whole world.
	FSceneViewFamilyContext PrecacheViewFamily(
		&DummyRenderTarget,
		World->Scene,
		SHOW_DefaultGame,
		World->GetTimeSeconds(),
		World->GetRealTimeSeconds(),
		NULL
		);
	PrecacheViewFamily.Views.AddItem(
		new FSceneView(
			&PrecacheViewFamily,
			AllocateViewState(),
			NULL,
			NULL,
			NULL,
			NULL,
			NULL,
			0,
			0,
			1,
			1,
			FMatrix(
				FPlane(1.0f / WORLD_MAX,0.0f,0.0f,0.0f),
				FPlane(0.0f,1.0f / WORLD_MAX,0.0f,0.0f),
				FPlane(0.0f,0.0f,1.0f / WORLD_MAX,0.0f),
				FPlane(0.5f,0.5f,0.5f,1.0f)
				),
			FMatrix::Identity,
			FLinearColor::Black,
			FLinearColor::Black,
			FLinearColor::White,
			TArray<FPrimitiveSceneInfo*>()
			)
		);

	// Draw the whole world view.
	FCanvas DummyCanvas(&DummyRenderTarget,NULL);
	BeginRenderingViewFamily(&DummyCanvas,&PrecacheViewFamily);
}

/** Either entirely loads or unloads all of a world's sublevels. */
static void SetEntireWorldLoaded(UWorld* World,UBOOL bLoad)
{
	// Update the requested loaded state of the world's sublevels.
	for( INT LevelIndex=0; LevelIndex<World->GetWorldInfo()->StreamingLevels.Num(); LevelIndex++ )
	{
		ULevelStreaming* LevelStreamingObject = World->GetWorldInfo()->StreamingLevels(LevelIndex);
		if( LevelStreamingObject )
		{
			LevelStreamingObject->bShouldBeLoaded = bLoad;
			LevelStreamingObject->bShouldBeVisible = bLoad;
		}
	}

	// Wait for the loaded state change to take effect.
	World->UpdateLevelStreaming();
	World->FlushLevelStreaming();
}

static void ProcessWorld(const TCHAR* WorldFilename)
{
	check(PatchedShaderStateProxyRHI);

	// Log the world name.  We must reset the value of GIsUCC here to allow the warning to reach stdout.
	GIsUCC = TRUE;
	warnf(TEXT("Loading base level %s"), WorldFilename);
	GIsUCC = FALSE;

	// Reset the patched shader state set.
	PatchedShaderStateProxyRHI->PatchedShaderStateSet.Empty();

	// Precache patched shaders for both light-map detail levels.
	for(INT LightMapDetail = 0;LightMapDetail < 2;LightMapDetail++)
	{
		// Set the light-map detail level.
		GSystemSettings.bAllowDirectionalLightMaps = LightMapDetail ? TRUE : FALSE;

		UPackage* Package = UObject::LoadPackage(NULL, WorldFilename, LOAD_None);
		if(Package)
		{
			// Check if the package is a world.
			UWorld* World = FindObject<UWorld>(Package,TEXT("TheWorld"));
			if(World)
			{
				// Make the world the current world and initialize it.
				GWorld = World;
				World->AddToRoot();
				World->Init();

				// Load all of the world's sub-levels.
				SetEntireWorldLoaded(World,TRUE);

				// Attach the different light types to the scene temporarily to ensure the dynamic lighting shaders are precached.
				FTemporaryComponentScope TemporaryComponents(World);
				TemporaryComponents.AddDynamicLights();

				// Create instances of all particle systems loaded.
				TArray<AEmitter*> TemporaryEmitters;
				for(TObjectIterator<UParticleSystem> ParticleSystemIt;ParticleSystemIt;++ParticleSystemIt)
				{
					AEmitter* Emitter = (AEmitter*)World->SpawnActor(AEmitter::StaticClass());
					Emitter->ParticleSystemComponent->SetTemplate(*ParticleSystemIt);
					TemporaryEmitters.AddItem(Emitter);
				}

				// Create instances of all skeletal meshes loaded.
				USkeletalMesh* RandomSkeletalMesh = NULL;
				for(TObjectIterator<USkeletalMesh> SkeletalMeshIt;SkeletalMeshIt;++SkeletalMeshIt)
				{
					USkeletalMeshComponent* SkeletalMeshComponent = new USkeletalMeshComponent;
					SkeletalMeshComponent->SetSkeletalMesh(*SkeletalMeshIt);
					TemporaryComponents.Add(SkeletalMeshComponent);
					RandomSkeletalMesh = *SkeletalMeshIt;
				}

				// Update components for all levels.
				World->UpdateComponents(FALSE);

				// Draw a view of the whole world.
				RHIBeginDrawingViewport(FViewportRHIRef());
				DrawWholeWorldView(World);
				RHIEndDrawingViewport(FViewportRHIRef(),TRUE,TRUE);

				if(LightMapDetail == 1)
				{
					// Replace the world's patched shader state set with the patched shader states accumulated this session.
					// PORT3240: the retail ULevel has no PatchedShaderStateSet to store them in, so they are only counted
					// Output debug info.
					GIsUCC = TRUE;
					warnf(
						TEXT("Created %u unique patched shader states for %s"),
						PatchedShaderStateProxyRHI->PatchedShaderStateSet.Num(),
						*World->GetOutermost()->GetName()
						);
					GIsUCC = FALSE;
				}

				// Cleanup the world and release our reference to it.
				for(INT EmitterIndex = 0;EmitterIndex < TemporaryEmitters.Num();EmitterIndex++)
				{
					World->DestroyActor(TemporaryEmitters(EmitterIndex));
				}
				TemporaryComponents.Detach();
				SetEntireWorldLoaded(World,FALSE);
				World->CleanupWorld();
				World->RemoveFromRoot();

				if(LightMapDetail == 1)
				{
					// Save the world's persistent level package.
					UObject::SavePackage( World->GetOutermost(), World, 0, WorldFilename, GWarn );
				}

				// Release our reference to the world.
				GWorld = World = NULL;
			}

			// Collect garbage after each world.
			UObject::CollectGarbage(RF_Native);
		}
	}
}

void UBuildPatchedShaderStatesCommandlet::CreateCustomEngine()
{
	// Determine the platform to build patched shader states for.
	// This needs to be done here so the shader platform globals can be set before loading any materials.
	FString PlatformString;
	if (!Parse(appCmdLine(), TEXT("PLATFORM="), PlatformString))
	{
		appErrorf(TEXT("Usage: BuildPatchedShaderStates [level] -platform=<SM2|SM3> -allowdirectionallightmaps=<0|1>\n"));
	}
	if(PlatformString == TEXT("SM4") || PlatformString == TEXT("PC_SM4"))
	{
		GCurrentMaterialPlatform = MSP_SM3;
		GRHIShaderPlatform = SP_PCD3D_SM4;
	}
	else if(PlatformString == TEXT("SM3") || PlatformString == TEXT("PC_SM3") || PlatformString == TEXT("PC"))
	{
		GCurrentMaterialPlatform = MSP_SM3;
		GRHIShaderPlatform = SP_PCD3D_SM3;
	}
	else if(PlatformString == TEXT("SM2") || PlatformString == TEXT("PC_SM2"))
	{
		GCurrentMaterialPlatform = MSP_SM2;
		GRHIShaderPlatform = SP_PCD3D_SM2;
	}
	else
	{
		appErrorf(TEXT("Expected SM2, SM3, or SM4 intead of %s"),*PlatformString);
	}

	// Pretend not to be UCC so everything will be initialized that needs to be for rendering.
	GIsUCC = FALSE;
	GIsBuildingPatchedShaderSet = TRUE;

	// Set the system settings we need to precache all potential shaders.
	GSystemSettings.bAllowDynamicLights = TRUE;

	// Don't use the rendering thread to simplify synchronization.
	GUseThreadedRendering = FALSE;
	StopRenderingThread();
	
	// Replace the dynamic RHI with our own.
	check(GDynamicRHI);
	delete GDynamicRHI;

	GDynamicRHI = PatchedShaderStateProxyRHI = new FPatchedShaderStateProxyRHI();
}

INT UBuildPatchedShaderStatesCommandlet::Main(const FString& Params)
{
	// Remember the empty world used by the editor engine.
	UWorld* EmptyWorld = GWorld;

	// Parse command line args.
	TArray<FString> Tokens;
	TArray<FString> Switches;
	ParseCommandLine( *Params, Tokens, Switches );

	// Load the levels specified on the command-line.
	for(INT TokenIndex = 0;TokenIndex < Tokens.Num();TokenIndex++)
	{
		// Load package if found.
		FString WorldFilename;
		if( GPackageFileCache->FindPackageFile( *Tokens(TokenIndex), NULL, WorldFilename ) )
		{
			// Process the world.
			ProcessWorld(*WorldFilename);
		}
	};

	// Restore the editor's empty world, so the editor cleanup functions that expect GWorld!=NULL work.
	GWorld = EmptyWorld;

	return 0;
}
IMPLEMENT_CLASS(UBuildPatchedShaderStatesCommandlet)
#endif // not in the Huxley exe
