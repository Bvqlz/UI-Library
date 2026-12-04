#include "HTUIGestureBridge.h"

#include "Engine/World.h"
#include "HTUIGestureSource.h"

DEFINE_LOG_CATEGORY(LogHTUIGestures);

UHTUIGestureBridge::UHTUIGestureBridge()
{
	// Named by path so this file needs nothing from the SDK. Config can replace or extend the list.
	DefaultSourceClasses.Add(TSoftClassPtr<UHTUIGestureSource>(FSoftObjectPath(TEXT("/Script/HTUICore.HTUIIsdkPointerSource"))));
}

bool UHTUIGestureBridge::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UHTUIGestureBridge::AddSource(UHTUIGestureSource* Source)
{
	if (!Source || Sources.Contains(Source))
	{
		return;
	}
	Sources.Add(Source);

	const UWorld* World = GetWorld();
	if (World && World->HasBegunPlay())
	{
		Source->Activate(*this);
	}
}

UHTUIGestureSource* UHTUIGestureBridge::AddSource(TSubclassOf<UHTUIGestureSource> SourceClass)
{
	if (!SourceClass || SourceClass->HasAnyClassFlags(CLASS_Abstract))
	{
		UE_LOG(LogHTUIGestures, Error, TEXT("HTUI gesture bridge: %s is not a gesture source class that can be created."),
			SourceClass ? *SourceClass->GetName() : TEXT("(null)"));
		return nullptr;
	}
	UHTUIGestureSource* Source = NewObject<UHTUIGestureSource>(this, SourceClass);
	AddSource(Source);
	return Source;
}

bool UHTUIGestureBridge::RemoveSource(UHTUIGestureSource* Source)
{
	if (!Source || !Sources.Contains(Source))
	{
		return false;
	}
	Source->Deactivate();
	Sources.Remove(Source);
	return true;
}

void UHTUIGestureBridge::ReportGesture(const FHTUIGestureSignal& Signal)
{
	if (Signal.Gesture.IsNone())
	{
		UE_LOG(LogHTUIGestures, Error, TEXT("HTUI gesture bridge: a gesture with no name was reported and dropped (%s)."),
			*UEnum::GetDisplayValueAsText(Signal.Outcome).ToString());
		return;
	}

	UE_LOG(LogHTUIGestures, Verbose, TEXT("HTUI gesture: %s"), *Signal.ToString());
	GestureDelegate.Broadcast(Signal);
}

void UHTUIGestureBridge::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!bDefaultSourcesAdded)
	{
		bDefaultSourcesAdded = true;
		for (const TSoftClassPtr<UHTUIGestureSource>& SourceClass : DefaultSourceClasses)
		{
			UClass* Loaded = SourceClass.LoadSynchronous();
			if (!Loaded)
			{
				UE_LOG(LogHTUIGestures, Warning, TEXT("HTUI gesture bridge: default source class %s was not found."), *SourceClass.ToString());
				continue;
			}
			if (!FindSourceOfClass(Loaded))
			{
				AddSource(TSubclassOf<UHTUIGestureSource>(Loaded));
			}
		}
	}

	// Sources added before play started are activated now.
	for (UHTUIGestureSource* Source : TArray<UHTUIGestureSource*>(Sources))
	{
		if (Source && !Source->IsActive())
		{
			Source->Activate(*this);
		}
	}
}

UHTUIGestureSource* UHTUIGestureBridge::FindSourceOfClass(const UClass* SourceClass) const
{
	for (UHTUIGestureSource* Source : Sources)
	{
		if (Source && Source->GetClass() == SourceClass)
		{
			return Source;
		}
	}
	return nullptr;
}

void UHTUIGestureBridge::Deinitialize()
{
	for (UHTUIGestureSource* Source : TArray<UHTUIGestureSource*>(Sources))
	{
		if (Source)
		{
			Source->Deactivate();
		}
	}
	Sources.Empty();
	GestureDelegate.Clear();
	Super::Deinitialize();
}
