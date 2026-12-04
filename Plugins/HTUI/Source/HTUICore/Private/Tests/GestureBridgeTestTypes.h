#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "HTUIGestureSource.h"
#include "GestureBridgeTestTypes.generated.h"

/** A gesture source a test drives by hand. Stands in for the pose and poke sources of later stories. */
UCLASS()
class UHTUITestGestureSource : public UHTUIGestureSource
{
	GENERATED_BODY()

public:
	int32 Activations = 0;
	int32 Deactivations = 0;

	void Emit(FName Gesture, EHTUIGestureOutcome Outcome, EHTUIHand Hand = EHTUIHand::None)
	{
		FHTUIGestureSignal Signal;
		Signal.Gesture = Gesture;
		Signal.Outcome = Outcome;
		Signal.Hand = Hand;
		Report(Signal);
	}

protected:
	virtual void OnActivated(UWorld&) override { ++Activations; }
	virtual void OnDeactivated() override { ++Deactivations; }
};

/** Named like an SDK interactable, so the class-name rule can be checked without the SDK. */
UCLASS()
class UIsdkTestRayInteractable : public UActorComponent
{
	GENERATED_BODY()
};

/** Has a MotionSource like UMotionControllerComponent, without the dependency. */
UCLASS()
class UHTUITestMotionSourceComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UPROPERTY() FName MotionSource;
};
