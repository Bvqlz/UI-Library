#include "SampleObjectHost.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "HTUIObjectSubsystem.h"
#include "SampleObject.h"

#define LOCTEXT_NAMESPACE "SampleObjectHost"

namespace SampleObjectHostPrivate
{
	FHTUICatalogEntry MakeEntry(FName Id, const FText& Name, TSubclassOf<ASampleObject> Class)
	{
		FHTUICatalogEntry Entry;
		Entry.CatalogId = Id;
		Entry.DisplayName = Name;
		Entry.ActorClass = Class.Get();
		// No thumbnails yet. A rendered picture of each object can come later.
		return Entry;
	}

	const TArray<FHTUICatalogEntry>& SampleCatalog()
	{
		static const TArray<FHTUICatalogEntry> Catalog = {
			MakeEntry(TEXT("Cart"), LOCTEXT("Cart", "Instrument cart"), ASampleCart::StaticClass()),
			MakeEntry(TEXT("Table"), LOCTEXT("Table", "Side table"), ASampleTable::StaticClass()),
			MakeEntry(TEXT("Stool"), LOCTEXT("Stool", "Stool"), ASampleStool::StaticClass()),
		};
		return Catalog;
	}

	const FHTUICatalogEntry* FindEntry(FName CatalogId)
	{
		return SampleCatalog().FindByPredicate([CatalogId](const FHTUICatalogEntry& Entry) { return Entry.CatalogId == CatalogId; });
	}
}

ASampleObjectHost::ASampleObjectHost()
{
	PrimaryActorTick.bCanEverTick = false;

	// A 6 m x 6 m room by default. The box is only a marker: no collision, hidden in game.
	Room = CreateDefaultSubobject<UBoxComponent>(TEXT("Room"));
	Room->SetBoxExtent(FVector(300.0, 300.0, 5.0));
	Room->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Room->SetHiddenInGame(true);
	SetRootComponent(Room);
}

void ASampleObjectHost::BeginPlay()
{
	Super::BeginPlay();
	RegisterAsHost();
}

void ASampleObjectHost::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHTUIObjectSubsystem* Subsystem = GetWorld()->GetSubsystem<UHTUIObjectSubsystem>())
	{
		Subsystem->ClearHost(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool ASampleObjectHost::RegisterAsHost()
{
	UHTUIObjectSubsystem* Subsystem = GetWorld()->GetSubsystem<UHTUIObjectSubsystem>();
	return Subsystem && Subsystem->SetHost(this);
}

TArray<FHTUICatalogEntry> ASampleObjectHost::GetCatalog() const
{
	return SampleObjectHostPrivate::SampleCatalog();
}

FHTUIPlacementCheck ASampleObjectHost::CheckPlacement(FName CatalogId, const FTransform& Proposed) const
{
	return CheckFootprint(CatalogId, Proposed.GetLocation());
}

FHTUIPlacementCheck ASampleObjectHost::SpawnObject(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform)
{
	if (!ObjectId.IsValid() || Objects.Contains(ObjectId))
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("BadId", "That object id can't be used."));
	}

	// Check again: the room may have changed since the preview was last checked.
	const FHTUIPlacementCheck Check = CheckFootprint(CatalogId, Transform.GetLocation());
	if (!Check.bValid)
	{
		return Check;
	}
	return SpawnInternal(ObjectId, CatalogId, Transform);
}

bool ASampleObjectHost::RemoveObject(FHTUIObjectId ObjectId, FHTUIRemovedObjectState& OutState)
{
	ASampleObject* Object = FindObject(ObjectId);
	if (!Object)
	{
		return false;
	}

	OutState.ObjectId = ObjectId;
	OutState.CatalogId = Object->CatalogId;
	OutState.Transform = Object->GetActorTransform();

	Objects.Remove(ObjectId);
	Object->Destroy();
	return true;
}

