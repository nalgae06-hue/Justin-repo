#include "IslandGenerator.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Landscape.h"
#include "Async/ParallelFor.h"
#include "EngineUtils.h"
#include "Adrift.h"
#include "AdriftGameMode.h"
#include "AdriftSettings.h"
#include "PickupItem.h"
#include "ResourceNode.h"

namespace
{
	float Fbm(float X, float Y, int32 Oct)
	{
		float A = 0.5f, F = 1.f, S = 0.f, N = 0.f;
		for (int32 i = 0; i < Oct; ++i)
		{
			S += A * FMath::PerlinNoise2D(FVector2D(X * F, Y * F));
			N += A; A *= 0.5f; F *= 2.03f;
		}
		return S / N;
	}
	float Ridged(float X, float Y, int32 Oct)
	{
		float A = 0.5f, F = 1.f, S = 0.f, N = 0.f;
		for (int32 i = 0; i < Oct; ++i)
		{
			float V = 1.f - FMath::Abs(FMath::PerlinNoise2D(FVector2D(X * F + 31.7f, Y * F - 12.3f)));
			S += A * V * V;
			N += A; A *= 0.5f; F *= 2.1f;
		}
		return S / N;
	}
	float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
	const FVector2D Mountain(70.f, -60.f); // m
}

AIslandGenerator::AIslandGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	Ground = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ground"));
	RootComponent = Ground;
	Ground->bUseAsyncCooking = true;
	Ground->SetCastShadow(true);

	Ocean = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ocean"));
	Ocean->SetupAttachment(Ground);
	Ocean->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ocean->SetCastShadow(false);
}

// ------------------------------------------------------------------ 동굴
namespace
{
	const FVector2D CaveMouth(-29.f, 25.f); // m, 산을 향해 들어간다
	const float CaveYaw = -40.6f;
}

void AIslandGenerator::CavePath(TArray<FVector>& Pts, TArray<float>& Rad)
{
	// 구불구불한 용암 동굴: 입구 → 좁은 통로 → 넓은 방 → 막다른 끝
	const float S[] = { 0, 450, 900, 1350, 1800, 2250, 2700, 3150, 3600, 4050, 4500, 4950, 5300, 5520 };
	const float R[] = { 480, 430, 400, 380, 400, 430, 400, 380, 470, 620, 720, 680, 420, 90 };
	Pts.Reset(); Rad.Reset();
	for (int32 i = 0; i < (int32)UE_ARRAY_COUNT(S); ++i)
	{
		Pts.Add(FVector(S[i], 380.f * FMath::Sin(S[i] / 1400.f) + 140.f * FMath::Sin(S[i] / 620.f + 1.f) - 140.f * FMath::Sin(1.f), 0.f));
		Rad.Add(R[i]);
	}
}

float AIslandGenerator::CaveDistanceM(float Xm, float Ym, float& OutR) const
{
	// 병렬 지형 생성에서도 안전하게 한 번만 초기화
	struct FPath { TArray<FVector> Pts; TArray<float> Rad; FPath() { CavePath(Pts, Rad); } };
	static const FPath Path;
	const TArray<FVector>& Pts = Path.Pts; const TArray<float>& Rad = Path.Rad;
	// 월드(m) → 동굴 로컬(cm)
	const float Dx = (Xm - CaveMouth.X) * 100.f, Dy = (Ym - CaveMouth.Y) * 100.f;
	const float C = FMath::Cos(FMath::DegreesToRadians(-CaveYaw)), Sn = FMath::Sin(FMath::DegreesToRadians(-CaveYaw));
	const FVector2D L(Dx * C - Dy * Sn, Dx * Sn + Dy * C);
	if (L.X < -3000.f || L.X > 9000.f || FMath::Abs(L.Y) > 4000.f) { OutR = 0.f; return 1e6f; }
	float Best = 1e9f; OutR = 0.f;
	// 입구 앞쪽 8m 도 같이 고른다
	const FVector2D Front(-800.f, 0.f);
	{
		const FVector2D A = Front, B(Pts[0].X, Pts[0].Y);
		const FVector2D AB = B - A; const float T = FMath::Clamp(FVector2D::DotProduct(L - A, AB) / AB.SizeSquared(), 0.f, 1.f);
		Best = FVector2D::Distance(L, A + AB * T); OutR = Rad[0];
	}
	for (int32 i = 0; i + 1 < Pts.Num(); ++i)
	{
		const FVector2D A(Pts[i].X, Pts[i].Y), B(Pts[i + 1].X, Pts[i + 1].Y);
		const FVector2D AB = B - A;
		const float T = FMath::Clamp(FVector2D::DotProduct(L - A, AB) / AB.SizeSquared(), 0.f, 1.f);
		const float D = FVector2D::Distance(L, A + AB * T);
		if (D < Best) { Best = D; OutR = FMath::Lerp(Rad[i], Rad[i + 1], T); }
	}
	OutR *= 0.01f;
	return Best * 0.01f;
}

