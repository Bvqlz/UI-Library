#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HTUIObjectHost.h"
#include "HTUIFakeObjectHost.generated.h"

/**
 * A pretend application for the module's tests. It spawns nothing; it just
 * remembers every call and answers the way a test tells it to. That lets the
 * tests prove the module goes through the host for everything.
 */
UCLASS(Transient, NotBlueprintable)
class UHTUIFakeObjectHost : public UObject, public IHTUIObjectHost
{
	GENERATED_BODY()

public:
	// What the test wants the fake to answer.
	TArray<FHTUICatalogEntry> Catalog;
	FHTUIPlacementCheck CheckAnswer = FHTUIPlacementCheck::Valid();
	FHTUIPlacementCheck SpawnAnswer = FHTUIPlacementCheck::Valid();

	// What the module asked for.
	mutable int32 GetCatalogCalls = 0;
	mutable int32 CheckCalls = 0;
	TArray<FHTUIObjectId> SpawnedIds;
	TArray<FName> SpawnedCatalogIds;
	TArray<FTransform> SpawnedTransforms;
	TArray<FHTUIObjectId> RemovedIds;
	TArray<FHTUIRemovedObjectState> RestoredStates;

	virtual TArray<FHTUICatalogEntry> GetCatalog() const override
	{
		++GetCatalogCalls;
		return Catalog;
	}

	virtual FHTUIPlacementCheck CheckPlacement(FName CatalogId, const FTransform& Proposed) const override
	{
		++CheckCalls;
		return CheckAnswer;
	}

	virtual FHTUIPlacementCheck SpawnObject(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform) override
	{
		SpawnedIds.Add(ObjectId);
		SpawnedCatalogIds.Add(CatalogId);
		SpawnedTransforms.Add(Transform);
		return SpawnAnswer;
	}

	virtual bool RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState) override
	{
		RemovedIds.Add(ObjectId);
		OutState.ObjectId = ObjectId;
		OutState.CatalogId = TEXT("Removed");
		OutState.Transform = FTransform(FVector(10.0, 20.0, 0.0));
		return true;
	}

	virtual FHTUIPlacementCheck RestoreObject(const FHTUIRemovedObjectState& State) override
	{
		RestoredStates.Add(State);
		return FHTUIPlacementCheck::Valid();
	}
};
