#include "HTUIGestureTypes.h"

FString FHTUIGestureSignal::ToString() const
{
	return FString::Printf(TEXT("%s %s (%s)"), *Gesture.ToString(),
		*UEnum::GetDisplayValueAsText(Outcome).ToString(), *UEnum::GetDisplayValueAsText(Hand).ToString());
}

TOptional<FHTUIGestureSignal> FHTUIGestureLifecycle::Start(const FHTUIGestureKey& Key, FName Gesture, EHTUIHand Hand)
{
	if (Open.Contains(Key))
	{
		return {};   // Already started. A second start for the same gesture is ignored.
	}

	FHTUIGestureSignal Signal;
	Signal.Gesture = Gesture;
	Signal.Outcome = EHTUIGestureOutcome::Started;
	Signal.Hand = Hand;
	Open.Add(Key, Signal);
	return Signal;
}

TOptional<FHTUIGestureSignal> FHTUIGestureLifecycle::Complete(const FHTUIGestureKey& Key)
{
	return Close(Key, EHTUIGestureOutcome::Completed);
}

TOptional<FHTUIGestureSignal> FHTUIGestureLifecycle::Cancel(const FHTUIGestureKey& Key)
{
	return Close(Key, EHTUIGestureOutcome::Cancelled);
}

TOptional<FHTUIGestureSignal> FHTUIGestureLifecycle::Close(const FHTUIGestureKey& Key, EHTUIGestureOutcome Outcome)
{
	FHTUIGestureSignal Signal;
	if (!Open.RemoveAndCopyValue(Key, Signal))
	{
		return {};   // Never started, or already completed or cancelled.
	}
	Signal.Outcome = Outcome;
	return Signal;
}

TArray<FHTUIGestureSignal> FHTUIGestureLifecycle::CancelAll()
{
	TArray<FHTUIGestureSignal> Cancelled;
	for (TPair<FHTUIGestureKey, FHTUIGestureSignal>& Pair : Open)
	{
		Pair.Value.Outcome = EHTUIGestureOutcome::Cancelled;
		Cancelled.Add(Pair.Value);
	}
	Open.Empty();
	return Cancelled;
}
