#include "Creature.h"
#include "AdriftCharacter.h"
#include "AdriftGameMode.h"
#include "AdriftSettings.h"
#include "BuildPiece.h"
#include "InventoryComponent.h"
#include "IslandGenerator.h"
#include "SurvivalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

ACreature::ACreature()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bRunPhysicsWithNoController = true;   // 컨트롤러 없이 직접 움직인다
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0.f, 360.f, 0.f);
	M->MaxStepHeight = 60.f;
	M->SetWalkableFloorAngle(50.f);

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // 조준 · 공격 판정
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (GetMesh()) GetMesh()->SetVisibility(false);

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(GetCapsuleComponent());
}

UStaticMeshComponent* ACreature::AddPart(FName Key, UStaticMesh* Fallback, const FVector& Loc, const FRotator& Rot, const FVector& FallbackScale, const FLinearColor& FallbackColor)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Visual);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	if (UStaticMesh* Real = UAdriftSettings::Part(Key))
	{
		C->SetStaticMesh(Real);
	}
	else
	{
		// 생성기를 아직 돌리지 않았을 때: 기본 도형
		C->SetStaticMesh(Fallback);
		C->SetRelativeScale3D(FallbackScale);
		C->SetMaterial(0, AdriftAssets::Tinted(this, FallbackColor));
	}
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

ACreature::FLimb& ACreature::AddLimb(TArray<FLimb>& Into, UStaticMeshComponent* C, float Phase, float Amp, bool bRoll)
{
	FLimb L;
	L.Comp = C; L.Rest = C->GetRelativeRotation(); L.Phase = Phase; L.Amp = Amp; L.bRoll = bRoll;
	return Into.Add_GetRef(L);
}

