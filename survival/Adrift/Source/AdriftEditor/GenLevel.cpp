// 섬 레벨: 게임의 지형 공식으로 랜드스케이프를 만들어 /Game/Maps/Island 로 저장
#include "GenInternal.h"
#include "IslandGenerator.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "Async/ParallelFor.h"

bool AdriftGen::BuildLevel(UMaterialInterface* GroundMaterial)
{
	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
	if (!World) { UE_LOG(LogAdriftGen, Error, TEXT("새 맵을 만들 수 없음")); return false; }

	// 16×16 컴포넌트 × 63 쿼드 = 1008 쿼드, 1.25 m 간격 → 1.26 km
	const int32 QuadsPerComp = 63, Comps = 16, Quads = QuadsPerComp * Comps, N = Quads + 1;
	const float Spacing = 125.f, ZScale = 100.f;
	const float Half = Quads * Spacing * 0.5f;

	const AIslandGenerator* Gen = GetDefault<AIslandGenerator>();
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(N * N);
	ParallelFor(N, [&](int32 Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const float Wx = X * Spacing - Half, Wy = Y * Spacing - Half;
			const float Cm = Gen->HeightMeters(Wx * 0.01f, Wy * 0.01f) * 100.f;
			// 랜드스케이프 높이: 32768 = 0, 1 단위 = ZScale/128 cm
			Heights[Y * N + X] = (uint16)FMath::Clamp(FMath::RoundToInt(32768.f + Cm * 128.f / ZScale), 0, 65535);
		}
	});

	ALandscape* Land = World->SpawnActor<ALandscape>(FVector(-Half, -Half, 0.f), FRotator::ZeroRotator);
	Land->SetActorRelativeScale3D(FVector(Spacing, Spacing, ZScale));
	Land->LandscapeMaterial = GroundMaterial;

	TMap<FGuid, TArray<uint16>> HeightData;
	HeightData.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> LayerData;
	LayerData.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());
	Land->Import(FGuid::NewGuid(), 0, 0, Quads, Quads, 1, QuadsPerComp, HeightData, nullptr, LayerData,
		ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Land->GetLandscapeInfo()) Info->UpdateLayerInfoMap(Land);
	Land->SetActorLabel(TEXT("Island"));

	const bool bOk = UEditorLoadingAndSavingUtils::SaveMap(World, TEXT("/Game/Maps/Island"));
	UE_LOG(LogAdriftGen, Display, TEXT("섬 레벨 %s"), bOk ? TEXT("저장 완료") : TEXT("저장 실패"));
	return bOk;
}
