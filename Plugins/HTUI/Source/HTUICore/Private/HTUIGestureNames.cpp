#include "HTUIGestureNames.h"

#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"

const TCHAR* const HTUIGestureNames::OverrideTagPrefix = TEXT("HTUIGesture.");

namespace HTUIGestureNamesPrivate
{
	FName FirstOverride(const TArray<FName>& Tags)
	{
		for (const FName& Tag : Tags)
		{
			FString Text = Tag.ToString();
			if (Text.RemoveFromStart(HTUIGestureNames::OverrideTagPrefix) && !Text.IsEmpty())
			{
				return FName(*Text);
			}
		}
		return NAME_None;
	}
}

FName HTUIGestureNames::FromTags(const UObject* Object)
{
	const AActor* Actor = Cast<AActor>(Object);
	if (const UActorComponent* Component = Cast<UActorComponent>(Object))
	{
		const FName FromComponent = HTUIGestureNamesPrivate::FirstOverride(Component->ComponentTags);
		if (!FromComponent.IsNone())
		{
			return FromComponent;
		}
		Actor = Component->GetOwner();
	}
	return Actor ? HTUIGestureNamesPrivate::FirstOverride(Actor->Tags) : NAME_None;
}

FName HTUIGestureNames::FromClass(const UObject* Object)
{
	if (!Object)
	{
		return NAME_None;
	}

	// Use the native class, so a Blueprint subclass of IsdkRayInteractable still reads as Ray.
	const UClass* Class = Object->GetClass();
	while (Class && !Class->HasAnyClassFlags(CLASS_Native))
	{
		Class = Class->GetSuperClass();
	}

	// IsdkPokeInteractable -> Poke, IsdkRayInteractable -> Ray, IsdkGrabbableComponent -> Grab
	FString Name = Class ? Class->GetName() : FString();
	Name.RemoveFromStart(TEXT("Isdk"));
	Name.RemoveFromEnd(TEXT("Component"));
	Name.RemoveFromEnd(TEXT("Interactable"));
	Name.RemoveFromEnd(TEXT("bable"));   // Grabbable -> Grab
	return Name.IsEmpty() ? NAME_None : FName(*Name);
}

FName HTUIGestureNames::For(const UObject* Object, FName Fallback)
{
	const FName FromTagOverride = FromTags(Object);
	if (!FromTagOverride.IsNone())
	{
		return FromTagOverride;
	}
	const FName FromNativeClass = FromClass(Object);
	return FromNativeClass.IsNone() ? Fallback : FromNativeClass;
}
