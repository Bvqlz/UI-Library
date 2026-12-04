#include "HTUIGestureSource.h"

#include "Engine/World.h"
#include "HTUIGestureBridge.h"

void UHTUIGestureSource::Activate(UHTUIGestureBridge& InBridge)
{
	if (bActive)
	{
		return;
	}
	UWorld* World = InBridge.GetWorld();
	if (!World)
	{
		return;
	}
	Bridge = &InBridge;
	bActive = true;
	OnActivated(*World);
}

void UHTUIGestureSource::Deactivate()
{
	if (!bActive)
	{
		return;
	}
	OnDeactivated();   // still active here, so open gestures can be reported as cancelled
	bActive = false;
	Bridge.Reset();
}

UWorld* UHTUIGestureSource::GetWorld() const
{
	if (const UHTUIGestureBridge* Owner = Bridge.Get())
	{
		return Owner->GetWorld();
	}
	const UObject* Outer = GetOuter();
	return Outer && !HasAnyFlags(RF_ClassDefaultObject) ? Outer->GetWorld() : nullptr;
}

void UHTUIGestureSource::Report(const FHTUIGestureSignal& Signal) const
{
	if (!bActive)
	{
		return;
	}
	if (UHTUIGestureBridge* Target = Bridge.Get())
	{
		Target->ReportGesture(Signal);
	}
}
