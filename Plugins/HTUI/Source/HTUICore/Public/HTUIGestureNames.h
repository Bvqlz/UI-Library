#pragma once

#include "CoreMinimal.h"

/**
 * How a gesture gets its name from the object it happened on. No SDK types: this works on any UObject.
 *
 * 1. A tag override. A component tag, or else an owning actor tag, "HTUIGesture.<Name>" names the gesture
 *    <Name>. For example the wrist toolkit's remove button can be tagged HTUIGesture.WristButton.
 * 2. Otherwise the interactable's native class: IsdkRayInteractable -> Ray, IsdkPokeInteractable -> Poke,
 *    IsdkGrabbableComponent -> Grab. A Blueprint subclass reads as its native parent.
 */
namespace HTUIGestureNames
{
	/** "HTUIGesture." */
	HTUICORE_API extern const TCHAR* const OverrideTagPrefix;

	/** The name from a tag override, or None. Component tags win over owning actor tags. */
	HTUICORE_API FName FromTags(const UObject* Object);

	/** The name from the object's native class, or None. */
	HTUICORE_API FName FromClass(const UObject* Object);

	/** Tags, then class, then Fallback. */
	HTUICORE_API FName For(const UObject* Object, FName Fallback);
}
