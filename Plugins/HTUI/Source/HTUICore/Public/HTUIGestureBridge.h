#pragma once

#include "CoreMinimal.h"
#include "HTUIGestureSource.h"
#include "HTUIGestureTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/SubclassOf.h"
#include "HTUIGestureBridge.generated.h"

HTUICORE_API DECLARE_LOG_CATEGORY_EXTERN(LogHTUIGestures, Log, All);

/**
 * The gesture bridge: where Interaction SDK input becomes generic gestures, one per world.
 *
 * Gesture sources read the SDK and report gestures here. ReportGesture is the single point every gesture
 * passes through, and OnGesture is where they come out; the intent router will be its listener. Feature
 * modules never read SDK input and never see a source.
 *
 *     Bridge->OnGesture().AddUObject(this, &ThisClass::HandleGesture);   // e.g. the intent router
 *
 * Sources are pluggable. The ones in DefaultSourceClasses (by default the SDK pointer source) are added when
 * the world starts, and more can be added at any time with AddSource.
 */
UCLASS(Config = Game)
class HTUICORE_API UHTUIGestureBridge : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UHTUIGestureBridge();

	/** Plug in a source. It's activated now if the world has begun play, otherwise when it does. */
	void AddSource(UHTUIGestureSource* Source);

	/** Create a source of this class and plug it in. */
	UHTUIGestureSource* AddSource(TSubclassOf<UHTUIGestureSource> SourceClass);

	/** Deactivate and unplug a source. Returns false if it wasn't plugged in. */
	bool RemoveSource(UHTUIGestureSource* Source);

	/** The first plugged-in source of this class, or null. */
	template <typename TSource>
	TSource* FindSource() const
	{
		for (UHTUIGestureSource* Source : Sources)
		{
			if (TSource* Typed = Cast<TSource>(Source))
			{
				return Typed;
			}
		}
		return nullptr;
	}

	const TArray<TObjectPtr<UHTUIGestureSource>>& GetSources() const { return Sources; }

	/** The single entry point for gestures. Sources call it through UHTUIGestureSource::Report. */
	void ReportGesture(const FHTUIGestureSignal& Signal);

	/** Every gesture reported in this world. */
	FHTUIGestureDelegate& OnGesture() { return GestureDelegate; }

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UHTUIGestureSource* FindSourceOfClass(const UClass* SourceClass) const;

	/** Sources added when the world starts. Set in config ([/Script/HTUICore.HTUIGestureBridge]). */
	UPROPERTY(Config)
	TArray<TSoftClassPtr<UHTUIGestureSource>> DefaultSourceClasses;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHTUIGestureSource>> Sources;

	FHTUIGestureDelegate GestureDelegate;
	bool bDefaultSourcesAdded = false;
};
