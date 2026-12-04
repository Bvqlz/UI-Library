#include "HTUIObjectSubsystem.h"

DEFINE_LOG_CATEGORY(LogHTUIObjects);

#define LOCTEXT_NAMESPACE "HTUIObjects"

bool UHTUIObjectSubsystem::SetHost(TScriptInterface<IHTUIObjectHost> InHost)
{
	if (!InHost.GetObject() || !InHost.GetInterface())
	{
		UE_LOG(LogHTUIObjects, Warning, TEXT("SetHost called with something that isn't an IHTUIObjectHost."));
		return false;
	}

	if (Host.IsValid() && Host.GetObject() != InHost.GetObject())
	{
		UE_LOG(LogHTUIObjects, Warning, TEXT("%s tried to register as host, but %s already is. Only one host per world."),
			*GetNameSafe(InHost.GetObject()), *GetNameSafe(Host.GetObject()));
		return false;
	}

	// Weak, so the subsystem never keeps a destroyed host alive.
	Host = TWeakInterfacePtr<IHTUIObjectHost>(InHost);
	ReadCatalog();
	return true;
}

void UHTUIObjectSubsystem::ClearHost(const UObject* HostObject)
{
	if (HostObject && Host.GetObject() == HostObject)
	{
		Host.Reset();
		Catalog.Reset();
	}
}

const FHTUICatalogEntry* UHTUIObjectSubsystem::FindCatalogEntry(FName CatalogId) const
{
	return Catalog.FindByPredicate([CatalogId](const FHTUICatalogEntry& Entry) { return Entry.CatalogId == CatalogId; });
}

FHTUIPlacementCheck UHTUIObjectSubsystem::CheckPlacement(FName CatalogId, const FTransform& Proposed) const
{
	if (!Host.IsValid())
	{
		return NoHost();
	}
	if (!FindCatalogEntry(CatalogId))
	{
		return FHTUIPlacementCheck::Invalid(FText::Format(LOCTEXT("UnknownEntry", "\"{0}\" isn't in the catalog."), FText::FromName(CatalogId)));
	}
	return Host->CheckPlacement(CatalogId, Proposed);
}

FHTUIPlacementCheck UHTUIObjectSubsystem::PlaceObject(FName CatalogId, const FTransform& Transform, FHTUIObjectId& OutObjectId)
{
	OutObjectId = FHTUIObjectId();

	// Check first so an invalid spot never reaches SpawnObject.
	const FHTUIPlacementCheck Check = CheckPlacement(CatalogId, Transform);
	if (!Check.bValid)
	{
		return Check;
	}

	// Take the id before spawning. If the spawn fails the number is simply skipped,
	// which keeps the "never reused" rule simple.
	const FHTUIObjectId NewId(++LastObjectId);
	const FHTUIPlacementCheck Result = Host->SpawnObject(NewId, CatalogId, Transform);
	if (Result.bValid)
	{
		OutObjectId = NewId;
	}
	return Result;
}

bool UHTUIObjectSubsystem::RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState)
{
	if (!Host.IsValid() || !ObjectId.IsValid())
	{
		return false;
	}
	return Host->RemoveObject(ObjectId, OutState);
}

FHTUIPlacementCheck UHTUIObjectSubsystem::RestoreObject(const FHTUIRemovedObjectState& State)
{
	if (!Host.IsValid())
	{
		return NoHost();
	}
	if (!State.ObjectId.IsValid())
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("NoId", "There's nothing to restore."));
	}
	return Host->RestoreObject(State);
}

void UHTUIObjectSubsystem::ReadCatalog()
{
	Catalog.Reset();

	TSet<FName> SeenIds;
	for (const FHTUICatalogEntry& Entry : Host->GetCatalog())
	{
		if (!Entry.HasRequiredFields())
		{
			UE_LOG(LogHTUIObjects, Warning, TEXT("Skipping catalog entry \"%s\": it needs an id and an actor class."),
				*Entry.DisplayName.ToString());
			continue;
		}
		bool bAlreadySeen = false;
		SeenIds.Add(Entry.CatalogId, &bAlreadySeen);
		if (bAlreadySeen)
		{
			UE_LOG(LogHTUIObjects, Warning, TEXT("Skipping catalog entry \"%s\": that id is already used."), *Entry.CatalogId.ToString());
			continue;
		}
		Catalog.Add(Entry);
	}
}

FHTUIPlacementCheck UHTUIObjectSubsystem::NoHost()
{
	return FHTUIPlacementCheck::Invalid(LOCTEXT("NoHost", "No object host is registered."));
}

#undef LOCTEXT_NAMESPACE
