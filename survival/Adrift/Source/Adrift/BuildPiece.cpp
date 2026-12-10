#include "BuildPiece.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AdriftCharacter.h"
#include "AdriftGameMode.h"
#include "AdriftSettings.h"
#include "InventoryComponent.h"
#include "SurvivalComponent.h"

ABuildPiece::ABuildPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(Root);
	FireLight->SetRelativeLocation(FVector(0, 0, 60.f));
	FireLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
	FireLight->SetIntensityUnits(ELightUnits::Candelas);
	FireLight->SetIntensity(0.f);
	FireLight->SetAttenuationRadius(1400.f);
	FireLight->SetCastShadows(true);
	FireLight->SetVisibility(false);

	FireFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FireFX"));
	FireFX->SetupAttachment(Root);
	FireFX->SetAutoActivate(false);

	FireSound = CreateDefaultSubobject<UAudioComponent>(TEXT("FireSound"));
	FireSound->SetupAttachment(Root);
	FireSound->SetAutoActivate(false);
}

UStaticMeshComponent* ABuildPiece::AddPart(UStaticMesh* Mesh, const FVector& Loc, const FVector& SizeCm, const FRotator& Rot, UMaterialInterface* Mat)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(Root);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(SizeCm / 100.f); // 기본 도형은 100cm
	if (Mat) C->SetMaterial(0, Mat);
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