float AIslandGenerator::CaveFloorMeters() const
{
	return BaseHeightMeters(CaveMouth.X, CaveMouth.Y) - 0.3f;
}

FTransform AIslandGenerator::GetCaveTransform() const
{
	return FTransform(FRotator(0, CaveYaw, 0), FVector(CaveMouth.X * 100.f, CaveMouth.Y * 100.f, CaveFloorMeters() * 100.f));
}

float AIslandGenerator::HeightMeters(float X, float Y) const
{
	const float H = BaseHeightMeters(X, Y);
	// 동굴 자리: 바닥 아래로 지형을 파서 동굴 메시가 바닥이 되게, 주변은 완만하게 이어 붙인다
	float R;
	const float D = CaveDistanceM(X, Y, R);
	if (D > 40.f) return H;
	const float Floor = CaveFloorMeters() - 0.6f;
	const float Inner = R + 1.5f;
	if (D < Inner) return FMath::Min(H, Floor);
	const float T = Smooth(Inner, Inner + 12.f, D);
	return FMath::Lerp(FMath::Min(H, Floor), H, T);
}

float AIslandGenerator::BaseHeightMeters(float X, float Y) const
{
	const float R = FMath::Sqrt(X * X + Y * Y) / IslandRadiusMeters;
	const float Warp = Fbm(X * 0.0025f + 10.f, Y * 0.0025f - 5.f, 4) * 0.55f;
	const float C = 1.f - (R + Warp); // 양수 = 내륙
	float H;
	if (C < -0.35f)      H = -26.f;
	else if (C < 0.f)    H = -26.f + 24.5f * Smooth(-0.35f, 0.f, C);
	else if (C < 0.07f)  H = -1.5f + 4.f * (C / 0.07f);   // 완만한 해변
	else
	{
		const float Inland = Smooth(0.07f, 0.35f, C);
		const float Hills = (Fbm(X * 0.006f, Y * 0.006f, 5) * 0.5f + 0.5f) * 22.f * Inland;
		const float Dx = X - Mountain.X, Dy = Y - Mountain.Y;
		const float Md = FMath::Exp(-(Dx * Dx + Dy * Dy) / (2.f * 95.f * 95.f));
		const float Mount = Md * (50.f + 40.f * Ridged(X * 0.008f, Y * 0.008f, 5)) * Smooth(0.1f, 0.45f, C);
		H = 2.5f + Hills + Mount;
	}
	H += Fbm(X * 0.05f, Y * 0.05f, 3) * (H > 3.f ? 1.6f : 0.35f);
	return H;
}

