#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

/** An empty game world that has begun play, for one test. */
class FHTUICoreTestWorld
{
public:
	FHTUICoreTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		// A bare test world has no game mode, which is what normally says "play has started".
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	~FHTUICoreTestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	UWorld* Get() const { return World; }

private:
	UWorld* World = nullptr;
};

#endif