void ACreature::Setup(ECreatureKind InKind, AIslandGenerator* InIsland, bool bInCaveDweller)
{
	Kind = InKind;
	Island = InIsland;
	bCaveDweller = bInCaveDweller;
	Home = GetActorLocation();
	Quirk = FMath::FRand();
	LastYaw = GetActorRotation().Yaw;
	UCapsuleComponent* Cap = GetCapsuleComponent();
	UStaticMesh* Sph = AdriftAssets::Sphere();
	UStaticMesh* Cyl = AdriftAssets::Cylinder();
	const bool bReal = UAdriftSettings::Part(TEXT("Boar_Body")) != nullptr;
	// 기본 도형 대체 시 피벗 보정 (원통은 중심 기준)
	auto Off = [bReal](float Z) { return bReal ? 0.f : Z; };

	switch (Kind)
	{
	case ECreatureKind::Boar:
	{
		Cap->SetCapsuleSize(38.f, 42.f);
		Visual->SetRelativeLocation(FVector(0, 0, -42.f));
		MaxHealth = 90.f; AttackDamage = 14.f; AttackRange = 150.f; AttackCooldownTime = 1.6f;
		WalkSpeed = 140.f; RunSpeed = 560.f; AggroRange = 650.f;
		const FLinearColor Fur(0.16f, 0.11f, 0.08f);
		AddPart(TEXT("Boar_Body"), Sph, FVector(0, 0, 58.f), FRotator::ZeroRotator, FVector(1.3f, 0.55f, 0.62f), Fur);
		Head = AddPart(TEXT("Boar_Head"), Sph, FVector(52.f + (bReal ? 0.f : 20.f), 0, 66.f), FRotator(-8.f, 0, 0), FVector(0.5f, 0.34f, 0.36f), Fur);
		for (int32 i = 0; i < 4; ++i)
		{
			const float X = i < 2 ? 36.f : -34.f, Y = (i % 2) ? 16.f : -16.f;
			UStaticMeshComponent* L = AddPart(TEXT("Boar_Leg"), Cyl, FVector(X, Y, 48.f + Off(-23.f)), FRotator::ZeroRotator, FVector(0.11f, 0.11f, 0.46f), Fur * 0.7f);
			AddLimb(Legs, L, (i == 0 || i == 3) ? 0.f : PI, 28.f);
		}
		break;
	}
	case ECreatureKind::Crab:
	{
		Cap->SetCapsuleSize(28.f, 14.f);
		Visual->SetRelativeLocation(FVector(0, 0, -14.f));
		MaxHealth = 22.f; AttackDamage = 5.f; AttackRange = 95.f; AttackCooldownTime = 1.1f;
		WalkSpeed = 110.f; RunSpeed = 240.f; AggroRange = 330.f;
		GetCharacterMovement()->bOrientRotationToMovement = false; // 게는 옆걸음
		const FLinearColor Shell(0.55f, 0.16f, 0.07f);
		AddPart(TEXT("Crab_Body"), Sph, FVector(0, 0, 14.f), FRotator::ZeroRotator, FVector(0.32f, 0.44f, 0.16f), Shell);
		for (int32 i = 0; i < 6; ++i)
		{
			const bool bLeft = i < 3;
			const float X = -10.f + (i % 3) * 8.f;
			UStaticMeshComponent* L = AddPart(TEXT("Crab_Leg"), Cyl, FVector(X, bLeft ? 14.f : -14.f, 14.f), FRotator(0, bLeft ? 0.f : 180.f, 0), FVector(0.04f, 0.04f, 0.3f), Shell * 0.8f);
			if (!bReal) L->SetRelativeRotation(FRotator(0, 0, bLeft ? -60.f : 60.f));
			AddLimb(Legs, L, (i % 2) ? 0.f : PI, 14.f, true);
		}
		for (int32 s = 0; s < 2; ++s)
		{
			UStaticMeshComponent* C = AddPart(TEXT("Crab_Claw"), Sph, FVector(14.f, s ? -12.f : 12.f, 16.f), FRotator(0, s ? -25.f : 25.f, 0), FVector(0.18f, 0.1f, 0.08f), Shell);
			AddLimb(Arms, C, s * PI, 10.f);
		}
		break;
	}
	case ECreatureKind::Hollow:
	{
		Cap->SetCapsuleSize(32.f, 88.f);
		Visual->SetRelativeLocation(FVector(0, 0, -88.f));
		MaxHealth = 120.f; AttackDamage = 17.f; AttackRange = 170.f; AttackCooldownTime = 1.3f;
		WalkSpeed = FMath::FRandRange(120.f, 175.f); RunSpeed = FMath::FRandRange(330.f, 420.f); AggroRange = bCaveDweller ? 1500.f : 2600.f;
		if (SetupHollowBody()) break;
		const FLinearColor Skin(0.3f, 0.31f, 0.27f);
		AddPart(TEXT("Hollow_Torso"), Cyl, FVector(0, 0, 92.f + Off(31.f)), FRotator(-14.f, 0, 0), FVector(0.36f, 0.24f, 0.62f), Skin);
		Head = AddPart(TEXT("Hollow_Head"), Sph, FVector(14.f, 0, 152.f + Off(12.f)), FRotator(-20.f, 0, 8.f), FVector(0.22f, 0.2f, 0.26f), Skin);
		for (int32 s = 0; s < 2; ++s)
		{
			UStaticMeshComponent* A = AddPart(TEXT("Hollow_Arm"), Cyl, FVector(10.f, s ? -21.f : 21.f, 144.f + Off(-33.f)), FRotator(20.f, 0, s ? -6.f : 6.f), FVector(0.09f, 0.09f, 0.66f), Skin);
			AddLimb(Arms, A, s * PI, 14.f);
			UStaticMeshComponent* L = AddPart(TEXT("Hollow_Leg"), Cyl, FVector(0, s ? -10.f : 10.f, 92.f + Off(-45.f)), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.9f), Skin * 0.6f);
			AddLimb(Legs, L, s * PI, 26.f);
		}
		break;
	}
	case ECreatureKind::Goat:
	case ECreatureKind::Dog:
	{
		// 멧돼지 부품을 다른 비율로: 염소는 다리가 길고 몸이 가늘다, 들개는 낮고 길다
		const bool bGoat = Kind == ECreatureKind::Goat;
		const float HH = bGoat ? 46.f : 38.f;
		Cap->SetCapsuleSize(bGoat ? 30.f : 26.f, HH);
		Visual->SetRelativeLocation(FVector(0, 0, -HH));
		if (bGoat) { MaxHealth = 45.f; AttackDamage = 8.f; AttackRange = 130.f; AttackCooldownTime = 1.5f; WalkSpeed = 120.f; RunSpeed = 620.f; AggroRange = 750.f; }
		else { MaxHealth = 55.f; AttackDamage = 9.f; AttackRange = 140.f; AttackCooldownTime = 0.85f; WalkSpeed = 170.f; RunSpeed = 610.f; AggroRange = 1300.f; }
		const FLinearColor Fur = bGoat ? FLinearColor(0.42f, 0.34f, 0.24f) : FLinearColor(0.22f, 0.2f, 0.18f);
		auto Sc = [](UStaticMeshComponent* C, const FVector& V) { C->SetRelativeScale3D(C->GetRelativeScale3D() * V); };
		const float BodyZ = bGoat ? 70.f : 55.f, LegZ = bGoat ? 62.f : 48.f, LegS = bGoat ? 1.3f : 1.05f;
		Sc(AddPart(TEXT("Boar_Body"), Sph, FVector(0, 0, BodyZ), FRotator::ZeroRotator, FVector(1.3f, 0.55f, 0.62f), Fur),
			bGoat ? FVector(0.78f, 0.72f, 0.72f) : FVector(0.85f, 0.55f, 0.55f));
		Head = AddPart(TEXT("Boar_Head"), Sph, FVector((bGoat ? 44.f : 46.f) + (bReal ? 0.f : 14.f), 0, BodyZ + (bGoat ? 26.f : 12.f)), FRotator(bGoat ? 18.f : -2.f, 0, 0), FVector(0.5f, 0.34f, 0.36f), Fur);
		Sc(Head, bGoat ? FVector(0.6f, 0.62f, 0.7f) : FVector(0.62f, 0.5f, 0.55f));
		for (int32 i = 0; i < 4; ++i)
		{
			const float X = i < 2 ? 30.f : -30.f, Y = (i % 2) ? 11.f : -11.f;
			UStaticMeshComponent* L = AddPart(TEXT("Boar_Leg"), Cyl, FVector(X, Y, LegZ + Off(-23.f * LegS)), FRotator::ZeroRotator, FVector(0.11f, 0.11f, 0.46f), Fur * 0.7f);
			Sc(L, FVector(0.65f, 0.65f, LegS));
			AddLimb(Legs, L, (i == 0 || i == 3) ? 0.f : PI, bGoat ? 30.f : 34.f);
		}
		break;
	}
	case ECreatureKind::Snake:
	{
		Cap->SetCapsuleSize(22.f, 22.f);
		Visual->SetRelativeLocation(FVector(0, 0, -22.f));
		MaxHealth = 28.f; AttackDamage = 9.f; AttackRange = 120.f; AttackCooldownTime = 1.4f;
		WalkSpeed = 70.f; RunSpeed = 260.f; AggroRange = 330.f;
		const FLinearColor Scale(0.2f, 0.24f, 0.1f), Belly(0.5f, 0.45f, 0.28f);
		Head = AddPart(TEXT("Snake_Head"), Sph, FVector(10.f, 0, 3.5f), FRotator::ZeroRotator, FVector(0.16f, 0.11f, 0.07f), Scale * 0.8f);
		const bool bRealSeg = UAdriftSettings::Part(TEXT("Snake_Seg")) != nullptr; // 실제 마디는 한 종류: 꼬리 쪽으로 줄인다
		for (int32 i = 0; i < 14; ++i)
		{
			const float T = i / 13.f;
			const float Th = FMath::Lerp(0.11f, 0.035f, T * T);
			const FVector P(-6.f - i * 10.f, 0, 2.6f - T * 1.2f);
			UStaticMeshComponent* S = AddPart(TEXT("Snake_Seg"), Sph, P, FRotator::ZeroRotator, FVector(0.14f, Th, Th * 0.75f), (i % 3 == 1) ? Belly * 0.6f : Scale);
			if (bRealSeg) S->SetRelativeScale3D(FVector(1.f, Th / 0.11f, Th / 0.11f));
			Segs.Add(S); SegRest.Add(P);
		}
		SegAmp = 11.f;
		break;
	}
	case ECreatureKind::Gull:
	{
		Cap->SetCapsuleSize(14.f, 10.f);
		Visual->SetRelativeLocation(FVector(0, 0, -10.f));
		Cap->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Cap->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
		Cap->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GetCharacterMovement()->bOrientRotationToMovement = false;
		MaxHealth = 8.f; AttackDamage = 0.f; WalkSpeed = 0.f; RunSpeed = 0.f; AggroRange = 0.f;
		const FLinearColor White(0.85f, 0.86f, 0.84f), Grey(0.42f, 0.45f, 0.48f);
		AddPart(TEXT("Gull_Body"), Sph, FVector(0, 0, 10.f), FRotator::ZeroRotator, FVector(0.3f, 0.12f, 0.12f), White);
		Head = AddPart(TEXT("Gull_Head"), Sph, FVector(15.f, 0, 14.f), FRotator::ZeroRotator, FVector(0.09f, 0.075f, 0.08f), White);
		AddPart(TEXT("Gull_Beak"), Cyl, FVector(21.f, 0, 13.f), FRotator(-90.f, 0, 0), FVector(0.02f, 0.02f, 0.07f), FLinearColor(0.75f, 0.55f, 0.1f));
		AddPart(TEXT("Gull_Tail"), Sph, FVector(-16.f, 0, 10.f), FRotator::ZeroRotator, FVector(0.12f, 0.08f, 0.02f), Grey);
		for (int32 s = 0; s < 2; ++s)
		{
			USceneComponent* Pivot = NewObject<USceneComponent>(this);
			Pivot->SetupAttachment(Visual);
			Pivot->SetRelativeLocation(FVector(2.f, s ? -5.f : 5.f, 13.f));
			Pivot->RegisterComponent();
			UStaticMeshComponent* W = AddPart(TEXT("Gull_Wing"), Sph, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.16f, 0.42f, 0.02f), Grey);
			W->AttachToComponent(Pivot, FAttachmentTransformRules::KeepRelativeTransform);
			W->SetRelativeLocation(FVector(0, s ? -21.f : 21.f, 0));
			Wings.Add(W);
		}
		Orbit = FMath::FRandRange(0.f, 2.f * PI);
		OrbitR = FMath::FRandRange(500.f, 1400.f);
		Alt = FMath::FRandRange(700.f, 1500.f);
		break;
	}
	case ECreatureKind::Turtle:
	{
		Cap->SetCapsuleSize(42.f, 20.f);
		Visual->SetRelativeLocation(FVector(0, 0, -20.f));
		MaxHealth = 80.f; AttackDamage = 0.f; WalkSpeed = 45.f; RunSpeed = 85.f; AggroRange = 380.f;
		GetCharacterMovement()->RotationRate = FRotator(0.f, 60.f, 0.f);
		const FLinearColor Shell(0.24f, 0.2f, 0.11f), Skin(0.36f, 0.38f, 0.3f);
		AddPart(TEXT("Turtle_Shell"), Sph, FVector(0, 0, 16.f), FRotator::ZeroRotator, FVector(0.95f, 0.75f, 0.32f), Shell);
		AddPart(TEXT("Turtle_Plastron"), Sph, FVector(0, 0, 9.f), FRotator::ZeroRotator, FVector(0.85f, 0.66f, 0.12f), FLinearColor(0.55f, 0.5f, 0.32f));
		Head = AddPart(TEXT("Turtle_Head"), Sph, FVector(52.f, 0, 13.f), FRotator::ZeroRotator, FVector(0.22f, 0.15f, 0.14f), Skin);
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bFront = i < 2, bLeft = i % 2 == 0;
			UStaticMeshComponent* F = AddPart(TEXT("Turtle_Flipper"), Sph, FVector(bFront ? 26.f : -30.f, bLeft ? 38.f : -38.f, 8.f),
				FRotator(0, bLeft ? (bFront ? 35.f : 140.f) : (bFront ? -35.f : -140.f), 0), FVector(bFront ? 0.42f : 0.24f, 0.14f, 0.04f), Skin);
			if (!bFront && UAdriftSettings::Part(TEXT("Turtle_Flipper"))) F->SetRelativeScale3D(FVector(0.57f, 0.8f, 1.f));
			AddLimb(Legs, F, bLeft == bFront ? 0.f : PI, bFront ? 26.f : 14.f, true);
		}
		break;
	}
	case ECreatureKind::Lizard:
	{
		Cap->SetCapsuleSize(30.f, 18.f);
		Visual->SetRelativeLocation(FVector(0, 0, -18.f));
		MaxHealth = 70.f; AttackDamage = 12.f; AttackRange = 140.f; AttackCooldownTime = 1.3f;
		WalkSpeed = 90.f; RunSpeed = 470.f; AggroRange = 600.f;
		const FLinearColor Skin(0.22f, 0.21f, 0.15f);
		AddPart(TEXT("Lizard_Body"), Sph, FVector(0, 0, 16.f), FRotator::ZeroRotator, FVector(0.95f, 0.36f, 0.22f), Skin);
		Head = AddPart(TEXT("Lizard_Head"), Sph, FVector(62.f, 0, 20.f), FRotator(-4.f, 0, 0), FVector(0.38f, 0.17f, 0.12f), Skin * 1.1f);
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bLeft = i % 2 == 0;
			UStaticMeshComponent* L = AddPart(TEXT("Lizard_Leg"), Cyl, FVector(i < 2 ? 28.f : -26.f, bLeft ? 13.f : -13.f, 13.f), FRotator(0, 0, bLeft ? -40.f : 40.f), FVector(0.07f, 0.07f, 0.24f), Skin * 0.8f);
			AddLimb(Legs, L, (i == 0 || i == 3) ? 0.f : PI, 30.f);
		}
		for (int32 i = 0; i < 7; ++i)
		{
			const float T = i / 6.f;
			const FVector P(-50.f - i * 15.f, 0, 15.f - T * 7.f);
			UStaticMeshComponent* S = AddPart(TEXT("Lizard_Tail"), Sph, P, FRotator::ZeroRotator, FVector(0.2f, FMath::Lerp(0.2f, 0.04f, T), FMath::Lerp(0.15f, 0.035f, T)), Skin);
			if (UAdriftSettings::Part(TEXT("Lizard_Tail"))) S->SetRelativeScale3D(FVector(1.f, FMath::Lerp(1.f, 0.2f, T), FMath::Lerp(1.f, 0.25f, T)));
			Segs.Add(S); SegRest.Add(P);
		}
		SegAmp = 9.f;
		break;
	}
	}
	if (Head) HeadRest = Head->GetRelativeRotation();
	Health = MaxHealth;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	PickWanderTarget();
	ThinkTimer = FMath::FRand() * 0.3f;
}

