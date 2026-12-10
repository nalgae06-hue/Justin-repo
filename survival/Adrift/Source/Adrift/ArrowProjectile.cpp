#include "ArrowProjectile.h"
#include "AdriftSettings.h"
#include "AdriftTypes.h"
#include "Creature.h"
#include "PickupItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AArrowProjectile::AArrowProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	InitialLifeSpan = 12.f;
}

void AArrowProjectile::Launch(const FVector& Velocity, float InDamage, AActor* InShooter)
{
	Vel = Velocity;
	Damage = InDamage;
	Shooter = InShooter;
	if (UStaticMesh* M = UAdriftSettings::Part(TEXT("Arrow")))
	{
		Mesh->SetStaticMesh(M); // 화살촉이 +X
	}
	else
	{
		Mesh->SetStaticMesh(AdriftAssets::Cylinder());
		Mesh->SetRelativeScale3D(FVector(0.015f, 0.015f, 0.75f));
		Mesh->SetRelativeRotation(FRotator(-90.f, 0, 0));
		Mesh->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.3f, 0.2f, 0.1f)));
	}
	SetActorRotation(Vel.Rotation());
}

void AArrowProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bStuck) return;
	const FVector From = GetActorLocation();
	Vel += FVector(0, 0, -980.f * 0.55f) * DeltaSeconds; // 가벼운 포물선
	const FVector To = From + Vel * DeltaSeconds;

	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Arrow), false, this);
	if (Shooter.IsValid()) Q.AddIgnoredActor(Shooter.Get());
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Q))
	{
		bStuck = true;
		SetActorLocation(Hit.ImpactPoint - Vel.GetSafeNormal() * 30.f);
		if (ACreature* C = Cast<ACreature>(Hit.GetActor()))
		{
			C->TakeHit(Damage, Shooter.Get(), Hit.ImpactPoint);
			Destroy();
			return;
		}
		// 땅·나무에 꽂힌 화살은 절반쯤 다시 쓸 수 있다
		if (FMath::FRand() < 0.5f)
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (APickupItem* P = GetWorld()->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(GetActorRotation(), GetActorLocation()), SP))
			{
				FRandomStream R(FMath::Rand());
				P->SetupAs(EItemId::Arrow, 1, R);
				P->CustomPrompt = FText::FromString(TEXT("화살 뽑기"));
			}
			Destroy();
			return;
		}
		SetLifeSpan(20.f);
		return;
	}
	SetActorLocationAndRotation(To, Vel.Rotation());
}

// ------------------------------------------------------------------ 구덩이

ADigSite::ADigSite()
{
	Hole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hole"));
	RootComponent = Hole;
	Hole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hole->SetCastShadow(false);
}

bool ADigSite::Deepen()
{
	if (Depth >= 3) return false;
	++Depth;
	if (UStaticMesh* M = UAdriftSettings::Part(TEXT("DigHole")))
	{
		Hole->SetStaticMesh(M); // 지름 약 150cm 흙더미 고리 + 어두운 구덩이
		Hole->SetRelativeScale3D(FVector(0.7f + Depth * 0.25f, 0.7f + Depth * 0.25f, 0.6f + Depth * 0.35f));
	}
	else
	{
		Hole->SetStaticMesh(AdriftAssets::Sphere());
		Hole->SetRelativeScale3D(FVector(0.8f + Depth * 0.3f, 0.8f + Depth * 0.3f, 0.06f));
		Hole->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.06f, 0.045f, 0.03f)));
	}
	return true;
}
