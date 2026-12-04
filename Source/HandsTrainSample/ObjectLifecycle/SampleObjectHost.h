#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HTUIObjectHost.h"
#include "SampleObjectHost.generated.h"

class ASampleObject;
class UBoxComponent;

/**
 * The sample app's host for the object lifecycle module. Drop one into a level.
 *
 * This is where the sample's rules live, not in the library. Its catalog has
 * three entries (cart, table, stool), and a placement is valid only if the
 * object's floor footprint is fully inside the Room box and doesn't overlap
 * anything this host has already spawned.
 *
 * Known limit: footprints are axis-aligned rectangles, so rotation is ignored.
 */
UCLASS()
class HANDSTRAINSAMPLE_API ASampleObjectHost : public AActor, public IHTUIObjectHost
{
	GENERATED_BODY()

public:
	ASampleObjectHost();

	// IHTUIObjectHost
	virtual TArray<FHTUICatalogEntry> GetCatalog() const override;
	virtual FHTUIPlacementCheck CheckPlacement(FName CatalogId, const FTransform& Proposed) const override;
	virtual FHTUIPlacementCheck SpawnObject(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform) override;
	virtual bool RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState) override;
	virtual FHTUIPlacementCheck RestoreObject(const FHTUIRemovedObjectState& State) override;

	/** Registers with the world's object subsystem. Called from BeginPlay; tests may call it directly. */
	bool RegisterAsHost();

	ASampleObject* FindObject(FHTUIObjectId ObjectId) const;
	int32 GetObjectCount() const { return Objects.Num(); }

	/** The room's floor area. Resize it in the viewport; only X and Y matter. */
	UPROPERTY(VisibleAnywhere, Category = "Sample Host")
	TObjectPtr<UBoxComponent> Room;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FHTUIPlacementCheck CheckFootprint(FName CatalogId, const FVector& Location) const;
	FHTUIPlacementCheck SpawnInternal(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform);
	const ASampleObject* GetDefaultsFor(FName CatalogId) const;

	/** Everything this host spawned, by id. */
	UPROPERTY(Transient)
	TMap<FHTUIObjectId, TObjectPtr<ASampleObject>> Objects;
};