FString ACreature::DisplayName() const
{
	switch (Kind)
	{
	case ECreatureKind::Boar: return TEXT("멧돼지");
	case ECreatureKind::Crab: return TEXT("야자집게");
	case ECreatureKind::Hollow: return TEXT("할로우");
	case ECreatureKind::Goat: return TEXT("야생 염소");
	case ECreatureKind::Dog: return TEXT("들개");
	case ECreatureKind::Snake: return TEXT("독사");
	case ECreatureKind::Gull: return TEXT("갈매기");
	case ECreatureKind::Turtle: return TEXT("바다거북");
	case ECreatureKind::Lizard: return TEXT("왕도마뱀");
	}
	return FString();
}

AAdriftCharacter* ACreature::Player() const
{
	return Cast<AAdriftCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

bool ACreature::FireNear(const FVector& P, float Radius, FVector& OutFire) const
{
	for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
	{
		if (!It->IsLit() || It->IsPreview()) continue;
		if (FVector::DistSquared2D(It->GetActorLocation(), P) < Radius * Radius) { OutFire = It->GetActorLocation(); return true; }
	}
	return false;
}

void ACreature::PickWanderTarget()
{
	const float R = (Kind == ECreatureKind::Crab || Kind == ECreatureKind::Turtle) ? 700.f : Kind == ECreatureKind::Snake ? 400.f : bCaveDweller ? 500.f : Kind == ECreatureKind::Goat ? 1200.f : 1800.f;
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const FVector2D Off = FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * R;
		FVector T = Home + FVector(Off.X, Off.Y, 0.f);
		if (!bCaveDweller && Island.IsValid())
		{
			const float Z = Island->GroundZ(T.X, T.Y);
			if (Z < 60.f) continue; // 바다로는 가지 않는다
			if ((Kind == ECreatureKind::Crab || Kind == ECreatureKind::Turtle) && Z > 450.f) continue; // 게 · 거북은 해변에
			T.Z = Z;
		}
		MoveTarget = T;
		return;
	}
	MoveTarget = Home;
}

void ACreature::MoveToward(const FVector& Target, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const FVector D = (Target - GetActorLocation()).GetSafeNormal2D();
	if (D.IsNearlyZero()) return;
	AddMovementInput(D, 1.f);
	if (Kind == ECreatureKind::Crab)
	{
		// 몸은 진행 방향과 직각 (옆걸음)
		const FRotator Want = FRotator(0.f, D.Rotation().Yaw - 90.f, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, GetWorld()->GetDeltaSeconds(), 4.f));
	}
}

