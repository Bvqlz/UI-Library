#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"

/** Makes an empty game world for one test and cleans it up afterwards. */
class FHTUITestWorld
{
public:
	FHTUITestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		// A bare test world has no game mode, which is what normally says "play has started".
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	~FHTUITestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	UWorld* Get() const { return World; }

	int32 CountActors() const
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
	}

private:
	UWorld* World = nullptr;
};

#endif
