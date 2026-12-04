#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HTUIEventTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include <type_traits>
#include "HTUIEventChannel.generated.h"

/**
 * Modules broadcast and listen for events here and never call each other.
 * Wraps the messaging backend which only HTUIEventChannel.cpp talks to.
 */

UCLASS()
class HTUICORE_API UHTUIEventChannel : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// These are subject to change
	static constexpr int32 MaxBroadcastDepth = 8;   
	static constexpr int32 MaxRecentEvents = 50;    

	template <typename TMessage>
	void Broadcast(FGameplayTag Channel, const TMessage& Message)
	{
		static_assert(std::is_same_v<decltype(TMessage::Header), FHTUIEventHeader>,
			"Event payloads must start with an FHTUIEventHeader named Header.");

		TMessage Stamped = Message;
		Stamped.Header.Time = GetEventTime();
		BroadcastInternal(Channel, TMessage::StaticStruct(), &Stamped, Stamped.Header);
	}

	/** An Owner is optional. If it's destroyed the listener is skipped and removed. */
	template <typename TMessage>
	FHTUIListenerHandle Listen(FGameplayTag Channel,
		TFunction<void(FGameplayTag, const TMessage&)> Callback, const UObject* Owner = nullptr)
	{
		return ListenInternal(Channel, TMessage::StaticStruct(),
			[Inner = MoveTemp(Callback)](FGameplayTag Tag, const void* Data)
			{
				Inner(Tag, *static_cast<const TMessage*>(Data));
			},
			Owner);
	}

	void Unlisten(const FHTUIListenerHandle& Handle);

	TArray<FHTUIRecentEvent> GetRecentEvents() const { return RecentEvents; }
	int32 GetListenerCount(FGameplayTag Channel) const;

	virtual void Deinitialize() override;

private:
	using FErasedCallback = TFunction<void(FGameplayTag, const void*)>;

	struct FListener
	{
		int32 Id = INDEX_NONE;
		const UScriptStruct* Type = nullptr;
		TWeakObjectPtr<const UObject> Owner;
		bool bHasOwner = false;
		FErasedCallback Callback;
	};

	double GetEventTime() const;
	bool ValidateTag(FGameplayTag Channel) const;
	void BroadcastInternal(FGameplayTag Channel, const UScriptStruct* Type, const void* Data, const FHTUIEventHeader& Header);
	FHTUIListenerHandle ListenInternal(FGameplayTag Channel, const UScriptStruct* Type, FErasedCallback&& Callback, const UObject* Owner);
	void Dispatch(FGameplayTag Channel, const UWorld* SourceWorld, const UScriptStruct* Type, const void* Data);
	bool RemoveListener(FGameplayTag Channel, int32 Id);
	void RecordRecent(FGameplayTag Channel, const UScriptStruct* Type, const void* Data, double Time);

	TMap<FGameplayTag, TArray<FListener>> Listeners;
	TMap<FGameplayTag, TFunction<void()>> BackendUnregisters;
	TArray<FHTUIRecentEvent> RecentEvents;
	int32 LastListenerId = 0;
	int32 BroadcastDepth = 0;
};