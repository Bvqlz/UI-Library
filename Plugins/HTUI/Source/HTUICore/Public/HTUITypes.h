#pragma once

#include "CoreMinimal.h"
#include "HTUITypes.generated.h"

UENUM()
enum class EHTUIHand : uint8
{
	None,
	Left,
	Right
};

/** How a gesture ended up. A gesture that was cancelled is never also completed. */
UENUM()
enum class EHTUIGestureOutcome : uint8
{
	Started,
	Completed,
	Cancelled
};
