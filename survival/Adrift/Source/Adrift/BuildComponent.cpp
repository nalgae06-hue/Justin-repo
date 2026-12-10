#include "BuildComponent.h"
#include "BuildPiece.h"
#include "AdriftCharacter.h"
#include "AdriftGameMode.h"
#include "InventoryComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace
{
	bool IsFoundation(const ABuildPiece* P) { return P->Piece == EBuildPiece::Foundation; }
	bool IsWallLike(const ABuildPiece* P) { return P->Piece == EBuildPiece::Wall || P->Piece == EBuildPiece::Doorway || P->Piece == EBuildPiece::WindowWall; }
	bool IsRoof(const ABuildPiece* P) { return P->Piece == EBuildPiece::Roof; }
	bool IsProp(const ABuildPiece* P)
	{
		switch (P->Piece)
		{
		case EBuildPiece::Campfire: case EBuildPiece::Bed: case EBuildPiece::Workbench:
		case EBuildPiece::Fence: case EBuildPiece::RainCollector: case EBuildPiece::TorchStand:
		case EBuildPiece::Furnace: case EBuildPiece::SpikeFence: return true;
		default: return false;
		}
	}
}

UBuildComponent::UBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AAdriftCharacter* UBuildComponent::Owner() const
{
	return Cast<AAdriftCharacter>(GetOwner());
}

void UBuildComponent::Toggle()
{
	bBuilding = !bBuilding;
	RefreshPreview();
}

void UBuildComponent::Cycle(int32 Dir)
{
	const int32 N = (int32)EBuildPiece::Count;
	Select((EBuildPiece)(((int32)Selected + Dir + N) % N));
}

void UBuildComponent::Select(EBuildPiece Piece)
{
	Selected = Piece;
	RotSteps = 0;
	RefreshPreview();
}

void UBuildComponent::RotatePiece()
{
	RotSteps = (RotSteps + 1) % 4;
}

void UBuildComponent::RefreshPreview()
{
	if (Preview) { Preview->Destroy(); Preview = nullptr; }
	if (!bBuilding) return;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Preview = GetWorld()->SpawnActor<ABuildPiece>(ABuildPiece::StaticClass(), FTransform::Identity, P);
	if (Preview)
	{
		Preview->Build(Selected, true);
		Preview->SetActorHiddenInGame(true);
	}
}

void UBuildComponent::EndPlay(const EEndPlayReason::Type EndReason)
{
	if (Preview) Preview->Destroy();
	Super::EndPlay(EndReason);
}

bool UBuildComponent::GroundZ(const FVector& XY, float& OutZ) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BuildGround), false, GetOwner());
	if (Preview) Q.AddIgnoredActor(Preview);
	const FVector A(XY.X, XY.Y, XY.Z + 300.f), B(XY.X, XY.Y, XY.Z - 600.f);
	if (GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q))
	{
		OutZ = H.ImpactPoint.Z;
		return true;
	}
	return false;
}

ABuildPiece* UBuildComponent::FindNearest(const FVector& P, TFunctionRef<bool(const ABuildPiece*)> Filter, float Radius) const
{
	ABuildPiece* Best = nullptr;
	float BestD = Radius * Radius;
	for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
	{
		ABuildPiece* B = *It;
		if (B == Preview || B->IsPreview() || !Filter(B)) continue;
		const float D = FVector::DistSquared(B->GetActorLocation(), P);
		if (D < BestD) { BestD = D; Best = B; }
	}
	return Best;
}

bool UBuildComponent::Occupied(const FVector& P, TFunctionRef<bool(const ABuildPiece*)> Filter, float Radius) const
{
	return FindNearest(P, Filter, Radius) != nullptr;
}