void ACreature::Think(AAdriftCharacter* P)
{
	const FVector Me = GetActorLocation();
	const float Dist = P ? FVector::Dist(P->GetActorLocation(), Me) : 1e9f;
	static const bool bPassive = FParse::Param(FCommandLine::Get(), TEXT("shotzoo")); // 점검용: 공격하지 않는다
	const bool bPlayerAlive = !bPassive && P && !P->Survival->bDead && P->AreControlsEnabled();

	switch (Kind)
	{
	case ECreatureKind::Hollow:
		if (bPlayerAlive && Dist < AggroRange) State = EState::Chase;
		else if (State == EState::Chase && Dist > AggroRange * 1.3f) { State = EState::Wander; PickWanderTarget(); }
		break;
	case ECreatureKind::Boar:
		if (Health < MaxHealth * 0.3f) { if (State != EState::Flee) { State = EState::Flee; StateTime = 0.f; } }
		else if (bPlayerAlive && (bProvoked || Dist < AggroRange * 0.55f)) { if (State != EState::Chase) { State = EState::Chase; StateTime = 0.f; } }
		if (State == EState::Chase && (StateTime > 14.f || Dist > 3000.f)) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		if (State == EState::Flee && StateTime > 8.f) { State = EState::Wander; PickWanderTarget(); }
		break;
	case ECreatureKind::Goat:
		// 사람을 보면 달아난다. 궁지에 몰리면(아주 가까이서 맞으면) 들이받는다
		if (bPlayerAlive && bProvoked && Dist < 260.f && Health > MaxHealth * 0.4f) { if (State != EState::Chase) { State = EState::Chase; StateTime = 0.f; } }
		else if (bPlayerAlive && (Dist < AggroRange || bProvoked)) { if (State != EState::Flee) { State = EState::Flee; StateTime = 0.f; } }
		if (State == EState::Chase && StateTime > 3.f) { State = EState::Flee; StateTime = 0.f; }
		if (State == EState::Flee && StateTime > 7.f && Dist > AggroRange) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		break;
	case ECreatureKind::Dog:
		if (Health < MaxHealth * 0.25f) { if (State != EState::Flee) { State = EState::Flee; StateTime = 0.f; } }
		else if (bPlayerAlive && (bProvoked || Dist < AggroRange)) { if (State != EState::Chase) { State = EState::Chase; StateTime = 0.f; } }
		if (State == EState::Chase && (StateTime > 25.f || Dist > 3500.f)) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		if (State == EState::Flee && StateTime > 10.f) { State = EState::Wander; PickWanderTarget(); }
		break;
	case ECreatureKind::Crab:
		if (bPlayerAlive && (Dist < AggroRange || (bProvoked && Dist < 1000.f))) State = EState::Chase;
		else if (State == EState::Chase) { State = EState::Wander; PickWanderTarget(); }
		break;
	case ECreatureKind::Snake:
		// 똬리를 틀고 기다리다 가까이 오면 문다. 멀리 쫓지는 않는다
		if (bPlayerAlive && (Dist < AggroRange || (bProvoked && Dist < 700.f))) { if (State != EState::Chase) { State = EState::Chase; StateTime = 0.f; } }
		else if (State == EState::Chase) { State = EState::Idle; StateTime = 0.f; bProvoked = false; }
		if (State == EState::Chase && StateTime > 6.f) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		break;
	case ECreatureKind::Turtle:
		if (bPlayerAlive && (Dist < AggroRange || bProvoked)) { if (State != EState::Flee) { State = EState::Flee; StateTime = 0.f; } }
		if (State == EState::Flee && StateTime > 10.f && Dist > AggroRange) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		break;
	case ECreatureKind::Lizard:
		if (Health < MaxHealth * 0.25f) { if (State != EState::Flee) { State = EState::Flee; StateTime = 0.f; } }
		else if (bPlayerAlive && (bProvoked || Dist < AggroRange * 0.6f)) { if (State != EState::Chase) { State = EState::Chase; StateTime = 0.f; } }
		if (State == EState::Chase && (StateTime > 9.f || Dist > 2200.f)) { State = EState::Wander; bProvoked = false; PickWanderTarget(); }
		if (State == EState::Flee && StateTime > 8.f) { State = EState::Wander; PickWanderTarget(); }
		break;
	case ECreatureKind::Gull:
		break;
	}
	if (State == EState::Wander && FVector::Dist2D(Me, MoveTarget) < 120.f)
	{
		State = EState::Idle; StateTime = 0.f;
	}
	const float IdleFor = Kind == ECreatureKind::Snake ? 25.f : 6.f; // 뱀은 오래 똬리를 튼다
	if (State == EState::Idle && StateTime > FMath::FRandRange(2.f, IdleFor)) { State = EState::Wander; PickWanderTarget(); }
}