void ABuildPiece::Build(EBuildPiece InPiece, bool bInPreview)
{
	Piece = InPiece;
	bPreview = bInPreview;
	for (UStaticMeshComponent* P : Parts) if (P) P->DestroyComponent();
	Parts.Reset();

	const UAdriftSettings* S = UAdriftSettings::Get();
	UMaterialInterface* Wood   = bPreview ? nullptr : AdriftAssets::OrTinted(S->WoodMaterial, this, FLinearColor(0.33f, 0.21f, 0.11f));
	UMaterialInterface* Thatch = bPreview ? nullptr : AdriftAssets::OrTinted(S->ThatchMaterial, this, FLinearColor(0.45f, 0.38f, 0.16f));
	UMaterialInterface* Stone  = bPreview ? nullptr : AdriftAssets::OrTinted(S->StoneMaterial, this, FLinearColor(0.3f, 0.29f, 0.27f));

	const float G = AdriftDB::Grid, T = AdriftDB::FoundationThickness, WH = AdriftDB::WallHeight, WT = AdriftDB::WallThickness;
	UStaticMesh* Cube = AdriftAssets::Cube();
	UStaticMesh* Cyl = AdriftAssets::Cylinder();

	switch (Piece)
	{
	case EBuildPiece::Foundation:
		// 바닥판 + 네 모서리 기둥(땅에 박힘)
		AddPart(Cube, FVector(0, 0, T * 0.5f), FVector(G, G, T), FRotator::ZeroRotator, Wood);
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector C((i & 1 ? 1 : -1) * (G * 0.5f - 15.f), (i & 2 ? 1 : -1) * (G * 0.5f - 15.f), -60.f);
			AddPart(Cyl, C, FVector(22.f, 22.f, 150.f), FRotator::ZeroRotator, Wood);
		}
		break;
	case EBuildPiece::Wall:
		// 통나무를 가로로 쌓은 벽
		for (int32 i = 0; i < 8; ++i)
		{
			AddPart(Cyl, FVector(0, 0, WH / 8.f * (i + 0.5f)), FVector(WH / 8.f, WH / 8.f, G), FRotator(90.f, 0, 0), Wood);
		}
		break;
	case EBuildPiece::Doorway:
	{
		const float DoorW = 110.f, Side = (G - DoorW) * 0.5f;
		AddPart(Cube, FVector(-(DoorW + Side) * 0.5f, 0, WH * 0.5f), FVector(Side, WT, WH), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector((DoorW + Side) * 0.5f, 0, WH * 0.5f), FVector(Side, WT, WH), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, WH - 35.f), FVector(DoorW, WT, 70.f), FRotator::ZeroRotator, Wood);
		break;
	}
	case EBuildPiece::Roof:
		// 기울어진 야자잎 지붕 + 처마
		AddPart(Cube, FVector(0, 0, 25.f), FVector(G + 60.f, G + 60.f, 18.f), FRotator(0, 0, 6.f), Thatch);
		AddPart(Cube, FVector(0, 0, 8.f), FVector(G, 20.f, 20.f), FRotator::ZeroRotator, Wood);
		break;
	case EBuildPiece::Campfire:
		for (int32 i = 0; i < 9; ++i)
		{
			const float A = i * PI * 2.f / 9.f;
			AddPart(AdriftAssets::Sphere(), FVector(FMath::Cos(A) * 55.f, FMath::Sin(A) * 55.f, 8.f), FVector(28.f, 24.f, 20.f), FRotator(0, i * 40.f, 0), Stone);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			AddPart(Cyl, FVector(0, 0, 20.f), FVector(10.f, 10.f, 80.f), FRotator(55.f, i * 90.f, 0), Wood);
		}
		break;
	case EBuildPiece::Bed:
		AddPart(Cube, FVector(0, 0, 8.f), FVector(90.f, 200.f, 16.f), FRotator::ZeroRotator, Thatch);
		AddPart(Cube, FVector(0, -80.f, 20.f), FVector(70.f, 35.f, 18.f), FRotator::ZeroRotator, Thatch);
		break;
	case EBuildPiece::Workbench:
		// 판자 상판 + 다리 + 선반, 위에 돌 모루와 통나무 토막
		AddPart(Cube, FVector(0, 0, 85.f), FVector(170.f, 80.f, 10.f), FRotator::ZeroRotator, Wood);
		for (int32 i = 0; i < 4; ++i)
			AddPart(Cyl, FVector((i & 1 ? 70.f : -70.f), (i & 2 ? 30.f : -30.f), 40.f), FVector(10.f, 10.f, 80.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, 25.f), FVector(150.f, 60.f, 4.f), FRotator::ZeroRotator, Wood);
		AddPart(AdriftAssets::Sphere(), FVector(45.f, 10.f, 97.f), FVector(26.f, 20.f, 14.f), FRotator(0, 30.f, 0), Stone);
		AddPart(Cyl, FVector(-45.f, 0.f, 97.f), FVector(14.f, 14.f, 55.f), FRotator(90.f, 0, 0), Wood);
		break;
	case EBuildPiece::WindowWall:
	{
		// 판자 벽 + 가운데 창
		const float Side = 90.f;
		AddPart(Cube, FVector(0, 0, 55.f), FVector(G, WT, 110.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, WH - 40.f), FVector(G, WT, 80.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(-(G - Side) * 0.5f, 0, 165.f), FVector(Side, WT, 110.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector((G - Side) * 0.5f, 0, 165.f), FVector(Side, WT, 110.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, 112.f), FVector(G - 2 * Side + 20.f, WT + 16.f, 8.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, 165.f), FVector(6.f, WT, 110.f), FRotator::ZeroRotator, Wood);
		break;
	}
	case EBuildPiece::Fence:
		for (int32 i = 0; i < 4; ++i)
			AddPart(Cyl, FVector(-135.f + i * 90.f, 0, 60.f), FVector(13.f, 13.f, 170.f), FRotator(0, 0, (i % 2 ? 3.f : -2.f)), Wood);
		AddPart(Cyl, FVector(0, 0, 60.f), FVector(8.f, 8.f, 300.f), FRotator(90.f, 0, 0), Wood);
		AddPart(Cyl, FVector(0, 0, 115.f), FVector(8.f, 8.f, 300.f), FRotator(90.f, 0, 0), Wood);
		break;
	case EBuildPiece::RainCollector:
		for (int32 i = 0; i < 4; ++i)
			AddPart(Cyl, FVector((i & 1 ? 60.f : -60.f), (i & 2 ? 60.f : -60.f), 85.f), FVector(8.f, 8.f, 170.f), FRotator::ZeroRotator, Wood);
		AddPart(Cube, FVector(0, 0, 165.f), FVector(170.f, 170.f, 6.f), FRotator(8.f, 0, 8.f), Thatch);
		AddPart(Cyl, FVector(0, 0, 22.f), FVector(90.f, 90.f, 44.f), FRotator::ZeroRotator, Wood);
		break;
	case EBuildPiece::TorchStand:
		AddPart(Cyl, FVector(0, 0, 85.f), FVector(8.f, 8.f, 170.f), FRotator::ZeroRotator, Wood);
		AddPart(Cyl, FVector(0, 0, 180.f), FVector(15.f, 15.f, 30.f), FRotator::ZeroRotator, Thatch);
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = i * 2.1f;
			AddPart(Cyl, FVector(FMath::Cos(A) * 20.f, FMath::Sin(A) * 20.f, 10.f), FVector(6.f, 6.f, 60.f), FRotator(35.f, i * 120.f, 0), Wood);
		}
		break;
	case EBuildPiece::Furnace:
	{
		// 돌을 쌓아 점토로 바른 둥근 용광로 + 굴뚝 + 아궁이
		AddPart(Cyl, FVector(0, 0, 10.f), FVector(150.f, 150.f, 20.f), FRotator::ZeroRotator, Stone);
		AddPart(AdriftAssets::Sphere(), FVector(0, 0, 70.f), FVector(130.f, 130.f, 140.f), FRotator::ZeroRotator, Stone);
		AddPart(Cyl, FVector(0, 0, 165.f), FVector(45.f, 45.f, 90.f), FRotator::ZeroRotator, Stone);
		AddPart(Cube, FVector(62.f, 0, 40.f), FVector(20.f, 46.f, 44.f), FRotator::ZeroRotator, bPreview ? nullptr : AdriftAssets::Tinted(this, FLinearColor(0.02f, 0.01f, 0.005f)));
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = i * PI / 4.f;
			AddPart(AdriftAssets::Sphere(), FVector(FMath::Cos(A) * 72.f, FMath::Sin(A) * 72.f, 18.f), FVector(34.f, 30.f, 24.f), FRotator(0, i * 40.f, 0), Stone);
		}
		break;
	}
	case EBuildPiece::SpikeFence:
		// 비스듬히 박은 뾰족한 말뚝 두 줄 + 가로대
		for (int32 i = 0; i < 7; ++i)
		{
			const float X = -135.f + i * 45.f;
			AddPart(AdriftAssets::Cone(), FVector(X, 18.f, 75.f), FVector(14.f, 14.f, 160.f), FRotator(0, 0, -28.f), Wood);
			AddPart(AdriftAssets::Cone(), FVector(X + 22.f, -18.f, 75.f), FVector(14.f, 14.f, 160.f), FRotator(0, 0, 28.f), Wood);
		}
		AddPart(Cyl, FVector(0, 0, 40.f), FVector(9.f, 9.f, 300.f), FRotator(90.f, 0, 0), Wood);
		break;
	default: break;
	}

	for (UStaticMeshComponent* P : Parts)
	{
		if (bPreview)
		{
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->SetCastShadow(false);
		}
		else
		{
			P->SetCollisionProfileName(TEXT("BlockAll"));
		}
	}
	if (!bPreview && Piece == EBuildPiece::TorchStand)
	{
		LightBase = 450.f; LightZ = 205.f;
		FireLight->SetAttenuationRadius(1100.f);
		SetLit(true);
	}
	if (!bPreview && Piece == EBuildPiece::RainCollector) CollectSince = GetWorld()->GetTimeSeconds();
	if (!bPreview && Piece == EBuildPiece::Furnace)
	{
		// 아궁이의 붉은 불빛 (불은 늘 피어 있다)
		LightBase = 260.f; LightZ = 40.f;
		FireLight->SetRelativeLocation(FVector(80.f, 0.f, 45.f));
		FireLight->SetAttenuationRadius(700.f);
		FireLight->SetLightColor(FLinearColor(1.f, 0.35f, 0.1f));
		SetLit(true);
	}
	if (Piece == EBuildPiece::Campfire && !bPreview)
	{
		for (UStaticMeshComponent* P : Parts) P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (bPreview) SetPreviewValid(true);
}

