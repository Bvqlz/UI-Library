#pragma once

#include "CoreMinimal.h"
#include "HTUITypes.h"

/** The Interaction SDK's pointer event types, mirrored so the translation rule can be read and tested without the SDK. */
enum class EHTUIPointerPhase : uint8
{
	Hover,
	Unhover,
	Select,
	Unselect,
	Move,
	Cancel
};

namespace HTUIPointerGestures
{
	/**
	 * The gesture outcome a pointer event produces: Select starts a gesture, Unselect completes it, Cancel
	 * cancels it. Hover, Unhover and Move produce no gesture.
	 */
	inline TOptional<EHTUIGestureOutcome> OutcomeFor(EHTUIPointerPhase Phase)
	{
		switch (Phase)
		{
		case EHTUIPointerPhase::Select:   return EHTUIGestureOutcome::Started;
		case EHTUIPointerPhase::Unselect: return EHTUIGestureOutcome::Completed;
		case EHTUIPointerPhase::Cancel:   return EHTUIGestureOutcome::Cancelled;
		default:                          return {};
		}
	}
}