void ACreature::TryAttack(AAdriftCharacter* P, float Dist)
{
	if (AttackCooldown > 0.f || Dist > AttackRange || AttackDamage <= 0.f) return;
	AttackCooldown = AttackCooldownTime * FMath::FRandRange(0.85f, 1.2f);
	AttackAnim = 1.f;
	AttackSide = FMath::RandBool() ? 1 : 0;
	float D = AttackDamage * FMath::FRandRange(0.85f, 1.15f);
	float ArmorF = 1.f;
	AdriftDB::BestArmor([P](EItemId Id) { return P->Inventory->Count(Id); }, ArmorF);
	D *= ArmorF;
	static const TCHAR* Causes[] = { TEXT("멧돼지의 엄니에 받혔다"), TEXT("집게에 물린 상처가 곪았다"), TEXT("할로우에게 물어뜯겼다"),
		TEXT("염소 뿔에 받혀 굴러떨어졌다"), TEXT("들개 떼에게 물려 쓰러졌다"), TEXT("독사에게 물려 독이 퍼졌다"),
		TEXT("갈매기"), TEXT("바다거북"), TEXT("왕도마뱀에게 물려 끌려갔다") };
	P->Survival->ApplyDamage(D, Causes[FMath::Clamp((int32)Kind, 0, (int32)UE_ARRAY_COUNT(Causes) - 1)]);
	if (Kind == ECreatureKind::Snake) P->Survival->Poison = FMath::Min(P->Survival->Poison + 14.f, 30.f);
	const FVector Push = (P->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (Kind == ECreatureKind::Boar || Kind == ECreatureKind::Goat) P->LaunchCharacter(Push * 520.f + FVector(0, 0, 220.f), true, true);
	else if (Kind == ECreatureKind::Hollow) P->LaunchCharacter(Push * 180.f, true, false);
	P->OnHurtBy(this);
}

void ACreature::TakeHit(float Amount, AActor* From, const FVector& HitPoint)
{
	if (bDead || Amount <= 0.f) return;
	Health -= Amount;
	HitFlash = 0.25f;
	bProvoked = true;
	const FVector Away = (GetActorLocation() - (From ? From->GetActorLocation() : HitPoint)).GetSafeNormal2D();
	if (Kind != ECreatureKind::Gull) LaunchCharacter(Away * (Kind == ECreatureKind::Crab ? 250.f : Kind == ECreatureKind::Turtle ? 40.f : 160.f) + FVector(0, 0, 60.f), true, false);
	if (Health <= 0.f) Die(false);
}

void ACreature::Burn()
{
	if (bDead || Kind != ECreatureKind::Hollow || bCaveDweller) return;
	bBurning = true;
	Die(true);
}

void ACreature::Die(bool bBurned)
{
	if (bDead) return;
	bDead = true;
	State = EState::Dead;
	DeathTime = 0.f;
	bLooted = bBurned; // 타서 무너진 것은 뒤질 게 없다
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	if (AAdriftCharacter* P = Player())
	{
		if (!bBurned && Kind == ECreatureKind::Hollow) P->Say(TEXT("쓰러졌다. 너덜너덜한 옷... 이건 사람이었다."), 3.5f);
	}
	SetLifeSpan(bBurned ? 5.f : 180.f);
}

FText ACreature::GetInteractPrompt(const AAdriftCharacter* By) const
{
	if (Kind == ECreatureKind::Hollow) return FText::FromString(TEXT("시신 뒤지기"));
	return FText::FromString(FString::Printf(TEXT("%s 해체하기"), *DisplayName()));
}

bool ACreature::CanInteract(const AAdriftCharacter* By) const
{
	return bDead && !bLooted && DeathTime > 0.6f;
}

void ACreature::Interact(AAdriftCharacter* By)
{
	if (!CanInteract(By)) return;
	bLooted = true;
	UInventoryComponent* Inv = By->Inventory;
	const bool bBlade = Inv->Count(EItemId::FlintKnife) > 0 || Inv->Count(EItemId::Machete) > 0;
	auto Give = [&](EItemId Id, int32 N)
	{
		if (N <= 0) return;
		const int32 Got = Inv->Add(Id, N);
		if (Got > 0) By->Toast(FString::Printf(TEXT("+%d %s"), Got, *AdriftDB::Item(Id).Name.ToString()));
	};
	switch (Kind)
	{
	case ECreatureKind::Boar:
		Give(EItemId::RawMeat, 3 + (bBlade ? 2 : 0));
		Give(EItemId::Hide, 2 + (bBlade ? 1 : 0));
		Give(EItemId::Bone, 2);
		By->Say(bBlade ? TEXT("칼이 있어 깔끔하게 발라냈다.") : TEXT("맨손으로 뜯어내니 엉망이다. 칼이 있었다면..."), 3.f);
		break;
	case ECreatureKind::Crab:
		Give(EItemId::RawMeat, 1);
		break;
	case ECreatureKind::Goat:
		Give(EItemId::RawMeat, 2 + (bBlade ? 1 : 0));
		Give(EItemId::Hide, 2);
		Give(EItemId::Bone, 2);
		break;
	case ECreatureKind::Dog:
		Give(EItemId::RawMeat, 1 + (bBlade ? 1 : 0));
		Give(EItemId::Hide, 1);
		Give(EItemId::Bone, 2);
		break;
	case ECreatureKind::Snake:
		Give(EItemId::RawMeat, 1);
		Give(EItemId::Hide, 1);
		break;
	case ECreatureKind::Gull:
		Give(EItemId::RawMeat, 1);
		break;
	case ECreatureKind::Turtle:
		Give(EItemId::RawMeat, 4 + (bBlade ? 1 : 0));
		Give(EItemId::Bone, 3);
		By->Say(TEXT("등딱지가 단단하다. 고기는 많다."), 3.f);
		break;
	case ECreatureKind::Lizard:
		Give(EItemId::RawMeat, 2 + (bBlade ? 1 : 0));
		Give(EItemId::Hide, 2);
		Give(EItemId::Bone, 1);
		break;
	case ECreatureKind::Hollow:
	{
		Give(EItemId::Bone, 2);
		static const EItemId Loot[] = { EItemId::Rope, EItemId::Bandage, EItemId::Arrow, EItemId::IronOre, EItemId::Coal, EItemId::Flint };
		static const int32 LootN[] = { 2, 1, 4, 2, 2, 2 };
		const int32 k = FMath::RandRange(0, UE_ARRAY_COUNT(Loot) - 1);
		Give(Loot[k], LootN[k]);
		if (FMath::FRand() < 0.3f) Give(EItemId::IronIngot, 1);
		By->Say(TEXT("주머니에 녹슨 이름표가 있다. '코랄 에어'가 아니다. 훨씬 오래된 것이다."), 4.f);
		break;
	}
	}
	By->PlayFeedback(EFeedback::Pickup);
	SetLifeSpan(1.5f);
}

void ACreature::CheckSpikes()
{
	for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
	{
		if (It->Piece != EBuildPiece::SpikeFence || It->IsPreview()) continue;
		// 울타리는 길이 300cm: 로컬 좌표로 상자 판정
		const FVector L = It->GetActorTransform().InverseTransformPosition(GetActorLocation());
		if (FMath::Abs(L.X) < 170.f && FMath::Abs(L.Y) < 75.f && L.Z < 200.f)
		{
			TakeHit(Kind == ECreatureKind::Crab ? 30.f : 16.f, *It, It->GetActorLocation());
			return;
		}
	}
}

void ACreature::Animate(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	const float T = GetWorld()->GetTimeSeconds();
	if (HollowMesh) { PoseHollow(DeltaSeconds); }
	const float CycleRate = Kind == ECreatureKind::Crab ? 0.09f : Kind == ECreatureKind::Hollow ? 0.035f : Kind == ECreatureKind::Dog ? 0.065f
		: Kind == ECreatureKind::Lizard ? 0.07f : Kind == ECreatureKind::Turtle ? 0.12f : Kind == ECreatureKind::Snake ? 0.06f : 0.05f;
	WalkCycle += DeltaSeconds * Speed * CycleRate;
	const float Move = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 1.f), 0.f, 1.6f);
	const float Move1 = FMath::Min(Move, 1.f);

	// 회전할 때 몸이 안쪽으로 기운다
	const float Yaw = GetActorRotation().Yaw;
	const float YawRate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / FMath::Max(DeltaSeconds, 1e-3f);
	LastYaw = Yaw;
	const float LeanWant = Kind == ECreatureKind::Gull ? FMath::Clamp(-YawRate * 0.6f, -35.f, 35.f) : FMath::Clamp(-YawRate * 0.05f, -12.f, 12.f) * Move1;
	Lean = FMath::FInterpTo(Lean, LeanWant, DeltaSeconds, 4.f);
	// 풀 뜯기 (멈춰 있을 때) · 뱀은 똬리
	const bool bGrazer = Kind == ECreatureKind::Boar || Kind == ECreatureKind::Goat || Kind == ECreatureKind::Turtle;
	const bool bGrazing = bGrazer && State == EState::Idle && FMath::Sin(T * 0.45f + Quirk * 6.f) > -0.3f;
	const bool bCoiled = Kind == ECreatureKind::Snake && (State == EState::Idle || bDead);
	Graze = FMath::FInterpTo(Graze, (bGrazing || bCoiled) ? 1.f : 0.f, DeltaSeconds, bCoiled ? 1.2f : 2.f);
	Rise = FMath::FInterpTo(Rise, (State == EState::Chase && !bDead) ? 1.f : 0.f, DeltaSeconds, 5.f);

	for (const FLimb& L : Legs)
	{
		const float A = FMath::Sin(WalkCycle + L.Phase) * L.Amp * (Kind == ECreatureKind::Turtle ? FMath::Max(Move, 0.15f * (1.f - Graze)) : Move);
		L.Comp->SetRelativeRotation(L.bRoll ? L.Rest + FRotator(0, A * 0.6f, A) : L.Rest + FRotator(A, 0, 0));
	}
	const bool bReach = Kind == ECreatureKind::Hollow && State == EState::Chase;
	for (const FLimb& L : Arms)
	{
		const float Swing = FMath::Sin(WalkCycle * 0.5f + L.Phase) * L.Amp;
		const float Lunge = AttackAnim * (Kind == ECreatureKind::Crab ? 35.f : 40.f);
		FRotator R = L.Rest + FRotator((bReach ? 60.f : 0.f) + Swing + Lunge, 0, 0);
		if (Kind == ECreatureKind::Crab) R = L.Rest + FRotator(0, Swing * 0.3f - Lunge, 0);
		L.Comp->SetRelativeRotation(R);
	}

	// 뱀 몸통 · 도마뱀 꼬리: 뒤로 흘러가는 물결
	if (Segs.Num() > 0 && Segs.Num() == SegRest.Num())
	{
		const bool bSnake = Kind == ECreatureKind::Snake;
		const float Wave = WalkCycle * (bSnake ? 1.f : 0.8f) + T * (bSnake ? 0.7f : 1.4f);
		const float Amp = SegAmp * ((bSnake ? 0.35f : 0.5f) + 0.85f * Move1);
		FVector Prev = Head ? Head->GetRelativeLocation() : FVector(20.f, 0, 10.f);
		for (int32 i = 0; i < Segs.Num(); ++i)
		{
			const float K = (i + 1.f) / Segs.Num();
			FVector P = SegRest[i];
			P.Y += FMath::Sin(Wave - i * 0.55f) * Amp * (bSnake ? 1.f : K);
			if (bSnake)
			{
				// 고개를 들면 앞쪽 마디가 S 자로 선다
				if (i < 4) P.Z += Rise * (4 - i) * 6.f;
				// 똬리: 나선으로 감긴다
				const float A = i * 0.55f;
				const float R = 13.f + i * 2.6f;
				const FVector C(FMath::Cos(A) * R - 8.f, FMath::Sin(A) * R, 2.6f + FMath::Max(0, 5 - i) * 2.5f);
				P = FMath::Lerp(P, C, Graze * (1.f - Rise));
			}
			Segs[i]->SetRelativeLocation(P);
			const FVector D = Prev - P;
			Segs[i]->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(FMath::Atan2(D.Z, D.Size2D())), FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)), 0.f));
			Prev = P;
		}
	}

	// 갈매기 날개: 날갯짓과 활공을 번갈아
	for (int32 s = 0; s < Wings.Num(); ++s)
	{
		const float Glide = FMath::Sin(T * 0.35f + Orbit) > 0.2f ? 1.f : 0.f;
		const float Flap = bDead ? -70.f + FMath::Sin(T * 3.f + s) * 5.f : FMath::Lerp(FMath::Sin(T * 9.f + Quirk * 4.f) * 42.f, 6.f + FMath::Sin(T * 1.3f) * 3.f, Glide);
		if (USceneComponent* Pivot = Wings[s]->GetAttachParent()) Pivot->SetRelativeRotation(FRotator(0, 0, s ? -Flap : Flap));
	}

	if (Head)
	{
		FRotator R = HeadRest;
		FVector HL = Head->GetRelativeLocation();
		switch (Kind)
		{
		case ECreatureKind::Hollow: R += FRotator(FMath::Sin(T * 1.7f) * 6.f, FMath::Sin(T * 0.9f) * 12.f, FMath::Sin(T * 1.3f) * 10.f); break;
		case ECreatureKind::Boar: R += FRotator(-AttackAnim * 30.f + FMath::Sin(WalkCycle * 2.f) * 3.f * Move - Graze * (30.f + FMath::Sin(T * 3.f) * 5.f), 0, 0); break;
		case ECreatureKind::Goat: R += FRotator(-AttackAnim * 40.f + FMath::Sin(WalkCycle * 2.f) * 4.f * Move - Graze * (45.f + FMath::Sin(T * 2.6f) * 6.f), FMath::Sin(T * 0.6f + Quirk * 5.f) * 15.f * (1.f - Move1), 0); break;
		case ECreatureKind::Dog: R += FRotator(FMath::Sin(WalkCycle * 2.f) * 4.f * Move - Rise * 12.f + AttackAnim * 20.f, FMath::Sin(T * 0.7f + Quirk * 5.f) * 25.f * (1.f - Move1), 0); break;
		case ECreatureKind::Lizard:
			R += FRotator(AttackAnim * 18.f, FMath::Sin(WalkCycle * 0.8f + T * 1.4f + 1.2f) * 12.f * (0.4f + Move1), 0);
			HL.X = 62.f + AttackAnim * 22.f;
			break;
		case ECreatureKind::Turtle:
			R += FRotator(-Graze * 18.f + FMath::Sin(T * 0.8f) * 4.f, FMath::Sin(T * 0.5f + Quirk * 4.f) * 20.f * (1.f - Move1), 0);
			HL.X = FMath::FInterpTo(HL.X, (State == EState::Flee || bDead) ? 38.f : 52.f, DeltaSeconds, 3.f); // 겁나면 목을 움츠린다
			break;
		case ECreatureKind::Snake:
		{
			const float Wave = WalkCycle + T * 0.7f;
			HL = FVector(10.f + AttackAnim * 45.f, FMath::Sin(Wave + 0.55f) * SegAmp * 0.5f * (1.f - Rise), 3.5f + Rise * 28.f + AttackAnim * 4.f);
			HL = FMath::Lerp(HL, FVector(2.f, 4.f, 19.f), Graze * (1.f - Rise));
			R += FRotator(Rise * -15.f + AttackAnim * 10.f, FMath::Sin(T * 1.1f + Quirk * 3.f) * 18.f * (1.f - AttackAnim), 0);
			break;
		}
		case ECreatureKind::Gull: R += FRotator(0, FMath::Sin(T * 0.8f + Quirk * 5.f) * 25.f, 0); break;
		default: break;
		}
		Head->SetRelativeLocationAndRotation(HL, R);
	}

	// 몸 흔들림 · 피격 · 죽음
	FRotator Body = FRotator::ZeroRotator;
	FVector Offset = FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
	switch (Kind)
	{
	case ECreatureKind::Hollow:
		if (!this->HollowMesh) Body.Roll = FMath::Sin(WalkCycle * 0.5f) * 6.f * Move; // 비틀거림
		break;
	case ECreatureKind::Boar:
	case ECreatureKind::Goat:
	case ECreatureKind::Dog:
	case ECreatureKind::Lizard:
	{
		// 걸음마다 들썩이고, 달릴 때는 앞뒤로 흔들린다 · 숨쉬기
		const float Bob = Kind == ECreatureKind::Dog ? 5.f : Kind == ECreatureKind::Goat ? 4.f : Kind == ECreatureKind::Lizard ? 1.5f : 3.f;
		Offset.Z += FMath::Abs(FMath::Sin(WalkCycle)) * Bob * FMath::Min(Move, 1.4f) + FMath::Sin(T * 2.1f + Quirk * 4.f) * 0.6f;
		Body.Pitch += FMath::Sin(WalkCycle * 2.f) * (Kind == ECreatureKind::Dog ? 3.5f : 1.5f) * Move1 - Graze * 3.f;
		Body.Roll += Lean;
		if (Kind == ECreatureKind::Lizard) Body.Yaw = FMath::Sin(WalkCycle) * 9.f * Move1;
		break;
	}
	case ECreatureKind::Turtle:
		Offset.Z += FMath::Abs(FMath::Sin(WalkCycle)) * 2.5f * FMath::Max(Move1, 0.2f * (1.f - Graze));
		Body.Pitch = FMath::Sin(WalkCycle) * 2.f * Move1;
		break;
	case ECreatureKind::Gull:
		Body.Roll = Lean;
		Body.Pitch = -FlyFall * 0.02f;
		break;
	default:
		break;
	}
	Body.Pitch += HitFlash * 20.f;
	if (bDead)
	{
		const float F = FMath::Clamp(DeathTime / 0.7f, 0.f, 1.f);
		if (Kind == ECreatureKind::Hollow && this->HollowMesh)
		{
			// 무릎이 먼저 꺾이고, 앞으로 고꾸라진다
			const float K = FMath::Clamp(DeathTime / 0.35f, 0.f, 1.f);
			const float Fall = FMath::Clamp((DeathTime - 0.25f) / 0.6f, 0.f, 1.f);
			Body.Pitch = -86.f * Fall * Fall;
			Offset.Z -= 34.f * FMath::Sin(K * PI * 0.5f);
		}
		else if (Kind == ECreatureKind::Hollow) Body.Pitch = -85.f * FMath::Pow(F, 2.f);
		else if (Kind == ECreatureKind::Crab || Kind == ECreatureKind::Snake) Body.Roll = 180.f * F;
		else if (Kind == ECreatureKind::Turtle) Body.Roll = 8.f * F;
		else if (Kind == ECreatureKind::Gull) Body.Roll = 80.f * F;
		else Body.Roll = 90.f * FMath::Pow(F, 2.f);
		if (bBurning) Offset.Z -= DeathTime * 30.f; // 재로 내려앉는다
	}
	Visual->SetRelativeLocationAndRotation(Offset, Body);
}