float AIslandGenerator::GroundZ(float X, float Y) const
{
	if (bUseLandscape)
	{
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(IslandGround), false);
		if (GetWorld()->LineTraceSingleByChannel(H, FVector(X, Y, 50000.f), FVector(X, Y, -20000.f), ECC_WorldStatic, Q))
			return H.ImpactPoint.Z;
		return -2600.f;
	}
	return HeightMeters(X * 0.01f, Y * 0.01f) * 100.f;
}

float AIslandGenerator::SlopeAt(float X, float Y) const
{
	const float E = 150.f;
	const float Dx = (GroundZ(X + E, Y) - GroundZ(X - E, Y)) / (2.f * E);
	const float Dy = (GroundZ(X, Y + E) - GroundZ(X, Y - E)) / (2.f * E);
	return FMath::Sqrt(Dx * Dx + Dy * Dy);
}

FVector AIslandGenerator::GetMountainTop() const
{
	const float X = Mountain.X * 100.f, Y = Mountain.Y * 100.f;
	return FVector(X, Y, GroundZ(X, Y));
}

void AIslandGenerator::Generate()
{
	if (bGenerated) return;
	bGenerated = true;
	const double T0 = FPlatformTime::Seconds();
	Rng.Initialize(UAdriftSettings::Get()->WorldSeed);

	if (UAdriftSettings::Get()->bUseLevelLandscapeIfPresent)
	{
		for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It) { bUseLandscape = true; break; }
	}
	if (!bUseLandscape) BuildGround();
	BuildOcean();
	FindSpawn();
	SpawnCave();
	SpawnResources();
	SpawnWreck();
	SpawnOres(); // 반드시 마지막 (앞선 배치의 난수 순서를 바꾸지 않게 → 저장 호환)
	UE_LOG(LogAdrift, Log, TEXT("섬 생성 완료 (%s) %.2f초"), bUseLandscape ? TEXT("랜드스케이프") : TEXT("절차적"), FPlatformTime::Seconds() - T0);
}

