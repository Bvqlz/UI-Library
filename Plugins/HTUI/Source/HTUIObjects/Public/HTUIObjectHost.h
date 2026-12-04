#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HTUIObjectTypes.h"
#include "HTUIObjectHost.generated.h"

// C++ only: Blueprints can't implement this interface.
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UHTUIObjectHost : public UInterface
{
	GENERATED_BODY()
};

/**
 * What an application implements so the object lifecycle module can work in it.
 * The application owns the catalog and the rules; the module never decides
 * what an object is or where it may go. It asks through these functions.
 */
class HTUIOBJECTS_API IHTUIObjectHost
{
	GENERATED_BODY()

public:
	/** Everything the user can add. */
	virtual TArray<FHTUICatalogEntry> GetCatalog() const = 0;

	/**
	 * Would this entry be allowed at this transform? Must not change anything,
	 * because it's called over and over while the user drags a preview.
	 */
	virtual FHTUIPlacementCheck CheckPlacement(FName CatalogId, const FTransform& Proposed) const = 0;

	/**
	 * Create the object for real. The module chooses ObjectId; the host keeps
	 * track of which actor it belongs to. Can still fail if the room changed
	 * since the last check.
	 */
	virtual FHTUIPlacementCheck SpawnObject(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform) = 0;

	/** Take the object out of the room, filling OutState so it can be restored. */
	virtual bool RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState) = 0;

	/** Bring a removed object back with the same id and transform. */
	virtual FHTUIPlacementCheck RestoreObject(const FHTUIRemovedObjectState& State) = 0;
};
