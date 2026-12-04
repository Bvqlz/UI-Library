#include "SampleObject.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASampleObject::ASampleObject()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// The engine's 1 m cube, scaled to SizeCm in FitMeshToSize.
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}

	// The cube's own material can't be tinted; this one has a "Color" parameter.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Tintable(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Tintable.Succeeded())
	{
		Mesh->SetMaterial(0, Tintable.Object);
	}
}

void ASampleObject::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	FitMeshToSize();
}

void ASampleObject::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void ASampleObject::FitMeshToSize()
{
	// The cube is centred on its origin, so lift it by half its height to sit on the floor.
	Mesh->SetRelativeScale3D(SizeCm / 100.0);
	Mesh->SetRelativeLocation(FVector(0.0, 0.0, SizeCm.Z * 0.5));
}

ASampleCart::ASampleCart()
{
	SizeCm = FVector(50.0, 90.0, 95.0);
	Color = FLinearColor(0.2f, 0.45f, 0.8f);
}

ASampleTable::ASampleTable()
{
	SizeCm = FVector(80.0, 160.0, 75.0);
	Color = FLinearColor(0.55f, 0.35f, 0.2f);
}

ASampleStool::ASampleStool()
{
	SizeCm = FVector(45.0, 45.0, 50.0);
	Color = FLinearColor(0.3f, 0.65f, 0.35f);
}