void AIslandGenerator::BuildGround()
{
	const int32 N = Resolution + 1;
	const float Size = SizeMeters * 100.f, Half = Size * 0.5f, Step = Size / Resolution;

	TArray<FVector> V; V.SetNumUninitialized(N * N);
	TArray<FVector2D> UV; UV.SetNumUninitialized(N * N);
	TArray<FLinearColor> Col; Col.SetNumUninitialized(N * N);
	TArray<FVector> Nrm; Nrm.SetNumZeroed(N * N);
	TArray<FProcMeshTangent> Tan; Tan.Init(FProcMeshTangent(1, 0, 0), N * N);
	TArray<int32> Tri; Tri.Reserve(Resolution * Resolution * 6);

	ParallelFor(N, [&](int32 j)
	{
		for (int32 i = 0; i < N; ++i)
		{
			const float X = -Half + i * Step, Y = -Half + j * Step;
			V[j * N + i] = FVector(X, Y, HeightMeters(X * 0.01f, Y * 0.01f) * 100.f);
			UV[j * N + i] = FVector2D(X / 400.f, Y / 400.f); // 4m 마다 반복되는 디테일 텍스처용
		}
	});
	for (int32 j = 0; j < Resolution; ++j)
	{
		for (int32 i = 0; i < Resolution; ++i)
		{
			const int32 A = j * N + i, B = A + 1, C = A + N, D = C + 1;
			Tri.Append({ A, C, B, B, C, D });
		}
	}
	// 노멀
	ParallelFor(N, [&](int32 j)
	{
		for (int32 i = 0; i < N; ++i)
		{
			const FVector& L = V[j * N + FMath::Max(i - 1, 0)];
			const FVector& R = V[j * N + FMath::Min(i + 1, N - 1)];
			const FVector& Dn = V[FMath::Max(j - 1, 0) * N + i];
			const FVector& Up = V[FMath::Min(j + 1, N - 1) * N + i];
			Nrm[j * N + i] = FVector::CrossProduct(Up - Dn, R - L).GetSafeNormal() * -1.f;
			if (Nrm[j * N + i].Z < 0) Nrm[j * N + i] *= -1.f;
		}
	});
	// 정점 색: 젖은 모래 / 모래 / 풀 / 정글 / 흙 / 바위 (지면 머티리얼이 마스크로 사용)
	const FLinearColor Seabed(0.33f, 0.27f, 0.18f), Wet(0.28f, 0.22f, 0.14f), Sand(0.66f, 0.52f, 0.33f),
		Grass(0.17f, 0.25f, 0.06f), Jungle(0.08f, 0.14f, 0.04f), Dirt(0.2f, 0.15f, 0.09f), Rock(0.25f, 0.24f, 0.22f);
	ParallelFor(N * N, [&](int32 k)
	{
		const FVector& P = V[k];
		const float Hm = P.Z * 0.01f;
		const float Slope = 1.f - Nrm[k].Z;
		const float N1 = FMath::PerlinNoise2D(FVector2D(P.X * 0.0002f, P.Y * 0.0002f)) * 0.5f + 0.5f;
		const float N2 = FMath::PerlinNoise2D(FVector2D(P.X * 0.0011f + 50.f, P.Y * 0.0011f)) * 0.5f + 0.5f;
		FLinearColor C;
		if (Hm < -0.4f)     C = FMath::Lerp(Seabed, Wet, Smooth(-6.f, -0.4f, Hm));
		else if (Hm < 0.7f) C = FMath::Lerp(Wet, Sand, Smooth(-0.4f, 0.7f, Hm));
		else if (Hm < 3.2f) C = Sand * (0.92f + N2 * 0.12f);
		else
		{
			C = FMath::Lerp(Grass, Jungle, Smooth(0.3f, 0.7f, N1));
			C = FMath::Lerp(C, Dirt, Smooth(0.55f, 0.85f, N2) * 0.5f);
			C = FMath::Lerp(C, Sand, 1.f - Smooth(3.2f, 5.f, Hm));
		}
		const float RockF = FMath::Max(Smooth(0.28f, 0.45f, Slope), Smooth(48.f, 62.f, Hm + N1 * 8.f));
		if (Hm > 0.5f) C = FMath::Lerp(C, Rock * (0.8f + N2 * 0.4f), RockF);
		C.A = RockF; // 알파 = 암반 마스크
		Col[k] = C;
	});

	Ground->CreateMeshSection_LinearColor(0, V, Tri, Nrm, UV, Col, Tan, true);

	UMaterialInterface* Mat = UAdriftSettings::Get()->GroundMaterial.LoadSynchronous();
	if (!Mat) Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
	if (!Mat) Mat = AdriftAssets::Tinted(this, Sand);
	Ground->SetMaterial(0, Mat);
}

void AIslandGenerator::BuildOcean()
{
	// 임시 바다 (Water 플러그인 오션으로 교체 예정). 수면 = SeaLevelZ
	Ocean->SetStaticMesh(AdriftAssets::Plane());
	Ocean->SetWorldLocation(FVector(0, 0, AAdriftGameMode::SeaLevelZ));
	Ocean->SetWorldScale3D(FVector(8000.f, 8000.f, 1.f)); // 8km
	Ocean->SetMaterial(0, AdriftAssets::OrTinted(UAdriftSettings::Get()->OceanMaterial, this, FLinearColor(0.01f, 0.06f, 0.09f)));
	// 레벨에 Water 플러그인 바다가 있으면 임시 바다는 숨김
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("WaterBodyOcean"))) { Ocean->SetVisibility(false); break; }
	}
}

void AIslandGenerator::FindSpawn()
{
	// 동쪽 해변 (일출을 바라보는 방향)
	const float Ang = 0.12f;
	OutDir = FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
	for (float R = 52000.f; R > 0.f; R -= 50.f)
	{
		const FVector P = OutDir * R;
		if (GroundZ(P.X, P.Y) > 60.f) { ShorePoint = FVector(P.X, P.Y, GroundZ(P.X, P.Y)); break; }
	}
	const FVector S = ShorePoint - OutDir * 700.f;
	SpawnTransform = FTransform(OutDir.Rotation(), FVector(S.X, S.Y, GroundZ(S.X, S.Y) + 100.f));
}