void ACreature::TickGull(float Dt, AAdriftCharacter* P)
{
	const FVector Cur = GetActorLocation();
	if (bDead)
	{
		// 힘없이 떨어진다
		const float G = Island.IsValid() ? FMath::Max(Island->GroundZ(Cur.X, Cur.Y), -30.f) + 8.f : Cur.Z;
		if (Cur.Z > G)
		{
			FlyFall = FMath::Min(FlyFall + Dt * 980.f, 2500.f);
			SetActorLocation(FVector(Cur.X, Cur.Y, FMath::Max(G, Cur.Z - FlyFall * Dt)));
		}
		else FlyFall = 0.f;
		return;
	}
	// 사람이 가까이 오면 높이 날아오른다
	const float PD = P ? FVector::Dist2D(P->GetActorLocation(), Cur) : 1e9f;
	const float WantAlt = Alt + (PD < 1000.f || bProvoked ? 900.f : 0.f);
	Orbit += Dt * 520.f / OrbitR;
	const FVector C = Home + FVector(FMath::Cos(Orbit) * OrbitR, FMath::Sin(Orbit) * OrbitR * 0.7f, 0.f);
	const float GZ = Island.IsValid() ? FMath::Max(Island->GroundZ(C.X, C.Y), 0.f) : Home.Z;
	const FVector Want(C.X, C.Y, GZ + WantAlt + FMath::Sin(Orbit * 2.f + Quirk * 6.f) * 120.f);
	const FVector New = FMath::VInterpTo(Cur, Want, Dt, 1.2f);
	const FVector V = (New - Cur) / FMath::Max(Dt, 1e-3f);
	SetActorLocation(New);
	if (V.SizeSquared2D() > 400.f)
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, V.Rotation().Yaw, 0.f), Dt, 3.f));
}

void ACreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HitFlash = FMath::Max(0.f, HitFlash - DeltaSeconds);
	AttackAnim = FMath::Max(0.f, AttackAnim - DeltaSeconds * 3.f);
	AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaSeconds);
	StateTime += DeltaSeconds;

	if (bDead)
	{
		DeathTime += DeltaSeconds;
		if (Kind == ECreatureKind::Gull) TickGull(DeltaSeconds, nullptr);
		Animate(DeltaSeconds);
		return;
	}

	AAdriftCharacter* P = Player();
	const float Dist = P ? FVector::Dist(P->GetActorLocation(), GetActorLocation()) : 1e9f;
	// 멀리 있으면 거의 쉬게 한다 (성능)
	SetActorTickInterval(Dist > 12000.f ? 0.5f : 0.f);
	if (Kind == ECreatureKind::Gull) { TickGull(DeltaSeconds, P); Animate(DeltaSeconds); return; }

	ThinkTimer -= DeltaSeconds;
	if (ThinkTimer <= 0.f) { ThinkTimer = 0.25f; Think(P); }
	SpikeTimer -= DeltaSeconds;
	if (SpikeTimer <= 0.f) { SpikeTimer = 0.5f; CheckSpikes(); if (bDead) return; }

	switch (State)
	{
	case EState::Chase:
		if (P)
		{
			FVector Fire;
			// 할로우와 짐승은 불을 두려워한다: 불 곁의 사람에게는 다가오지 못한다
			if (Kind != ECreatureKind::Crab && Kind != ECreatureKind::Snake && FireNear(P->GetActorLocation(), 650.f, Fire))
			{
				const FVector Away = (GetActorLocation() - Fire).GetSafeNormal2D();
				if (FVector::Dist2D(GetActorLocation(), Fire) < 950.f) MoveToward(GetActorLocation() + Away * 300.f, WalkSpeed);
				else SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, (P->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f), DeltaSeconds, 3.f));
				break;
			}
			const float Speed = Kind == ECreatureKind::Hollow ? (Dist < 900.f ? RunSpeed : WalkSpeed) : RunSpeed;
			if (Dist > AttackRange * 0.7f) MoveToward(P->GetActorLocation(), Speed);
			TryAttack(P, Dist);
		}
		break;
	case EState::Flee:
		if (P) MoveToward(GetActorLocation() + (GetActorLocation() - P->GetActorLocation()).GetSafeNormal2D() * 500.f, RunSpeed * 0.9f);
		break;
	case EState::Wander:
		MoveToward(MoveTarget, WalkSpeed);
		if (StateTime > 25.f) { PickWanderTarget(); StateTime = 0.f; }
		break;
	default:
		break;
	}
	Animate(DeltaSeconds);
}

// ------------------------------------------------------------------ 할로우의 몸: 사람 골격

namespace
{
	const TCHAR* ManPath = TEXT("/MoverExamples/Characters/Mannequins/");
	template <typename T> T* LoadMan(const TCHAR* Rel)
	{
		const FString Name = FPaths::GetBaseFilename(Rel);
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s%s.%s"), ManPath, Rel, *Name));
	}
}

bool ACreature::SetupHollowBody()
{
	USkeletalMesh* SkMesh = LoadMan<USkeletalMesh>(TEXT("Meshes/SKM_Manny_Simple"));
	AnimIdle = LoadMan<UAnimSequence>(TEXT("Animations/Manny/MM_Idle"));
	AnimWalk = LoadMan<UAnimSequence>(TEXT("Animations/Manny/MM_Walk_Fwd"));
	AnimRun = LoadMan<UAnimSequence>(TEXT("Animations/Manny/MM_Run_Fwd"));
	if (!SkMesh || !AnimIdle || !AnimWalk || !AnimRun || !AnimWalk->GetSkeleton()) return false;

	HollowMesh = NewObject<UPoseableMeshComponent>(this, TEXT("HollowBody"));
	HollowMesh->SetupAttachment(Visual);
	HollowMesh->SetSkinnedAssetAndUpdate(SkMesh, true);
	HollowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HollowMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // 마네킹은 +Y 를 본다
	const float Sz = FMath::FRandRange(0.93f, 1.04f);
	HollowMesh->SetRelativeScale3D(FVector(Sz * FMath::FRandRange(0.92f, 1.0f), Sz, Sz));
	HollowMesh->bCastDynamicShadow = true;
	HollowMesh->RegisterComponent();
	if (UMaterialInterface* Flesh = UAdriftSettings::PartMat(TEXT("HollowFlesh")))
	{
		for (int32 i = 0; i < HollowMesh->GetNumMaterials(); ++i) HollowMesh->SetMaterial(i, Flesh);
	}

	const FReferenceSkeleton& Ref = SkMesh->GetRefSkeleton();
	USkeleton* Sk = AnimWalk->GetSkeleton();
	SkelIdx.SetNum(Ref.GetNum());
	for (int32 i = 0; i < Ref.GetNum(); ++i) SkelIdx[i] = Sk->GetSkeletonBoneIndexFromMeshBoneIndex(SkMesh, i);

	Quirk = FMath::FRand();
	GaitPhase = FMath::FRand();
	IdleTime = FMath::FRand() * AnimIdle->GetPlayLength();
	TwitchTimer = FMath::FRandRange(1.f, 4.f);
	return true;
}

