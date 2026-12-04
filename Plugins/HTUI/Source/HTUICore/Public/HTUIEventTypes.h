#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HTUITypes.h"
#include "HTUIEventTypes.generated.h"

/** The first field of every event payload. */
USTRUCT()
struct HTUICORE_API FHTUIEventHeader
{
	GENERATED_BODY()

	/** Filled in by the event channel when the event is broadcast. */
	UPROPERTY() double Time = 0.0;
	UPROPERTY() FName SourceModule;
	UPROPERTY() EHTUIHand Hand = EHTUIHand::None;
	UPROPERTY() FGuid RequestId;
};

/** Returned by Listen and passed to Unlisten. */
struct FHTUIListenerHandle
{
	FGameplayTag Channel;
	int32 Id = INDEX_NONE;

	bool IsValid() const { return Id != INDEX_NONE; }
};

/** One entry in the event channel's recent events log. */
struct FHTUIRecentEvent
{
	FGameplayTag Channel;
	double Time = 0.0;
	FString PayloadText;
};