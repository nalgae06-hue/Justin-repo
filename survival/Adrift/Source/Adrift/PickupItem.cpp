#include "PickupItem.h"
#include "Components/StaticMeshComponent.h"
#include "AdriftCharacter.h"
#include "AdriftGameMode.h"
#include "AdriftSettings.h"
#include "InventoryComponent.h"
#include "SurvivalComponent.h"

APickupItem::APickupItem()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void APickupItem::SetupAs(EItemId InItem, int32 InAmount, FRandomStream& Rng)
{
	Item = InItem;
	Amount = InAmount;
	const UAdriftSettings* S = UAdriftSettings::Get();
	UStaticMesh* M = nullptr;
	FVector Scale(1.f); // 실제 메시는 원래 크기
	FLinearColor Color(0.4f, 0.4f, 0.4f);
	switch (InItem)
	{
	case EItemId::Wood:
		M = S->StickMesh.LoadSynchronous();
		Color = FLinearColor(0.25f, 0.16f, 0.08f);
		if (!M)
		{
			M = AdriftAssets::Cylinder(); Scale = FVector(0.06f, 0.06f, 0.9f);
			SetActorRotation(FRotator(90.f, Rng.FRandRange(0.f, 360.f), 0.f)); // 세운 원기둥을 눕힘
		}
		break;
	case EItemId::Stone:
	case EItemId::Flint:
		M = S->PebbleMesh.LoadSynchronous();
		if (!M) { M = AdriftAssets::Sphere(); Scale = FVector(0.22f, 0.18f, 0.12f); }
		Color = InItem == EItemId::Flint ? FLinearColor(0.08f, 0.08f, 0.09f) : FLinearColor(0.35f, 0.33f, 0.3f);
		break;
	case EItemId::Coconut:
		M = S->CoconutMesh.LoadSynchronous();
		if (!M) { M = AdriftAssets::Sphere(); Scale = FVector(0.24f, 0.24f, 0.28f); }
		Color = FLinearColor(0.22f, 0.13f, 0.06f);
		break;
	default:
		M = AdriftAssets::Cube();
		Scale = FVector(0.3f);
		break;
	}
	Mesh->SetStaticMesh(M);
	Mesh->SetRelativeScale3D(Scale);
	if (M == AdriftAssets::Cylinder() || M == AdriftAssets::Sphere() || M == AdriftAssets::Cube())
	{
		Mesh->SetMaterial(0, AdriftAssets::Tinted(this, Color));
	}
}

FText APickupItem::GetInteractPrompt(const AAdriftCharacter* By) const
{
	if (!CustomPrompt.IsEmpty()) return CustomPrompt;
	return FText::Format(FText::FromString(TEXT("{0} 줍기")), AdriftDB::Item(Item).Name);
}

void APickupItem::Interact(AAdriftCharacter* By)
{
	if (!By) return;
	if (InstantFood > 0.f || InstantWater > 0.f)
	{
		By->Survival->Consume(InstantFood, InstantWater, 0.f);
	}
	if (Item != EItemId::None && Amount > 0)
	{
		const int32 Added = By->Inventory->Add(Item, Amount);
		if (Added <= 0)
		{
			By->Say(TEXT("더는 들 수 없다."));
			return;
		}
		By->Toast(FString::Printf(TEXT("+%d %s"), Added, *AdriftDB::Item(Item).Name.ToString()));
	}
	if (!Thought.IsEmpty()) By->Say(Thought);
	if (!StoryTag.IsNone())
	{
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnStoryEvent(StoryTag);
	}
	By->PlayFeedback(EFeedback::Pickup);
	if (!bReusable)
	{
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnPickupTaken(Home);
		Destroy();
	}
}

void APickupItem::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
}
