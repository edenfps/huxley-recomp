/*=============================================================================
	UnTickable.h: Interface for tickable objects.

	Copyright 1998-2007 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

/**
 * This class provides common registration for tickable objects. It is an
 * abstract base class requiring you to implement the Tick() method.
 */
/** PORT3240: guards FTickableObject::RenderingThreadTickableObjects (UnLevTic.cpp). */
extern FCriticalSection& GetRenderingThreadTickableLock();

class FTickableObject
{
public:
	/** Static array of tickable objects */
	static TArray<FTickableObject*>	TickableObjects;

	/** Static array of tickable objects that are ticked from rendering thread*/
	static TArray<FTickableObject*>	RenderingThreadTickableObjects;

	/**
	 * Registers this instance with the static array of tickable objects.	
	 *
	 * @param bIsRenderingThreadObject TRUE if this object is owned by the rendering thread.
	 * @param bRegisterImmediately TRUE if the object should be registered immediately.
	 */
	FTickableObject(UBOOL bIsRenderingThreadObject=FALSE,UBOOL bRegisterImmediately=TRUE)
	{
		if ( !GIsAffectingClassDefaultObject )
		{
			// Register the object unless deferral is requested.
			if(bRegisterImmediately)
			{
				Register(bIsRenderingThreadObject);
			}
		}
	}

	/**
	 * Removes this instance from the static array of tickable objects.
	 */
	virtual ~FTickableObject()
	{
		// attempt to remove this object from both arrays (so we don't need to keep track
		// of which array it came from)
		TickableObjects.RemoveItem( this );
		{
			FScopeLock Lock( &GetRenderingThreadTickableLock() );	// PORT3240: the rendering thread iterates this array while idle
			RenderingThreadTickableObjects.RemoveItem( this );
		}
	}

	/**
	 * Registers the object for ticking.
	 * @param bIsRenderingThreadObject TRUE if this object is owned by the rendering thread.
	 */
	void Register(UBOOL bIsRenderingThreadObject = FALSE)
	{
		// insert this object into the appropriate list
		if (bIsRenderingThreadObject)
		{
			// PORT3240: the rendering thread ticks this array from its idle loop (retail 0x10A46CE1), and objects such as the movie
			// player register after the rendering thread started, so registration and ticking share a lock
			FScopeLock Lock( &GetRenderingThreadTickableLock() );
			RenderingThreadTickableObjects.AddItem( this );
		}
		else
		{
			TickableObjects.AddItem( this );
		}
	}

	/**
	 * Pure virtual that must be overloaded by the inheriting class. It will
	 * be called from within UnLevTic.cpp after ticking all actors or from
	 * the rendering thread (depending on bIsRenderingThreadObject)
	 *
	 * @param DeltaTime	Game time passed since the last call.
	 */
	// PORT3240: not pure - the rendering thread ticks its tickables while idle (retail 0x10A46CE1), and a tickable destroyed on another
	// thread runs with the base vtable between its derived destructor and the unregistering base destructor
	virtual void Tick( FLOAT DeltaTime ) {}

	/**
	 * Pure virtual that must be overloaded by the inheriting class. It is
	 * used to determine whether an object is ready to be ticked. This is 
	 * required for example for all UObject derived classes as they might be
	 * loaded async and therefore won't be ready immediately.
	 *
	 * @return	TRUE if class is ready to be ticked, FALSE otherwise.
	 */
	virtual UBOOL IsTickable() { return FALSE; }

	/**
	 * Used to determine if an object should be ticked when the game is paused.
	 * Defaults to false, as that mimics old behavior.
	 *
	 * @return TRUE if it should be ticked when paused, FALSE otherwise
	 */
	virtual UBOOL IsTickableWhenPaused(void)
	{
		return FALSE;
	}

	/**
	 * Used to determine whether the object should be ticked in the editor.  Defaults to FALSE since
	 * that is the previous behavior.
	 *
	 * @return	TRUE if this tickable object can be ticked in the editor
	 */
	virtual UBOOL IsTickableInEditor(void)
	{
		return FALSE;
	}

	/**
	 * Used to determine if a rendering thread tickable object must have rendering in a non-suspended
	 * state during it's Tick function.
	 *
	 * @return TRUE if the RHIResumeRendering should be called before tick if rendering has been suspended
	 */
	virtual UBOOL NeedsRenderingResumedForRenderingThreadTick()
	{
		return FALSE;
	}
};

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
