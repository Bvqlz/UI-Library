#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HTUIObjectTypes.h"
#include "SampleObject.generated.h"

class UStaticMeshComponent;

/**
 * A stand-in piece of room furniture for the sample app: a coloured box of a
 * given size, resting on the floor at the actor's location. Each subclass
 * below is one catalog entry.
 */
UCLASS(Abstract)
class HANDSTRAINSAMPLE_API ASampleObject : public AActor
{
	GENERATED_BODY()

public:
	ASampleObject();

	/** Depth (X), width (Y) and height (Z) in cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Sample Object")
	FVector SizeCm = FVector(50.0, 50.0, 50.0);

	UPROPERTY(EditDefaultsOnly, Category = "Sample Object")
	FLinearColor Color = FLinearColor::Gray;

	/** Set by the host when it spawns this object. */
	FHTUIObjectId ObjectId;
	FName CatalogId;

	/** Half the floor footprint in cm, used by the host's overlap rule. */
	FVector2D GetFootprintHalfExtent() const { return FVector2D(SizeCm.X, SizeCm.Y) * 0.5; }

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Sample Object")
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	void FitMeshToSize();
};

UCLASS()
class HANDSTRAINSAMPLE_API ASampleCart : public ASampleObject
{
	GENERATED_BODY()
public:
	ASampleCart();
};

UCLASS()
class HANDSTRAINSAMPLE_API ASampleTable : public ASampleObject
{
	GENERATED_BODY()
public:
	ASampleTable();
};

UCLASS()
class HANDSTRAINSAMPLE_API ASampleStool : public ASampleObject
{
	GENERATED_BODY()
public:
	ASampleStool();
};