void AIslandGenerator::SpawnResources()
{
	UWorld* W = GetWorld();
	const float R = IslandRadiusMeters * 130.f;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Spawn = SpawnTransform.GetLocation();
	auto FarFromSpawn = [&](float X, float Y, float D) { return FVector::Dist2D(FVector(X, Y, 0), Spawn) > D; };

	auto Place = [&](EResourceKind Kind, int32 Count, float MinH, float MaxH, float MaxSlope, float Clear, TFunctionRef<bool(float)> Accept, float MinS, float MaxS)
	{
		int32 Made = 0;
		for (int32 Tries = 0; Tries < Count * 40 && Made < Count; ++Tries)
		{
			const float X = Rng.FRandRange(-R, R), Y = Rng.FRandRange(-R, R);
			const float Z = GroundZ(X, Y), Hm = Z * 0.01f;
			if (Hm < MinH || Hm > MaxH || SlopeAt(X, Y) > MaxSlope || !FarFromSpawn(X, Y, Clear) || !Accept(Hm)) continue;
			float CaveR; if (CaveDistanceM(X * 0.01f, Y * 0.01f, CaveR) < CaveR + 6.f) continue; // 동굴 자리 비우기
			AResourceNode* N = W->SpawnActor<AResourceNode>(AResourceNode::StaticClass(), FTransform(FRotator(0, Rng.FRandRange(0.f, 360.f), 0), FVector(X, Y, Z - 15.f)), SP);
			if (N) { N->Setup(Kind, Rng.FRandRange(MinS, MaxS), Rng); ++Made; }
		}
	};

	// 야자수: 해안가 위주
	Place(EResourceKind::Palm, PalmCount, 1.4f, 34.f, 0.45f, 900.f, [this](float Hm) { return Hm < 8.f || Rng.FRand() < 0.35f; }, 0.75f, 1.25f);
	// 정글 나무: 내륙
	Place(EResourceKind::Tree, TreeCount, 7.f, 50.f, 0.55f, 2500.f, [](float) { return true; }, 0.8f, 1.4f);
	Place(EResourceKind::Rock, RockCount, -2.f, 80.f, 1.2f, 600.f, [](float) { return true; }, 0.5f, 2.2f);
	Place(EResourceKind::Bush, BushCount, 3.5f, 46.f, 0.5f, 400.f, [](float) { return true; }, 0.6f, 1.3f);

	// 줍는 물건: 나뭇가지·돌·부싯돌 (시작 지점 근처에도 몇 개)
	auto Scatter = [&](EItemId Item, int32 Count, float MinH, float MaxH, const FVector& Center, float Radius)
	{
		for (int32 Made = 0, Tries = 0; Made < Count && Tries < Count * 30; ++Tries)
		{
			const FVector2D Off = FVector2D(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f)) * Radius;
			const float X = Center.X + Off.X, Y = Center.Y + Off.Y, Z = GroundZ(X, Y);
			if (Z * 0.01f < MinH || Z * 0.01f > MaxH) continue;
			float CaveR; if (CaveDistanceM(X * 0.01f, Y * 0.01f, CaveR) < CaveR + 2.f) continue;
			APickupItem* P = W->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator(0, Rng.FRandRange(0.f, 360.f), 0), FVector(X, Y, Z + 6.f)), SP);
			if (P) { P->SetupAs(Item, 1, Rng); ++Made; }
		}
	};
	Scatter(EItemId::Wood, 140, 0.8f, 45.f, FVector::ZeroVector, R);
	Scatter(EItemId::Stone, 140, 0.3f, 60.f, FVector::ZeroVector, R);
	Scatter(EItemId::Flint, 30, 0.3f, 60.f, FVector::ZeroVector, R);
	Scatter(EItemId::Coconut, 70, 1.f, 12.f, FVector::ZeroVector, R);
	Scatter(EItemId::Wood, 6, 0.8f, 20.f, Spawn, 2500.f);
	Scatter(EItemId::Stone, 6, 0.5f, 20.f, Spawn, 2500.f);
	Scatter(EItemId::Coconut, 3, 0.8f, 20.f, Spawn, 2000.f);
	Scatter(EItemId::Flint, 1, 0.8f, 20.f, Spawn, 1500.f);
}

