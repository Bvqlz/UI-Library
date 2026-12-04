#pragma once

#include "CoreMinimal.h"
#include "HTUITypes.h"

/**
 * Finds which hand an interactor belongs to, without SDK types. Walks up from the object through its attach
 * parents and owners, and at each step reads:
 *
 * 1. A reflected FName or FString property named MotionSource (as on UMotionControllerComponent, which the
 *    Interaction SDK hand rigs sit under): "Left..." or "Right...".
 * 2. The object's name, if it says Left or Right but not both (e.g. HandRigLeft, BP_IsdkHandRight).
 *
 * Returns None when nothing says.
 */
namespace HTUIHands
{
	EHTUIHand FromText(const FString& Text);
	EHTUIHand FromObject(const UObject* Object);
}
