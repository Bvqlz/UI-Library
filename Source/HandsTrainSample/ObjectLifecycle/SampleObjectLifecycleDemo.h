#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HTUIObjectTypes.h"
#include "SampleObjectLifecycleDemo.generated.h"

class ACameraActor;
class AHUD;
class ASampleObjectHost;
class UCanvas;
class UHTUIObjectSubsystem;

/**
 * A scripted, hands-free tour of the object lifecycle module for showing on a
 * desktop. Until the catalog panel and drag preview exist (OBJ-2 to OBJ-4), it
 * plays their part: it moves a preview box around, asks the module whether each
 * spot is valid, and places, refuses, removes and restores objects.
 *
 * Start it from the console in any level: Sample.ObjectLifecycleDemo
 */
UCLASS()
class HANDSTRAINSAMPLE_API ASampleObjectLifecycleDemo : public AActor
{
	GENERATED_BODY()

public:
	ASampleObjectLifecycleDemo();

	virtual void Tick(float DeltaSeconds) override;

	/** Half the room's size in cm. The demo's room is 5 m x 5 m. */
	UPROPERTY(EditAnywhere, Category = "Demo")
	FVector2D RoomHalfExtent = FVector2D(250.0, 250.0);

	/** Slows the whole tour down or speeds it up. */
	UPROPERTY(EditAnywhere, Category = "Demo")
	float SpeedScale = 1.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FStep
	{
		FString Caption;
		float Seconds = 2.0f;
		TFunction<void()> OnStart;

		// The catalog entry this step is about, highlighted in the catalog panel.
		FName HighlightCatalogId;

		// Optional preview that slides from A to B, checked every frame.
		FName PreviewCatalogId;
		FVector2D PreviewFrom = FVector2D::ZeroVector;
		FVector2D PreviewTo = FVector2D::ZeroVector;
	};

	void BuildSteps();
	void StartStep(int32 Index);
	FHTUIObjectId Place(FName CatalogId, FVector2D At);
	void UpdatePreview(const FStep& Step, float Alpha);
	void ShowLine(const FString& Line, const FColor& Color);
	void DrawRoom() const;
	void DrawOverlay(AHUD* HUD, UCanvas* Canvas);
	void SetUpCamera();
	FVector RoomPoint(FVector2D Local) const;
	FVector SizeOf(FName CatalogId) const;
	FString NameOf(FName CatalogId) const;

	UPROPERTY(Transient)
	TObjectPtr<ASampleObjectHost> Host;

	UPROPERTY(Transient)
	TObjectPtr<UHTUIObjectSubsystem> Objects;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TArray<FStep> Steps;
	int32 CurrentStep = INDEX_NONE;
	float StepTime = 0.0f;

	/** Results so far, newest last, shown on screen. */
	TArray<TPair<FString, FColor>> History;

	// The preview being shown this frame, and the host's answer for it.
	bool bPreviewActive = false;
	FName PreviewCatalogId;
	FVector PreviewLocation = FVector::ZeroVector;
	FHTUIPlacementCheck PreviewCheck;

	FHTUIObjectId TableId;
	FHTUIRemovedObjectState RemovedTable;
};