void ABuildPiece::SetPreviewValid(bool bValid)
{
	const FLinearColor C = bValid ? FLinearColor(0.15f, 0.6f, 0.2f) : FLinearColor(0.7f, 0.1f, 0.08f);
	for (UStaticMeshComponent* P : Parts)
	{
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(P->GetMaterial(0));
		if (!MID)
		{
			MID = UMaterialInstanceDynamic::Create(AdriftAssets::BasicMaterial(), this);
			P->SetMaterial(0, MID);
		}
		MID->SetVectorParameterValue(TEXT("Color"), C);
	}
}

FText ABuildPiece::GetInteractPrompt(const AAdriftCharacter* By) const
{
	if (Piece == EBuildPiece::Campfire) return FText::FromString(bLit ? TEXT("불 끄기") : TEXT("불 붙이기 (부싯돌)"));
	if (Piece == EBuildPiece::Bed) return FText::FromString(TEXT("잠자기 (아침까지)"));
	if (Piece == EBuildPiece::TorchStand) return FText::FromString(bLit ? TEXT("횃불 끄기") : TEXT("횃불 붙이기"));
	if (Piece == EBuildPiece::RainCollector)
		return FText::FromString(FString::Printf(TEXT("고인 빗물 마시기 (%d)"), FMath::FloorToInt(CollectedWater())));
	return FText::GetEmpty();
}

