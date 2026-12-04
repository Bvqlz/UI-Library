#pragma once

#include "CoreMinimal.h"
#include "HTUITypes.h"
#include "UObject/ObjectKey.h"
#include "HTUIGestureTypes.generated.h"

/**
 * One generic gesture, as the gesture bridge reports it.
 *
 * The name is free-form ("Ray", "Poke", "Pinch", "WristButton", ...). Nothing in the core keeps a list of
 * gesture names, so a new gesture needs no core change: a source reports it and a mapping refers to it by name.
 */
USTRUCT()
struct HTUICORE_API FHTUIGestureSignal
{
	GENERATED_BODY()

	UPROPERTY() FName Gesture;
	UPROPERTY() EHTUIGestureOutcome Outcome = EHTUIGestureOutcome::Started;
	UPROPERTY() EHTUIHand Hand = EHTUIHand::None;

	FString ToString() const;
};

/** Every gesture the bridge reports, in the order reported. The intent router is the planned listener. */
DECLARE_MULTICAST_DELEGATE_OneParam(FHTUIGestureDelegate, const FHTUIGestureSignal&);

/** Identifies one gesture in progress within a source, e.g. one pointer on one interactable. */
struct HTUICORE_API FHTUIGestureKey
{
	FObjectKey Object;
	int32 Id = 0;

	FHTUIGestureKey() = default;
	FHTUIGestureKey(FObjectKey InObject, int32 InId) : Object(InObject), Id(InId) {}

	bool operator==(const FHTUIGestureKey& Other) const { return Object == Other.Object && Id == Other.Id; }
	bool operator!=(const FHTUIGestureKey& Other) const { return !(*this == Other); }
	friend uint32 GetTypeHash(const FHTUIGestureKey& Key) { return HashCombine(GetTypeHash(Key.Object), ::GetTypeHash(Key.Id)); }
};

/**
 * Keeps the started -> (completed | cancelled) lifecycle for the gestures of one source, so every source
 * gives the same guarantees:
 *
 * - A gesture completes or cancels only after it started, and only once.
 * - A cancelled gesture is closed, so a late "completed" for it is dropped and never reported.
 * - The completed or cancelled signal carries the same name and hand as the started one.
 *
 * Each call returns the signal to report, or nothing when the call doesn't change any gesture.
 */
class HTUICORE_API FHTUIGestureLifecycle
{
public:
	TOptional<FHTUIGestureSignal> Start(const FHTUIGestureKey& Key, FName Gesture, EHTUIHand Hand);
	TOptional<FHTUIGestureSignal> Complete(const FHTUIGestureKey& Key);
	TOptional<FHTUIGestureSignal> Cancel(const FHTUIGestureKey& Key);

	/** Cancels every open gesture, e.g. when the source stops. */
	TArray<FHTUIGestureSignal> CancelAll();

	int32 NumOpen() const { return Open.Num(); }
	bool IsOpen(const FHTUIGestureKey& Key) const { return Open.Contains(Key); }

private:
	TOptional<FHTUIGestureSignal> Close(const FHTUIGestureKey& Key, EHTUIGestureOutcome Outcome);

	TMap<FHTUIGestureKey, FHTUIGestureSignal> Open;
};