FHTUIPlacementCheck ASampleObjectHost::RestoreObject(const FHTUIRemovedObjectState& State)
{
	if (Objects.Contains(State.ObjectId))
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("AlreadyThere", "That object is already in the room."));
	}

	// Something may have been placed where it used to be.
	const FHTUIPlacementCheck Check = CheckFootprint(State.CatalogId, State.Transform.GetLocation());
	if (!Check.bValid)
	{
		return Check;
	}
	return SpawnInternal(State.ObjectId, State.CatalogId, State.Transform);
}

ASampleObject* ASampleObjectHost::FindObject(FHTUIObjectId ObjectId) const
{
	const TObjectPtr<ASampleObject>* Found = Objects.Find(ObjectId);
	return Found ? Found->Get() : nullptr;
}

const ASampleObject* ASampleObjectHost::GetDefaultsFor(FName CatalogId) const
{
	const FHTUICatalogEntry* Entry = SampleObjectHostPrivate::FindEntry(CatalogId);
	UClass* Class = Entry ? Entry->ActorClass.LoadSynchronous() : nullptr;
	return Class ? Cast<ASampleObject>(Class->GetDefaultObject()) : nullptr;
}

FHTUIPlacementCheck ASampleObjectHost::CheckFootprint(FName CatalogId, const FVector& Location) const
{
	// Reads only. Nothing in here may change the room.
	const ASampleObject* Defaults = GetDefaultsFor(CatalogId);
	if (!Defaults)
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("Unknown", "The sample app doesn't know that object."));
	}
	const FVector2D Half = Defaults->GetFootprintHalfExtent();

	// Rule 1: the whole footprint is inside the room.
	const FVector RoomCenter = Room->GetComponentLocation();
	const FVector RoomExtent = Room->GetScaledBoxExtent();
	if (FMath::Abs(Location.X - RoomCenter.X) + Half.X > RoomExtent.X
		|| FMath::Abs(Location.Y - RoomCenter.Y) + Half.Y > RoomExtent.Y)
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("Outside", "Outside the room."));
	}

	// Rule 2: it doesn't overlap anything already placed. Touching edges is fine.
	for (const TPair<FHTUIObjectId, TObjectPtr<ASampleObject>>& Pair : Objects)
	{
		const ASampleObject* Other = Pair.Value;
		if (!Other)
		{
			continue;
		}
		const FVector2D OtherHalf = Other->GetFootprintHalfExtent();
		const FVector OtherLocation = Other->GetActorLocation();
		if (FMath::Abs(Location.X - OtherLocation.X) < Half.X + OtherHalf.X
			&& FMath::Abs(Location.Y - OtherLocation.Y) < Half.Y + OtherHalf.Y)
		{
			const FHTUICatalogEntry* OtherEntry = SampleObjectHostPrivate::FindEntry(Other->CatalogId);
			const FText OtherName = OtherEntry ? OtherEntry->DisplayName : FText::FromName(Other->CatalogId);
			return FHTUIPlacementCheck::Invalid(FText::Format(LOCTEXT("Overlaps", "Overlaps the {0}."), OtherName));
		}
	}

	return FHTUIPlacementCheck::Valid();
}

FHTUIPlacementCheck ASampleObjectHost::SpawnInternal(FHTUIObjectId ObjectId, FName CatalogId, const FTransform& Transform)
{
	const FHTUICatalogEntry* Entry = SampleObjectHostPrivate::FindEntry(CatalogId);
	UClass* Class = Entry ? Entry->ActorClass.LoadSynchronous() : nullptr;
	if (!Class || !Class->IsChildOf(ASampleObject::StaticClass()))
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("NoClass", "The sample app can't build that object."));
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASampleObject* Object = GetWorld()->SpawnActor<ASampleObject>(Class, Transform, Params);
	if (!Object)
	{
		return FHTUIPlacementCheck::Invalid(LOCTEXT("SpawnFailed", "The object couldn't be created."));
	}

	Object->ObjectId = ObjectId;
	Object->CatalogId = CatalogId;
	Objects.Add(ObjectId, Object);
	return FHTUIPlacementCheck::Valid();
}

#undef LOCTEXT_NAMESPACE
