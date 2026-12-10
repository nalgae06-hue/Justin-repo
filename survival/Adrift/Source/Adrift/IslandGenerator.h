// 섬 생성: 지형(절차적 메시 — 레벨에 랜드스케이프가 있으면 그것 사용), 바다, 자원 배치, 추락 잔해, 시작 지점
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandGenerator.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;

UCLASS()
class ADRIFT_API AIslandGenerator : public AActor
{
	GENERATED_BODY()

public:
	AIslandGenerator();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ocean;

	/** 섬 크기 (m) — 웹 프로토타입과 동일한 지형 공식 */
	UPROPERTY(EditAnywhere, Category = "Island") float SizeMeters = 1100.f;
	UPROPERTY(EditAnywhere, Category = "Island") float IslandRadiusMeters = 360.f;
	UPROPERTY(EditAnywhere, Category = "Island") int32 Resolution = 256;

	UPROPERTY(EditAnywhere, Category = "Spawning") int32 PalmCount = 260;
	UPROPERTY(EditAnywhere, Category = "Spawning") int32 TreeCount = 180;
	UPROPERTY(EditAnywhere, Category = "Spawning") int32 RockCount = 200;
	UPROPERTY(EditAnywhere, Category = "Spawning") int32 BushCount = 320;

	/** 전체 생성 (게임모드가 한 번 호출) */
	void Generate();
	bool IsGenerated() const { return bGenerated; }

	/** 지면 높이 (cm). 랜드스케이프 모드면 라인트레이스 */
	float GroundZ(float X, float Y) const;
	/** 해안 위 시작 지점과 바다 방향 */
	FTransform GetSpawnTransform() const { return SpawnTransform; }
	FVector GetShorePoint() const { return ShorePoint; }
	FVector GetOutDir() const { return OutDir; }
	FVector GetMountainTop() const;
	/** 지형 공식 (m 단위 입력/출력). 에디터의 랜드스케이프 생성기도 사용 */
	float HeightMeters(float Xm, float Ym) const;

	// ---- 동굴 (산기슭의 용암 동굴). 경로는 동굴 로컬 좌표(cm), X = 안쪽 방향, 바닥 = Z 0
	static void CavePath(TArray<FVector>& OutPoints, TArray<float>& OutRadius);
	FTransform GetCaveTransform() const;
	/** 동굴 경로까지의 수평 거리(m)와 그 지점의 동굴 반지름(m) */
	float CaveDistanceM(float Xm, float Ym, float& OutRadiusM) const;

private:
	bool bGenerated = false;
	bool bUseLandscape = false;
	FTransform SpawnTransform;
	FVector ShorePoint = FVector::ZeroVector;
	FVector OutDir = FVector::ForwardVector;
	FRandomStream Rng;

	float BaseHeightMeters(float Xm, float Ym) const;
	float CaveFloorMeters() const;
	void SpawnCave();
	float SlopeAt(float X, float Y) const;
	void BuildGround();
	void BuildOcean();
	void FindSpawn();
	void SpawnResources();
	void SpawnWreck();
	void SpawnOres();
	AActor* SpawnProp(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Color, bool bCollide = true);
};