bool ABuildPiece::CanInteract(const AAdriftCharacter* By) const
{
	return !bPreview && (Piece == EBuildPiece::Campfire || Piece == EBuildPiece::Bed || Piece == EBuildPiece::TorchStand || Piece == EBuildPiece::RainCollector);
}

void ABuildPiece::Interact(AAdriftCharacter* By)
{
	if (Piece == EBuildPiece::Campfire)
	{
		if (!bLit)
		{
			// 처음 한 번은 부싯돌을 소모하지 않고(설치 비용에 포함), 다시 켤 때는 목재 1개
			if (bEverLit && !By->Inventory->Remove(EItemId::Wood, 1))
			{
				By->Say(TEXT("땔감이 없다."));
				return;
			}
			bEverLit = true;
			SetLit(true);
			By->Say(TEXT("불꽃이 붙었다. 이 작은 불이 지금은 세상의 전부다."));
			if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnStoryEvent(TEXT("FireLit"));
		}
		else
		{
			SetLit(false);
		}
	}
	else if (Piece == EBuildPiece::Bed)
	{
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->TrySleep(By, this);
	}
	else if (Piece == EBuildPiece::TorchStand)
	{
		SetLit(!bLit);
	}
	else if (Piece == EBuildPiece::RainCollector)
	{
		const float W = CollectedWater();
		if (W < 5.f) { By->Say(TEXT("아직 고인 물이 거의 없다.")); return; }
		By->Survival->Consume(0.f, W, 0.f);
		CollectSince = GetWorld()->GetTimeSeconds();
		By->Say(TEXT("미지근하지만 짜지 않은 물. 이것만으로도 살 것 같다."));
		By->PlayFeedback(EFeedback::Pickup);
	}
}

void ABuildPiece::SetLit(bool bOn)
{
	bLit = bOn;
	FireLight->SetVisibility(bOn);
	FireLight->SetIntensity(bOn ? LightBase : 0.f);
	SetActorTickEnabled(bOn);
	const UAdriftSettings* S = UAdriftSettings::Get();
	if (bOn)
	{
		if (UNiagaraSystem* FX = S->FireEffect.LoadSynchronous()) { FireFX->SetAsset(FX); FireFX->Activate(true); }
		if (USoundBase* Snd = S->FireLoopSound.LoadSynchronous()) { FireSound->SetSound(Snd); FireSound->Play(); }
	}
	else
	{
		FireFX->Deactivate();
		FireSound->Stop();
	}
}

void ABuildPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bLit) return;
	// 불빛 일렁임
	FlickerT += DeltaSeconds;
	const float F = 0.82f + 0.1f * FMath::Sin(FlickerT * 13.f) + 0.08f * FMath::Sin(FlickerT * 29.f + 1.3f) + FMath::FRandRange(-0.04f, 0.04f);
	FireLight->SetIntensity(LightBase * F);
	FireLight->SetRelativeLocation(FVector(FMath::Sin(FlickerT * 7.f) * 4.f, FMath::Cos(FlickerT * 9.f) * 4.f, LightZ));
}

float ABuildPiece::CollectedWater() const
{
	// 비가 그친 열대섬에서도 이슬·소나기로 조금씩 고인다: 8초에 1, 최대 60
	return FMath::Min(60.f, (float)((GetWorld()->GetTimeSeconds() - CollectSince) / 8.0));
}
