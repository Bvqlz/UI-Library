#pragma once

#include "CoreMinimal.h"
#include "HTUIEventEnvelope.generated.h"

/** This is the payload's type and data as well as the world it came from. */
USTRUCT()
struct FHTUIEventEnvelope
{
	GENERATED_BODY()

	const UWorld* SourceWorld = nullptr;
	const UScriptStruct* PayloadType = nullptr;
	const void* Payload = nullptr;
};