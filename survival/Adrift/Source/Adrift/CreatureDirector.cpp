#include "CreatureDirector.h"
#include "AdriftCharacter.h"
#include "AdriftEnvironment.h"
#include "AdriftGameMode.h"
#include "AdriftSettings.h"
#include "BuildPiece.h"
#include "IslandGenerator.h"
#include "SurvivalComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

ACreatureDirector::ACreatureDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
}

void ACreatureDirector::Init(AIslandGenerator* InIsland, AAdriftEnvironment* InEnv)
{
	Island = InIsland;
	Env = InEnv;
}

int32 ACreatureDirector::CountAlive(ECreatureKind Kind, bool bCave) const
{
	int32 N = 0;
	for (TActorIterator<ACreature> It(GetWorld()); It; ++It)
		if (It->GetKind() == Kind && !It->IsDead() && It->IsCaveDweller() == bCave) ++N;
	return N;
}

ACreature* ACreatureDirector::SpawnAt(ECreatureKind Kind, const FVector& Ground, bool bCave)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const float Half = Kind == ECreatureKind::Hollow ? 88.f : Kind == ECreatureKind::Boar ? 42.f : Kind == ECreatureKind::Goat ? 46.f : Kind == ECreatureKind::Dog ? 38.f
		: Kind == ECreatureKind::Snake ? 22.f : Kind == ECreatureKind::Gull ? 10.f : Kind == ECreatureKind::Turtle ? 20.f : Kind == ECreatureKind::Lizard ? 18.f : 14.f;
	ACreature* C = GetWorld()->SpawnActor<ACreature>(ACreature::StaticClass(), FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), Ground + FVector(0, 0, Half + 15.f)), SP);
	if (C) C->Setup(Kind, Island.Get(), bCave);
	return C;
}

bool ACreatureDirector::FindSpot(FVector& Out, float MinH, float MaxH, float MinD, float MaxD, const FVector& Around) const
{
	if (!Island.IsValid()) return false;
	const float IslandR = Island->IslandRadiusMeters * 100.f;
	for (int32 Try = 0; Try < 40; ++Try)
	{
		FVector P;
		if (MaxD > 0.f)
		{
			const float A = FMath::FRandRange(0.f, 2.f * PI), D = FMath::FRandRange(MinD, MaxD);
			P = Around + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
		}
		else
		{
			P = FVector(FMath::FRandRange(-IslandR, IslandR), FMath::FRandRange(-IslandR, IslandR), 0.f);
			if (FVector::Dist2D(P, Around) < MinD) continue;
		}
		const float Z = Island->GroundZ(P.X, P.Y);
		if (Z * 0.01f < MinH || Z * 0.01f > MaxH) continue;
		float CaveR;
		if (Island->CaveDistanceM(P.X * 0.01f, P.Y * 0.01f, CaveR) < CaveR + 4.f) continue;
		// 불 가까이엔 생기지 않는다
		bool bFire = false;
		for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
			if (It->IsLit() && FVector::DistSquared2D(It->GetActorLocation(), P) < FMath::Square(1500.f)) { bFire = true; break; }
		if (bFire) continue;
		Out = FVector(P.X, P.Y, Z);
		return true;
	}
	return false;
}

void ACreatureDirector::SpawnCaveHollows()
{
	if (!Island.IsValid() || !UAdriftSettings::Get()->CaveMesh.ToSoftObjectPath().IsValid()) return;
	TArray<FVector> Pts; TArray<float> Rad;
	AIslandGenerator::CavePath(Pts, Rad);
	const FTransform CT = Island->GetCaveTransform();
	const int32 At[] = { 8, 10 };
	for (int32 i : At)
	{
		if (!Pts.IsValidIndex(i)) continue;
		if (CountAlive(ECreatureKind::Hollow, true) >= 2) break;
		SpawnAt(ECreatureKind::Hollow, CT.TransformPosition(Pts[i] + FVector(0, 0, 5.f)), true);
	}
}

void ACreatureDirector::ClearNightHollows()
{
	for (TActorIterator<ACreature> It(GetWorld()); It; ++It)
		if (It->GetKind() == ECreatureKind::Hollow && !It->IsCaveDweller()) It->Destroy();
}

void ACreatureDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>();
	AAdriftCharacter* P = Cast<AAdriftCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!GM || !P || !Island.IsValid() || GM->GetPhase() != EAdriftPhase::Playing) return;
	const FVector PL = P->GetActorLocation();

	if (!bInitialSpawn)
	{
		bInitialSpawn = true;
		FVector G;
		for (int32 i = 0; i < 9; ++i) if (FindSpot(G, 5.f, 40.f, 4000.f, 0.f, PL)) SpawnAt(ECreatureKind::Boar, G);
		for (int32 i = 0; i < 12; ++i) if (FindSpot(G, 0.8f, 3.5f, 2000.f, 0.f, PL)) SpawnAt(ECreatureKind::Crab, G);
		for (int32 i = 0; i < 10; ++i) if (FindSpot(G, 12.f, 90.f, 4000.f, 0.f, PL)) SpawnAt(ECreatureKind::Goat, G);
		SpawnDogPack(PL, 7000.f);
		SpawnDogPack(PL, 7000.f);
		for (int32 i = 0; i < 8; ++i) if (FindSpot(G, 4.f, 45.f, 2500.f, 0.f, PL)) SpawnAt(ECreatureKind::Snake, G);
		for (int32 i = 0; i < 5; ++i) if (FindSpot(G, 0.6f, 2.5f, 2500.f, 0.f, PL)) SpawnAt(ECreatureKind::Turtle, G);
		for (int32 i = 0; i < 5; ++i) if (FindSpot(G, 1.f, 15.f, 3500.f, 0.f, PL)) SpawnAt(ECreatureKind::Lizard, G);
		for (int32 f = 0; f < 3; ++f) SpawnGullFlock(PL);
	}

	// 짐승은 서서히 다시 늘어난다 (먼 곳에서)
	BoarTimer += DeltaSeconds; CrabTimer += DeltaSeconds;
	FVector G;
	GoatTimer += DeltaSeconds; DogTimer += DeltaSeconds;
	if (BoarTimer > 90.f && CountAlive(ECreatureKind::Boar, false) < 9) { BoarTimer = 0.f; if (FindSpot(G, 5.f, 40.f, 6000.f, 0.f, PL)) SpawnAt(ECreatureKind::Boar, G); }
	if (CrabTimer > 45.f && CountAlive(ECreatureKind::Crab, false) < 12) { CrabTimer = 0.f; if (FindSpot(G, 0.8f, 3.5f, 4000.f, 0.f, PL)) SpawnAt(ECreatureKind::Crab, G); }
	if (GoatTimer > 80.f && CountAlive(ECreatureKind::Goat, false) < 10) { GoatTimer = 0.f; if (FindSpot(G, 12.f, 90.f, 6000.f, 0.f, PL)) SpawnAt(ECreatureKind::Goat, G); }
	SnakeTimer += DeltaSeconds; TurtleTimer += DeltaSeconds; LizardTimer += DeltaSeconds; GullTimer += DeltaSeconds;
	if (SnakeTimer > 70.f && CountAlive(ECreatureKind::Snake, false) < 8) { SnakeTimer = 0.f; if (FindSpot(G, 4.f, 45.f, 5000.f, 0.f, PL)) SpawnAt(ECreatureKind::Snake, G); }
	if (TurtleTimer > 120.f && CountAlive(ECreatureKind::Turtle, false) < 5) { TurtleTimer = 0.f; if (FindSpot(G, 0.6f, 2.5f, 5000.f, 0.f, PL)) SpawnAt(ECreatureKind::Turtle, G); }
	if (LizardTimer > 100.f && CountAlive(ECreatureKind::Lizard, false) < 5) { LizardTimer = 0.f; if (FindSpot(G, 1.f, 15.f, 6000.f, 0.f, PL)) SpawnAt(ECreatureKind::Lizard, G); }
	if (GullTimer > 150.f && CountAlive(ECreatureKind::Gull, false) < 12) { GullTimer = 0.f; SpawnGullFlock(PL); }
	if (DogTimer > 240.f && CountAlive(ECreatureKind::Dog, false) < 4) { DogTimer = 0.f; SpawnDogPack(PL, 8000.f); }

	// 동굴 깊은 곳: 매일 다시 채워진다
	const int32 Day = Env.IsValid() ? Env->Day : 1;
	if (CaveDay != Day) { CaveDay = Day; SpawnCaveHollows(); }

	// 밤의 습격
	const float DayF = Env.IsValid() ? Env->GetDayFactor() : 1.f;
	const bool bNight = DayF < 0.25f;
	if (bNight)
	{
		HollowTimer += DeltaSeconds;
		const int32 Want = FMath::Min(1 + Day, 6);
		if (HollowTimer > 18.f && CountAlive(ECreatureKind::Hollow, false) < Want)
		{
			HollowTimer = 0.f;
			if (FindSpot(G, 1.5f, 60.f, 3200.f, 5200.f, PL)) SpawnAt(ECreatureKind::Hollow, G);
		}
		if (!bWasNight) P->Say(Day <= 1 ? TEXT("어두워졌다. 숲 쪽에서... 발소리? 불 곁을 떠나지 말자.") : TEXT("또 밤이다. 그것들이 온다."), 4.f);
	}
	else if (DayF > 0.45f && bWasNight)
	{
		bool bAny = false;
		for (TActorIterator<ACreature> It(GetWorld()); It; ++It)
			if (It->GetKind() == ECreatureKind::Hollow && !It->IsCaveDweller() && !It->IsDead()) { It->Burn(); bAny = true; }
		if (bAny) P->Say(TEXT("햇빛이 닿자 그것들이 재처럼 무너져 내렸다."), 4.f);
	}
	if (DayF > 0.45f || bNight) bWasNight = bNight;

	// 처음 본 할로우
	if (!bSawHollow)
	{
		for (TActorIterator<ACreature> It(GetWorld()); It; ++It)
		{
			if (It->GetKind() == ECreatureKind::Hollow && !It->IsDead() && FVector::Dist(It->GetActorLocation(), PL) < 2200.f)
			{
				bSawHollow = true;
				P->Say(TEXT("사람...? 아니다. 사람이었던 것이다. 눈이 텅 비어 있다."), 5.f);
				break;
			}
		}
	}
}

void ACreatureDirector::SpawnDogPack(const FVector& PL, float MinD)
{
	FVector G;
	if (!FindSpot(G, 4.f, 45.f, MinD, 0.f, PL)) return;
	const int32 N = FMath::RandRange(2, 4);
	for (int32 i = 0; i < N; ++i)
	{
		const FVector O = G + FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 0.f);
		const float Z = Island.IsValid() ? Island->GroundZ(O.X, O.Y) : G.Z;
		SpawnAt(ECreatureKind::Dog, FVector(O.X, O.Y, Z));
	}
}

void ACreatureDirector::SpawnGullFlock(const FVector& PL)
{
	// 해안선 위: 몇 마리가 같은 중심을 맴돈다
	FVector G;
	if (!FindSpot(G, 0.3f, 4.f, 1500.f, 0.f, PL)) return;
	const int32 N = FMath::RandRange(3, 5);
	for (int32 i = 0; i < N; ++i) SpawnAt(ECreatureKind::Gull, G + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), 0.f));
}
