#include "HTUIHandResolver.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

namespace HTUIHandsPrivate
{
	constexpr int32 MaxSteps = 32;

	EHTUIHand FromMotionSource(const UObject* Object)
	{
		static const FName MotionSourceName(TEXT("MotionSource"));
		const FProperty* Property = Object->GetClass()->FindPropertyByName(MotionSourceName);
		if (const FNameProperty* NameProperty = CastField<FNameProperty>(Property))
		{
			return HTUIHands::FromText(NameProperty->GetPropertyValue_InContainer(Object).ToString());
		}
		if (const FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			return HTUIHands::FromText(StrProperty->GetPropertyValue_InContainer(Object));
		}
		return EHTUIHand::None;
	}

	EHTUIHand FromStep(const UObject* Object)
	{
		const EHTUIHand FromSource = FromMotionSource(Object);
		return FromSource != EHTUIHand::None ? FromSource : HTUIHands::FromText(Object->GetName());
	}
}

EHTUIHand HTUIHands::FromText(const FString& Text)
{
	const bool bLeft = Text.Contains(TEXT("Left"), ESearchCase::IgnoreCase);
	const bool bRight = Text.Contains(TEXT("Right"), ESearchCase::IgnoreCase);
	if (bLeft == bRight)
	{
		return EHTUIHand::None;
	}
	return bLeft ? EHTUIHand::Left : EHTUIHand::Right;
}

EHTUIHand HTUIHands::FromObject(const UObject* Object)
{
	// Component -> its attach parents -> its owner, and an owner attached to something continues up that chain.
	const UObject* Step = Object;
	for (int32 Count = 0; Step && Count < HTUIHandsPrivate::MaxSteps; ++Count)
	{
		const EHTUIHand Hand = HTUIHandsPrivate::FromStep(Step);
		if (Hand != EHTUIHand::None)
		{
			return Hand;
		}

		if (const USceneComponent* Scene = Cast<USceneComponent>(Step))
		{
			Step = Scene->GetAttachParent() ? static_cast<const UObject*>(Scene->GetAttachParent()) : Scene->GetOwner();
		}
		else if (const UActorComponent* Component = Cast<UActorComponent>(Step))
		{
			Step = Component->GetOwner();
		}
		else if (const AActor* Actor = Cast<AActor>(Step))
		{
			const USceneComponent* Root = Actor->GetRootComponent();
			Step = Root ? Root->GetAttachParent() : nullptr;
		}
		else
		{
			Step = nullptr;
		}
	}
	return EHTUIHand::None;
}
