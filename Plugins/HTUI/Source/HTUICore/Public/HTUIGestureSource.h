#pragma once

#include "CoreMinimal.h"
#include "HTUIGestureTypes.h"
#include "UObject/Object.h"
#include "HTUIGestureSource.generated.h"

class UHTUIGestureBridge;

/**
 * Something that turns Interaction SDK input into generic gestures. One subclass per kind of SDK signal:
 * pointer events (UHTUIIsdkPointerSource, built in), and later poses and poke surfaces.
 *
 * Sources plug into the bridge (UHTUIGestureBridge::AddSource, or the bridge's DefaultSourceClasses config),
 * and the bridge activates them once the world has begun play. A source reports with Report and never talks
 * to the router or to modules. Sources live in HTUICore: they are the only code that reads SDK input.
 */
UCLASS(Abstract)
class HTUICORE_API UHTUIGestureSource : public UObject
{
	GENERATED_BODY()

public:
	/** Called by the bridge. Signals reported while active go to that bridge. */
	void Activate(UHTUIGestureBridge& InBridge);

	/** Called by the bridge. The source should cancel any gesture still open before it stops reporting. */
	void Deactivate();

	bool IsActive() const { return bActive; }

	virtual UWorld* GetWorld() const override;

protected:
	/** Start listening to the SDK. */
	virtual void OnActivated(UWorld& World) {}

	/** Stop listening. Reports made here still reach the bridge, so open gestures can be cancelled. */
	virtual void OnDeactivated() {}

	/** Hand a gesture to the bridge. Ignored while the source isn't active. */
	void Report(const FHTUIGestureSignal& Signal) const;

private:
	TWeakObjectPtr<UHTUIGestureBridge> Bridge;
	bool bActive = false;
};
