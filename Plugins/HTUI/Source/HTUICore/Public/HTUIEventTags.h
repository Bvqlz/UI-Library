#pragma once

#include "NativeGameplayTags.h"

// The shared list of event tags. Each module's owner adds its events here.
namespace HTUITags
{
	HTUICORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event);
	HTUICORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Object_Placed);
	HTUICORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Object_Removed);
	HTUICORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Manipulation_Selected);
	HTUICORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Manipulation_Deselected);
}