AActor* AIslandGenerator::SpawnProp(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Color, bool bCollide)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, Loc, Scale), SP);
	if (!A) return nullptr;
	A->SetMobility(EComponentMobility::Movable);
	A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
	A->GetStaticMeshComponent()->SetMaterial(0, AdriftAssets::Tinted(A, Color));
	if (!bCollide) A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return A;
}

void AIslandGenerator::SpawnWreck()
{
	const FVector Side(-OutDir.Y, OutDir.X, 0.f);
	auto At = [&](float Out, float S, float Up) { const FVector P = ShorePoint + OutDir * Out * 100.f + Side * S * 100.f; return FVector(P.X, P.Y, GroundZ(P.X, P.Y) + Up); };
	const float Yaw = OutDir.Rotation().Yaw;
	const FLinearColor Metal(0.55f, 0.56f, 0.58f), Burnt(0.03f, 0.03f, 0.03f), Paint(0.04f, 0.1f, 0.2f);

	// 동체 파편, 날개, 좌석, 작은 파편들
	SpawnProp(AdriftAssets::Cylinder(), At(-2.f, 9.f, 120.f), FRotator(80.f, Yaw + 50.f, 0.f), FVector(4.2f, 4.2f, 7.f), Metal);
	SpawnProp(AdriftAssets::Cube(), At(3.f, -6.f, 30.f), FRotator(0.f, Yaw + 25.f, -14.f), FVector(6.f, 2.2f, 0.18f), Metal);
	SpawnProp(AdriftAssets::Cube(), At(1.5f, 4.f, 25.f), FRotator(20.f, Yaw + 70.f, 80.f), FVector(0.55f, 0.55f, 0.9f), Paint);
	for (int32 i = 0; i < 24; ++i)
	{
		SpawnProp(AdriftAssets::Cube(), At(Rng.FRandRange(-6.f, 15.f), Rng.FRandRange(-15.f, 15.f), 4.f),
			FRotator(Rng.FRandRange(-10.f, 10.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-10.f, 10.f)),
			FVector(Rng.FRandRange(0.2f, 1.4f), Rng.FRandRange(0.2f, 0.9f), 0.05f), Rng.FRand() > 0.6f ? Burnt : Metal, false);
	}

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// 여행 가방: 생수 한 병 → 1장 첫 목표
	if (APickupItem* Bag = GetWorld()->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator(0, Yaw + 35.f, 0), At(0.5f, 2.2f, 14.f)), SP))
	{
		Bag->SetupAs(EItemId::None, 0, Rng);
		Bag->Mesh->SetRelativeScale3D(FVector(0.75f, 0.5f, 0.28f));
		Bag->Mesh->SetMaterial(0, AdriftAssets::Tinted(Bag, FLinearColor(0.2f, 0.1f, 0.05f)));
		Bag->CustomPrompt = FText::FromString(TEXT("여행 가방 뒤지기"));
		Bag->InstantWater = 35.f;
		Bag->Thought = TEXT("누군가의 가방. 생수 한 병... 미안합니다. 남김없이 마셨다.");
		Bag->StoryTag = TEXT("Suitcase");
	}
	// 구급상자: 붕대 2개
	if (APickupItem* Kit = GetWorld()->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator(0, Yaw - 20.f, 8.f), At(-4.f, 11.f, 12.f)), SP))
	{
		Kit->SetupAs(EItemId::Bandage, 2, Rng);
		Kit->Mesh->SetRelativeScale3D(FVector(0.4f, 0.28f, 0.16f));
		Kit->Mesh->SetMaterial(0, AdriftAssets::Tinted(Kit, FLinearColor(0.6f, 0.03f, 0.02f)));
		Kit->CustomPrompt = FText::FromString(TEXT("찌그러진 구급상자 열기"));
		Kit->Thought = TEXT("붕대 두 개. 기장님이 늘 조종석 뒤에 두던 상자다.");
	}
}

