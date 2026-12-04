#include "HTUIEventTags.h"

namespace HTUITags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event, "HTUI.Event", "Root of every library event. Not broadcast directly.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Object_Placed, "HTUI.Event.Object.Placed", "Object lifecycle. The host spawned an object.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Object_Removed, "HTUI.Event.Object.Removed", "Object lifecycle. The host removed an object.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Manipulation_Selected, "HTUI.Event.Manipulation.Selected", "Manipulation. An object became the one being adjusted.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Manipulation_Deselected, "HTUI.Event.Manipulation.Deselected", "Manipulation. The adjustment session ended.");
}