void ACreature::PoseHollow(float Dt)
{
	USkinnedAsset* Asset = HollowMesh->GetSkinnedAsset();
	if (!Asset) return;
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const int32 N = Ref.GetNum();
	TArray<FTransform>& L = HollowMesh->BoneSpaceTransforms;
	if (L.Num() != N || SkelIdx.Num() != N) return;
	// 멀리 있으면 자세를 갱신하지 않는다
	if (AAdriftCharacter* P = Player())
	{
		if (FVector::DistSquared(P->GetActorLocation(), GetActorLocation()) > FMath::Square(7000.f)) return;
	}

	const float Speed = bDead ? 0.f : GetVelocity().Size2D();
	MoveBlend = FMath::FInterpTo(MoveBlend, FMath::Clamp(Speed / 60.f, 0.f, 1.f), Dt, 6.f);
	RunBlend = FMath::FInterpTo(RunBlend, FMath::Clamp((Speed - 200.f) / 120.f, 0.f, 1.f), Dt, 4.f);

	// 발을 질질 끄는 걸음: 한쪽 걸음이 늦다 (위상에 따라 속도가 출렁인다)
	const float WalkLen = AnimWalk->GetPlayLength(), RunLen = AnimRun->GetPlayLength();
	const float CycleLen = FMath::Lerp(WalkLen, RunLen, RunBlend);
	const float AnimSpeed = FMath::Lerp(170.f, 480.f, RunBlend);
	const float Rate = FMath::Max(Speed, 30.f) / AnimSpeed * (RunBlend > 0.5f ? 1.f : 1.15f);
	const float Limp = 1.f + 0.45f * FMath::Sin(GaitPhase * 2.f * PI + Quirk * 3.f);
	if (!bDead) GaitPhase = FMath::Fmod(GaitPhase + Dt * Rate * Limp / FMath::Max(CycleLen, 0.1f), 1.f);
	IdleTime = FMath::Fmod(IdleTime + Dt * 0.7f, FMath::Max(AnimIdle->GetPlayLength(), 0.1f));

	const FAnimExtractContext CI((double)IdleTime), CW((double)(GaitPhase * WalkLen)), CR((double)(GaitPhase * RunLen));
	const TArray<FTransform>& RefPose = Ref.GetRefBonePose();
	for (int32 i = 0; i < N; ++i)
	{
		if (i == 0 || SkelIdx[i] == INDEX_NONE) { L[i] = RefPose[i]; continue; }
		const FSkeletonPoseBoneIndex SI(SkelIdx[i]);
		FTransform A, B;
		AnimIdle->GetBoneTransform(A, SI, CI, false);
		if (MoveBlend > 0.01f)
		{
			AnimWalk->GetBoneTransform(B, SI, CW, false);
			if (RunBlend > 0.01f)
			{
				FTransform R; AnimRun->GetBoneTransform(R, SI, CR, false);
				B.BlendWith(R, RunBlend);
			}
			A.BlendWith(B, MoveBlend);
		}
		L[i] = A;
	}

	// 구부정한 자세 · 앞으로 뻗은 팔 · 꺾인 고개 (메시 공간: +Y 앞, +X 왼쪽, +Z 위)
	TArray<FTransform> CS; CS.SetNum(N);
	auto Recompute = [&]()
	{
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Pa = Ref.GetParentIndex(i);
			CS[i] = Pa == INDEX_NONE ? L[i] : L[i] * CS[Pa];
		}
	};
	auto Turn = [&](const TCHAR* Bone, const FVector& Axis, float Deg)
	{
		const int32 Idx = Ref.FindBoneIndex(Bone);
		if (Idx <= 0 || FMath::IsNearlyZero(Deg)) return;
		Recompute();
		const int32 Pa = Ref.GetParentIndex(Idx);
		const FQuat Q(Axis, FMath::DegreesToRadians(Deg));
		const FQuat NewCS = Q * CS[Idx].GetRotation();
		L[Idx].SetRotation((CS[Pa].GetRotation().Inverse() * NewCS).GetNormalized());
	};
	const FVector Side = FVector::XAxisVector, Fwd = FVector::YAxisVector, Up = FVector::ZAxisVector;
	const float T = GetWorld()->GetTimeSeconds();
	const bool bChase = State == EState::Chase && !bDead;
	const float Reach = bChase ? 1.f : 0.f;

	// 경련: 가끔 고개와 어깨가 홱 꺾인다
	TwitchTimer -= Dt;
	if (TwitchTimer <= 0.f)
	{
		TwitchTimer = FMath::FRandRange(1.2f, 4.5f);
		Twitch = 1.f;
		TwitchDir = FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f));
	}
	Twitch = FMath::Max(0.f, Twitch - Dt * 5.f);

	const float Sway = FMath::Sin(GaitPhase * 2.f * PI) * (6.f + 6.f * MoveBlend);
	const float Hunch = 14.f + Quirk * 10.f + AttackAnim * 18.f + RunBlend * 12.f;
	const float Breath = FMath::Sin(T * (1.5f + Quirk * 0.6f)) * (1.f - MoveBlend);
	Turn(TEXT("pelvis"), Fwd, Sway * 0.5f);
	Turn(TEXT("spine_01"), Side, -Hunch * 0.3f);
	Turn(TEXT("spine_03"), Side, -Hunch * 0.45f);
	Turn(TEXT("spine_03"), Fwd, -Sway * 0.6f + (Quirk - 0.5f) * 12.f);
	Turn(TEXT("spine_05"), Side, -Hunch * 0.35f);
	Turn(TEXT("neck_01"), Side, 12.f - Quirk * 6.f); // 고개는 들어 앞을 노려본다
	Turn(TEXT("head"), Fwd, (Quirk > 0.5f ? 1.f : -1.f) * (14.f + Quirk * 14.f) + TwitchDir.X * Twitch * 35.f);
	Turn(TEXT("head"), Up, FMath::Sin(T * (0.8f + Quirk)) * 10.f + TwitchDir.Y * Twitch * 30.f);
	// 팔: 쫓을 때는 앞으로 뻗어 허우적, 아니면 축 늘어져 흔들린다
	// 숨: 어깨가 들썩인다
	Turn(TEXT("spine_05"), Side, Breath * 2.5f);
	// 공격: 한 팔을 치켜들었다 내려치고, 고개를 내밀어 문다
	const float U = 1.f - AttackAnim;                       // 0 → 1
	const float AtkEnv = FMath::Clamp(AttackAnim * 6.f, 0.f, 1.f);
	const float Raise = (U < 0.35f ? FMath::Lerp(0.f, 150.f, U / 0.35f) : FMath::Lerp(150.f, 40.f, (U - 0.35f) / 0.65f)) * AtkEnv;
	const float Across = (U > 0.35f ? (U - 0.35f) / 0.65f * 40.f : 0.f) * AtkEnv;
	Turn(TEXT("neck_01"), Side, -22.f * FMath::Sin(U * PI) * AtkEnv);
	for (int32 s = 0; s < 2; ++s)
	{
		const TCHAR* UA = s ? TEXT("upperarm_r") : TEXT("upperarm_l");
		const TCHAR* LA = s ? TEXT("lowerarm_r") : TEXT("lowerarm_l");
		const TCHAR* Cl = s ? TEXT("clavicle_r") : TEXT("clavicle_l");
		const bool bSwing = s == AttackSide;
		const float Flail = FMath::Sin(T * (3.1f + s * 0.7f) + Quirk * 5.f) * 12.f;
		const float Lift = Reach * (62.f + (s ? Quirk * 18.f : (1.f - Quirk) * 18.f)) + Flail * Reach + (bSwing ? Raise : AttackAnim * 20.f);
		Turn(Cl, Side, Reach * 10.f + Breath * 2.f);
		Turn(UA, Side, Lift);
		Turn(UA, Up, (s ? 1.f : -1.f) * (Reach * 12.f - (bSwing ? Across : 0.f)));
		Turn(LA, Side, Reach * 10.f + (1.f - Reach) * 6.f + FMath::Sin(T * 2.3f + s) * 4.f + (bSwing ? 25.f * AtkEnv : 0.f));
		if (s == 0) Turn(UA, Fwd, Twitch * TwitchDir.Y * 20.f);
	}
	// 끌리는 발: 한쪽 발끝이 안으로 돌아가 있다
	const bool bLimpR = Quirk > 0.5f;
	Turn(bLimpR ? TEXT("foot_r") : TEXT("foot_l"), Up, (bLimpR ? -1.f : 1.f) * (12.f + Quirk * 10.f));
	Turn(bLimpR ? TEXT("calf_r") : TEXT("calf_l"), Side, -6.f * MoveBlend);
	// 맞으면 몸이 뒤로 젖혀지고 고개가 꺾인다
	const float Hit = FMath::Clamp(HitFlash * 4.f, 0.f, 1.f);
	if (Hit > 0.f)
	{
		Turn(TEXT("spine_03"), Side, 20.f * Hit);
		Turn(TEXT("spine_05"), Fwd, 14.f * Hit * (Quirk > 0.5f ? 1.f : -1.f));
		Turn(TEXT("head"), Side, 28.f * Hit);
	}
	// 죽음: 무릎이 꺾이고 몸이 앞으로 무너진다
	if (bDead)
	{
		const float K = FMath::Clamp(DeathTime / 0.35f, 0.f, 1.f);
		for (int32 s = 0; s < 2; ++s)
		{
			Turn(s ? TEXT("thigh_r") : TEXT("thigh_l"), Side, (55.f + s * 15.f) * K);
			Turn(s ? TEXT("calf_r") : TEXT("calf_l"), Side, -(95.f + s * 10.f) * K);
		}
		Turn(TEXT("spine_01"), Side, -18.f * K);
		Turn(TEXT("head"), Side, -30.f * K);
	}
	HollowMesh->MarkRefreshTransformDirty();
}