void AIslandGenerator::SpawnCave()
{
	UStaticMesh* Mesh = UAdriftSettings::Get()->CaveMesh.LoadSynchronous();
	if (!Mesh) return;
	UWorld* W = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform CT = GetCaveTransform();

	AStaticMeshActor* Cave = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), CT, SP);
	if (!Cave) return;
	Cave->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);
	Cave->GetStaticMeshComponent()->SetStaticMesh(Mesh);
	Cave->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));

	TArray<FVector> Pts; TArray<float> Rad;
	CavePath(Pts, Rad);
	auto At = [&](int32 i, float Side, float Up) // 경로 i 번째 점 기준, 옆으로 Side(반지름 비율)
	{
		const FVector Dir = (Pts[FMath::Min(i + 1, Pts.Num() - 1)] - Pts[FMath::Max(i - 1, 0)]).GetSafeNormal();
		const FVector Right(-Dir.Y, Dir.X, 0.f);
		return CT.TransformPosition(Pts[i] + Right * Rad[i] * Side + FVector(0, 0, Up));
	};

	// 동굴 벽의 부싯돌 섞인 바위 (부싯돌이 잘 나온다)
	const int32 RockAt[] = { 3, 6, 9, 11 };
	for (int32 k = 0; k < 4; ++k)
	{
		AResourceNode* N = W->SpawnActor<AResourceNode>(AResourceNode::StaticClass(), FTransform(FRotator(0, Rng.FRandRange(0.f, 360.f), 0), At(RockAt[k], k % 2 ? 0.62f : -0.62f, -10.f)), SP);
		if (N) { N->Setup(EResourceKind::Rock, Rng.FRandRange(0.45f, 0.6f), Rng); N->bFlintRich = true; }
	}

	// 가장 안쪽 방: 맑은 샘, 먼저 온 사람의 유품
	if (APickupItem* Spring = W->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator::ZeroRotator, At(10, 0.35f, 2.f)), SP))
	{
		Spring->SetupAs(EItemId::None, 0, Rng);
		Spring->Mesh->SetStaticMesh(AdriftAssets::Plane());
		Spring->Mesh->SetRelativeScale3D(FVector(2.6f, 2.0f, 1.f));
		if (UMaterialInterface* Water = UAdriftSettings::Get()->OceanMaterial.LoadSynchronous()) Spring->Mesh->SetMaterial(0, Water);
		Spring->CustomPrompt = FText::FromString(TEXT("샘물 마시기"));
		Spring->InstantWater = 45.f;
		Spring->bReusable = true;
		Spring->Thought = TEXT("차갑고 달다. 바위 틈에서 맑은 물이 스며 나온다.");
		Spring->StoryTag = TEXT("CaveSpring");
	}
	if (APickupItem* Pack = W->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator(0, 70.f, 12.f), At(11, -0.45f, 14.f)), SP))
	{
		Pack->SetupAs(EItemId::Rope, 3, Rng);
		Pack->Mesh->SetStaticMesh(AdriftAssets::Cube());
		Pack->Mesh->SetRelativeScale3D(FVector(0.45f, 0.3f, 0.55f));
		Pack->Mesh->SetMaterial(0, AdriftAssets::Tinted(Pack, FLinearColor(0.12f, 0.1f, 0.05f)));
		Pack->CustomPrompt = FText::FromString(TEXT("낡은 배낭 살펴보기"));
		Pack->Thought = TEXT("배낭 속 수첩. \"1987년 3월. 47일째. 배는 오지 않는다. 동쪽 절벽 너머로 불빛을 봤다...\" 뒷장은 찢겨 있다.");
		Pack->StoryTag = TEXT("CaveRemains");
	}
	if (APickupItem* T = W->SpawnActor<APickupItem>(APickupItem::StaticClass(), FTransform(FRotator(0, 20.f, 0), At(11, -0.2f, 6.f)), SP))
	{
		T->SetupAs(EItemId::Torch, 2, Rng);
		T->CustomPrompt = FText::FromString(TEXT("기름 먹인 횃불 줍기"));
	}
}