bool UBuildComponent::ComputePlacement(FTransform& Out, FString& Why) const
{
	AAdriftCharacter* C = Owner();
	if (!C) return false;

	FVector Eye; FRotator ViewRot;
	C->GetActorEyesViewPoint(Eye, ViewRot);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BuildAim), false, C);
	if (Preview) Q.AddIgnoredActor(Preview);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + ViewRot.Vector() * Reach, ECC_Visibility, Q))
	{
		Why = TEXT("너무 멀다");
		Out.SetLocation(Eye + ViewRot.Vector() * Reach * 0.6f);
		return false;
	}

	const float G = AdriftDB::Grid, T = AdriftDB::FoundationThickness, WH = AdriftDB::WallHeight;
	const float SeaZ = AAdriftGameMode::SeaLevelZ;
	ABuildPiece* HitPiece = Cast<ABuildPiece>(Hit.GetActor());
	const float ViewYaw = FMath::GridSnap(ViewRot.Yaw, 90.f);
	const FRotator UserRot(0, ViewYaw + RotSteps * 90.f, 0);

	// 바닥 근처 기준 바닥 찾기 (벽·지붕용)
	auto FoundationFor = [&]() -> ABuildPiece*
	{
		if (HitPiece && IsFoundation(HitPiece)) return HitPiece;
		return FindNearest(Hit.ImpactPoint, IsFoundation, G * 0.85f);
	};

	switch (Selected)
	{
	case EBuildPiece::Foundation:
	{
		if (HitPiece && IsFoundation(HitPiece))
		{
			// 기존 바닥 옆으로 이어붙이기
			const FTransform FT = HitPiece->GetActorTransform();
			const FVector L = FT.InverseTransformPosition(Hit.ImpactPoint);
			const FVector Dir = FMath::Abs(L.X) > FMath::Abs(L.Y) ? FVector(FMath::Sign(L.X), 0, 0) : FVector(0, FMath::Sign(L.Y), 0);
			Out = FTransform(FT.GetRotation(), FT.TransformPosition(Dir * G));
		}
		else
		{
			if (Hit.ImpactNormal.Z < 0.65f) { Why = TEXT("경사가 너무 급하다"); Out.SetLocation(Hit.ImpactPoint); return false; }
			FVector P = Hit.ImpactPoint;
			P.X = FMath::GridSnap(P.X, 50.f);
			P.Y = FMath::GridSnap(P.Y, 50.f);
			// 네 모서리의 지면 높이 중 가장 높은 곳에 맞춘다
			float MinZ = TNumericLimits<float>::Max(), MaxZ = -TNumericLimits<float>::Max();
			const FQuat R = UserRot.Quaternion();
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector Corner = P + R.RotateVector(FVector((i & 1 ? 0.5f : -0.5f) * G, (i & 2 ? 0.5f : -0.5f) * G, 0));
				float Z;
				if (!GroundZ(Corner, Z)) { Why = TEXT("땅이 고르지 않다"); Out.SetLocation(P); return false; }
				MinZ = FMath::Min(MinZ, Z); MaxZ = FMath::Max(MaxZ, Z);
			}
			if (MaxZ - MinZ > 120.f) { Why = TEXT("땅이 너무 울퉁불퉁하다"); Out.SetLocation(P); return false; }
			P.Z = MaxZ + 2.f;
			Out = FTransform(R, P);
		}
		if (Out.GetLocation().Z < SeaZ + 20.f) { Why = TEXT("물 위에는 지을 수 없다"); return false; }
		if (Occupied(Out.GetLocation(), IsFoundation, G * 0.5f)) { Why = TEXT("이미 바닥이 있다"); return false; }
		return true;
	}
	case EBuildPiece::Wall:
	case EBuildPiece::Doorway:
	case EBuildPiece::WindowWall:
	{
		ABuildPiece* F = FoundationFor();
		if (!F) { Why = TEXT("바닥 위에만 세울 수 있다"); Out.SetLocation(Hit.ImpactPoint); return false; }
		const FTransform FT = F->GetActorTransform();
		const FVector L = FT.InverseTransformPosition(Hit.ImpactPoint);
		FVector Local; float LocalYaw;
		if (FMath::Abs(L.X) > FMath::Abs(L.Y)) { Local = FVector(FMath::Sign(L.X) * G * 0.5f, 0, T); LocalYaw = 90.f; }
		else                                   { Local = FVector(0, FMath::Sign(L.Y) * G * 0.5f, T); LocalYaw = 0.f; }
		Out = FTransform(FT.GetRotation() * FRotator(0, LocalYaw, 0).Quaternion(), FT.TransformPosition(Local));
		if (Occupied(Out.GetLocation(), IsWallLike, 40.f)) { Why = TEXT("이미 벽이 있다"); return false; }
		return true;
	}
	case EBuildPiece::Roof:
	{
		ABuildPiece* F = FoundationFor();
		if (!F && HitPiece && IsWallLike(HitPiece)) F = FindNearest(HitPiece->GetActorLocation(), IsFoundation, G * 0.75f);
		if (!F) { Why = TEXT("바닥과 벽 위에 올려야 한다"); Out.SetLocation(Hit.ImpactPoint); return false; }
		const FTransform FT = F->GetActorTransform();
		Out = FTransform(FT.GetRotation() * FRotator(0, RotSteps * 90.f, 0).Quaternion(), FT.TransformPosition(FVector(0, 0, T + WH)));
		if (Occupied(Out.GetLocation(), IsRoof, 60.f)) { Why = TEXT("이미 지붕이 있다"); return false; }
		if (!Occupied(F->GetActorLocation(), IsWallLike, G * 0.6f)) { Why = TEXT("받칠 벽이 하나 이상 필요하다"); return false; }
		return true;
	}
	case EBuildPiece::Campfire:
	case EBuildPiece::Bed:
	default:
	{
		Out = FTransform(UserRot, Hit.ImpactPoint);
		if (Hit.ImpactNormal.Z < 0.75f) { Why = TEXT("평평한 곳이 필요하다"); return false; }
		if (Hit.ImpactPoint.Z < SeaZ + 15.f) { Why = TEXT("물에 젖는다"); return false; }
		if (Occupied(Hit.ImpactPoint, IsProp, (Selected == EBuildPiece::Fence || Selected == EBuildPiece::SpikeFence) ? 60.f : 120.f)) { Why = TEXT("자리가 좁다"); return false; }
		if (Selected == EBuildPiece::Campfire && HitPiece && IsFoundation(HitPiece)) { Why = TEXT("나무 바닥 위에 불을 피우면 집이 탄다"); return false; }
		return true;
	}
	}
}

void UBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bBuilding || !Preview) return;

	Reason.Reset();
	bValid = ComputePlacement(Target, Reason);
	AAdriftCharacter* C = Owner();
	if (bValid && C && !C->Inventory->HasAll(AdriftDB::Build(Selected).Cost))
	{
		bValid = false;
		Reason = TEXT("재료가 부족하다");
	}
	Preview->SetActorTransform(Target);
	Preview->SetActorHiddenInGame(false);
	Preview->SetPreviewValid(bValid);
}

bool UBuildComponent::TryPlace()
{
	AAdriftCharacter* C = Owner();
	if (!bBuilding || !bValid || !C) return false;
	const FBuildDef& Def = AdriftDB::Build(Selected);
	if (!C->Inventory->ConsumeAll(Def.Cost)) return false;

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABuildPiece* Piece = GetWorld()->SpawnActor<ABuildPiece>(ABuildPiece::StaticClass(), Target, P);
	if (!Piece) return false;
	Piece->Build(Selected, false);
	C->PlayFeedback(EFeedback::Build, Target.GetLocation());
	if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnBuilt(Selected);
	return true;
}

bool UBuildComponent::TryDemolish()
{
	AAdriftCharacter* C = Owner();
	if (!C) return false;
	FVector Eye; FRotator ViewRot;
	C->GetActorEyesViewPoint(Eye, ViewRot);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BuildDemolish), false, C);
	if (Preview) Q.AddIgnoredActor(Preview);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + ViewRot.Vector() * Reach, ECC_Visibility, Q)) return false;
	ABuildPiece* B = Cast<ABuildPiece>(Hit.GetActor());
	if (!B || B->IsPreview()) return false;
	// 재료 절반 돌려받기
	for (const FItemStack& S : AdriftDB::Build(B->Piece).Cost) C->Inventory->Add(S.Id, S.Count / 2);
	C->Say(TEXT("해체했다. 쓸 만한 건 챙겼다."));
	B->Destroy();
	return true;
}
