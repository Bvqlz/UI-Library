#pragma once

#include "CoreMinimal.h"
#include "HTUIGestureSource.h"
#include "HTUIPointerGestures.h"

// Meta XR Interaction SDK (OculusInteraction plugin): the pointer event payload (FIsdkInteractionPointerEvent,
// EIsdkPointerEventType) and the pointable interface (UIsdkIPointable / IIsdkIPointable).
// This is the only file in the library that names SDK input headers; the HTUI.Core.GestureBridge.Isolation test
// checks that. The paths match Source/HandsTrainSample/IsdkPointables.h in the sample.
#include "StructTypes.h"
#include "Interaction/Pointable/IsdkIPointable.h"

#include "HTUIIsdkPointerSource.generated.h"

class AActor;
class UActorComponent;

/**
 * Turns the pointer events of every Interaction SDK interactable (poke, ray, grab, interactable widgets) into
 * generic gestures. It binds to every component that implements IIsdkIPointable, on actors present when it
 * starts and on actors spawned later, the same way the sample's validator bridge does.
 *
 *   Select   -> <name> Started
 *   Unselect -> <name> Completed
 *   Cancel   -> <name> Cancelled   (and that gesture can no longer complete)
 *   Hover, Unhover, Move -> nothing
 *
 * The name comes from HTUIGestureNames::For on the interactable (a "HTUIGesture.<Name>" tag, else Ray, Poke,
 * Grab, ...). The hand comes from the interactor, read at Select and kept for the rest of the gesture.
 * Each pointer (one hand or controller on one interactable) is its own gesture.
 */
UCLASS()
class UHTUIIsdkPointerSource : public UHTUIGestureSource
{
	GENERATED_BODY()

public:
	/** The name used when the interactable gives none (no override tag, no native class name). */
	static const FName FallbackGesture;

	/** Bind to an actor's interactables. Automatic for actors present at start and spawned later. */
	void BindActor(AActor* Actor);

	/** The SDK's pointer event delegate target. */
	UFUNCTION()
	void HandlePointerEvent(const FIsdkInteractionPointerEvent& PointerEvent);

	/** One pointer event, after it's been read from the SDK. Public so tests can drive it without a headset. */
	void HandlePhase(EHTUIPointerPhase Phase, const FHTUIGestureKey& Key, const UObject* Interactable, const UObject* Interactor);

	/** The SDK event type as a phase. Move, and any type a later SDK adds, become Move (no gesture). */
	static EHTUIPointerPhase PhaseOf(EIsdkPointerEventType Type);

	int32 NumBoundPointables() const { return Bound.Num(); }
	int32 NumOpenGestures() const { return Lifecycle.NumOpen(); }

protected:
	virtual void OnActivated(UWorld& World) override;
	virtual void OnDeactivated() override;

private:
	void BindAllActors();
	void HandleActorSpawned(AActor* Actor);

	TArray<TWeakObjectPtr<UActorComponent>> Bound;
	FHTUIGestureLifecycle Lifecycle;
	FDelegateHandle ActorSpawnedHandle;
};