void AIslandGenerator::SpawnOres()
{
	UWorld* W = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FRandomStream R(UAdriftSettings::Get()->WorldSeed + 991);
	const float Rad = IslandRadiusMeters * 100.f;
	auto Place = [&](EResourceKind Kind, int32 Count, float MinH, float MaxH)
	{
		for (int32 Made = 0, Tries = 0; Made < Count && Tries < Count * 60; ++Tries)
		{
			const float X = R.FRandRange(-Rad, Rad), Y = R.FRandRange(-Rad, Rad);
			const float Z = GroundZ(X, Y), Hm = Z * 0.01f;
			if (Hm < MinH || Hm > MaxH) continue;
			float CaveR; if (CaveDistanceM(X * 0.01f, Y * 0.01f, CaveR) < CaveR + 5.f) continue;
			if (FVector::Dist2D(FVector(X, Y, 0), SpawnTransform.GetLocation()) < 2500.f) continue;
			if (AResourceNode* N = W->SpawnActor<AResourceNode>(AResourceNode::StaticClass(), FTransform(FRotator(0, R.FRandRange(0.f, 360.f), 0), FVector(X, Y, Z - 20.f)), SP))
			{
				N->Setup(Kind, R.FRandRange(0.7f, 1.2f), R);
				++Made;
			}
		}
	};
	// 산비탈: 석탄층과 구리 광맥, 높은 곳에 철
	Place(EResourceKind::OreCoal, 12, 8.f, 60.f);
	Place(EResourceKind::OreCopper, 12, 16.f, 75.f);
	Place(EResourceKind::OreIron, 6, 38.f, 120.f);

	// 동굴 벽: 철 광맥이 드러나 있다
	if (UAdriftSettings::Get()->CaveMesh.ToSoftObjectPath().IsValid())
	{
		TArray<FVector> Pts; TArray<float> CR;
		CavePath(Pts, CR);
		const FTransform CT = GetCaveTransform();
		const int32 At[] = { 4, 7, 9, 12 };
		for (int32 k = 0; k < UE_ARRAY_COUNT(At); ++k)
		{
			const int32 i = At[k];
			if (!Pts.IsValidIndex(i)) continue;
			const FVector Dir = (Pts[FMath::Min(i + 1, Pts.Num() - 1)] - Pts[FMath::Max(i - 1, 0)]).GetSafeNormal();
			const FVector Right(-Dir.Y, Dir.X, 0.f);
			const FVector Loc = CT.TransformPosition(Pts[i] + Right * CR[i] * (k % 2 ? -0.6f : 0.6f) + FVector(0, 0, -8.f));
			if (AResourceNode* N = W->SpawnActor<AResourceNode>(AResourceNode::StaticClass(), FTransform(FRotator(0, R.FRandRange(0.f, 360.f), 0), Loc), SP))
			{
				N->Setup(k == 1 ? EResourceKind::OreCopper : EResourceKind::OreIron, R.FRandRange(0.45f, 0.6f), R);
			}
		}
	}
}
