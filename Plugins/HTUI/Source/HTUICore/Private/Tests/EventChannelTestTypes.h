#pragma once

#include "CoreMinimal.h"
#include "HTUIEventTypes.h"
#include "EventChannelTestTypes.generated.h"

// These are placeholder payloads for the feature modules. Will be swapped when the real modules are implemented

USTRUCT()
struct FHTUITestObjectRemovedMessage
{
	GENERATED_BODY()
	UPROPERTY() FHTUIEventHeader Header;
	UPROPERTY() FGuid ObjectId;
	UPROPERTY() FName CatalogId;
};

USTRUCT()
struct FHTUITestDeselectedMessage
{
	GENERATED_BODY()
	UPROPERTY() FHTUIEventHeader Header;
	UPROPERTY() FGuid ObjectId;
	UPROPERTY() FName Reason;
};