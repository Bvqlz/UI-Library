#pragma once

#include "CoreMinimal.h"
#include "HTUIObjectTypes.generated.h"

class AActor;
class UTexture2D;

/**
 * Identifies one placed object for the length of a session.
 * The module hands these out; 0 means "no object". Wrapping the number in a
 * struct keeps ids from being mixed up with other ints, and lets us change
 * what's inside later without touching any function signatures.
 */
USTRUCT()
struct HTUIOBJECTS_API FHTUIObjectId
{
	GENERATED_BODY()

	FHTUIObjectId() = default;
	explicit FHTUIObjectId(int32 InValue) : Value(InValue) {}

	bool IsValid() const { return Value > 0; }
	int32 GetValue() const { return Value; }
	FString ToString() const { return FString::Printf(TEXT("Object %d"), Value); }

	bool operator==(const FHTUIObjectId& Other) const { return Value == Other.Value; }
	bool operator!=(const FHTUIObjectId& Other) const { return Value != Other.Value; }
	friend uint32 GetTypeHash(const FHTUIObjectId& Id) { return ::GetTypeHash(Id.Value); }

private:
	UPROPERTY()
	int32 Value = 0;
};

/** One thing the user can add to the room. The application fills these in. */
USTRUCT()
struct HTUIOBJECTS_API FHTUICatalogEntry
{
	GENERATED_BODY()

	/** Unique within the catalog, e.g. "Cart". */
	UPROPERTY()
	FName CatalogId;

	UPROPERTY()
	FText DisplayName;

	/** Picture for the catalog panel. Optional for now. */
	UPROPERTY()
	TSoftObjectPtr<UTexture2D> Thumbnail;

	/** What the host spawns for this entry. */
	UPROPERTY()
	TSoftClassPtr<AActor> ActorClass;

	UPROPERTY()
	FRotator DefaultRotation = FRotator::ZeroRotator;

	/** The module ignores entries without an id or an actor class. */
	bool HasRequiredFields() const { return !CatalogId.IsNone() && !ActorClass.IsNull(); }
};

/**
 * The host's answer to "can this go here?". Also used as the result of spawning
 * and restoring, since those can fail for the same kinds of reasons.
 */
USTRUCT()
struct HTUIOBJECTS_API FHTUIPlacementCheck
{
	GENERATED_BODY()

	UPROPERTY()
	bool bValid = false;

	/** Shown to the user when bValid is false, e.g. "Overlaps the Table". */
	UPROPERTY()
	FText Reason;

	static FHTUIPlacementCheck Valid() { FHTUIPlacementCheck Check; Check.bValid = true; return Check; }
	static FHTUIPlacementCheck Invalid(const FText& InReason) { FHTUIPlacementCheck Check; Check.Reason = InReason; return Check; }
};

/** Everything needed to bring a removed object back exactly as it was. */
USTRUCT()
struct HTUIOBJECTS_API FHTUIRemovedObjectState
{
	GENERATED_BODY()

	UPROPERTY()
	FHTUIObjectId ObjectId;

	UPROPERTY()
	FName CatalogId;

	UPROPERTY()
	FTransform Transform;
};
