#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakInterfacePtr.h"
#include "HTUIObjectHost.h"
#include "HTUIObjectSubsystem.generated.h"

HTUIOBJECTS_API DECLARE_LOG_CATEGORY_EXTERN(LogHTUIObjects, Log, All);

/**
 * The object lifecycle module's entry point, one per world.
 *
 * The application's host registers itself with SetHost. After that, this
 * subsystem reads the catalog, hands out object ids, and does every check,
 * spawn, removal and restore by asking the host. It never spawns or destroys
 * an actor itself.
 */
UCLASS()
class HTUIOBJECTS_API UHTUIObjectSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Register the application's host. Only one at a time; a second one is refused. */
	bool SetHost(TScriptInterface<IHTUIObjectHost> InHost);

	/** Unregister, e.g. when the host leaves the level. Ignored if it isn't the current host. */
	void ClearHost(const UObject* HostObject);

	bool HasHost() const { return Host.IsValid(); }

	/** The catalog as read from the host when it registered, minus any broken entries. */
	const TArray<FHTUICatalogEntry>& GetCatalog() const { return Catalog; }

	const FHTUICatalogEntry* FindCatalogEntry(FName CatalogId) const;

	/** Asks the host. Safe to call every frame. */
	FHTUIPlacementCheck CheckPlacement(FName CatalogId, const FTransform& Proposed) const;

	/** Checks, then asks the host to spawn. On success OutObjectId is the new object's id. */
	FHTUIPlacementCheck PlaceObject(FName CatalogId, const FTransform& Transform, FHTUIObjectId& OutObjectId);

	/** Asks the host to remove the object. OutState is what RestoreObject needs later. */
	bool RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState);

	/** Asks the host to bring a removed object back with its old id. */
	FHTUIPlacementCheck RestoreObject(const FHTUIRemovedObjectState& State);

private:
	void ReadCatalog();
	static FHTUIPlacementCheck NoHost();

	TWeakInterfacePtr<IHTUIObjectHost> Host;
	TArray<FHTUICatalogEntry> Catalog;

	/** Last id handed out. Ids are never reused within a session. */
	int32 LastObjectId = 0;
};
