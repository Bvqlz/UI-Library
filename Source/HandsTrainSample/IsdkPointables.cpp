/*
Copyright (c) Meta Platforms, Inc. and affiliates.
All rights reserved.

This source code is licensed under the license found in the
LICENSE file in the root directory of this source tree.
*/

#include "IsdkPointables.h"
#include "HTUIGestureNames.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"

TArray<UActorComponent*> IsdkPointables::Find(const AActor* Actor)
{
	TArray<UActorComponent*> Result;
	if (!IsValid(Actor))
	{
		return Result;
	}

	TInlineComponentArray<UActorComponent*> Components(Actor);
	for (UActorComponent* Component : Components)
	{
		if (Component && Component->Implements<UIsdkIPointable>())
		{
			Result.Add(Component);
		}
	}
	return Result;
}

IIsdkIPointable* IsdkPointables::AsPointable(UActorComponent* Component)
{
	return Cast<IIsdkIPointable>(Component);
}

UActorComponent* IsdkPointables::SourceOf(const FIsdkInteractionPointerEvent& PointerEvent)
{
	return Cast<UActorComponent>(PointerEvent.Interactable.GetObject());
}

FName IsdkPointables::MethodOf(const UObject* Interactable)
{
	// The HTUI core's gesture bridge names pointer gestures by the same rule, so the validator's method
	// and the library's gesture name for one interaction match (IsdkRayInteractable -> Ray, ...).
	return HTUIGestureNames::FromClass(Interactable);
}
