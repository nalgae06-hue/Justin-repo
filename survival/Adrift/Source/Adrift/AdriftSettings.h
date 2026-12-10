// 프로젝트 설정 > Game > ADRIFT 에서 실사 에셋(메시/머티리얼/이펙트)을 지정.
// 비어 있으면 엔진 기본 도형으로 대체되어 에셋 없이도 실행된다.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AdriftSettings.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ADRIFT"))
class ADRIFT_API UAdriftSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- 월드 ----
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> GroundMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> OceanMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "World") int32 WorldSeed = 1337;
	/** 레벨에 랜드스케이프가 이미 있으면 절차적 섬 대신 그것을 사용 */
	UPROPERTY(Config, EditAnywhere, Category = "World") bool bUseLevelLandscapeIfPresent = true;

	// ---- 자원 ----
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TArray<TSoftObjectPtr<UStaticMesh>> PalmMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TArray<TSoftObjectPtr<UStaticMesh>> TreeMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TArray<TSoftObjectPtr<UStaticMesh>> RockMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TArray<TSoftObjectPtr<UStaticMesh>> BushMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TSoftObjectPtr<UStaticMesh> StickMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TSoftObjectPtr<UStaticMesh> PebbleMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Resources") TSoftObjectPtr<UStaticMesh> CoconutMesh;
	/** 용암 동굴 (생성기가 만든 SM_Cave). 비어 있으면 동굴 없음 */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UStaticMesh> CaveMesh;

	// ---- 건축 ----
	UPROPERTY(Config, EditAnywhere, Category = "Building") TSoftObjectPtr<UMaterialInterface> WoodMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "Building") TSoftObjectPtr<UMaterialInterface> ThatchMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "Building") TSoftObjectPtr<UMaterialInterface> StoneMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "Building") TSoftObjectPtr<UNiagaraSystem> FireEffect;

	// ---- 사운드 ----
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> ChopSound;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> MineSound;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> BuildSound;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> FireLoopSound;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> OceanAmbience;

	// ---- 생성기가 만든 부품 (도구 · 생물 · 광맥 등). 키: "Tool_IronAxe", "Boar_Body", "Ore_Iron" ...
	UPROPERTY(Config, EditAnywhere, Category = "Generated") TMap<FName, TSoftObjectPtr<UStaticMesh>> PartMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Generated") TMap<FName, TSoftObjectPtr<UMaterialInterface>> PartMaterials;

	static const UAdriftSettings* Get() { return GetDefault<UAdriftSettings>(); }

	/** 생성된 부품 메시 / 머티리얼 (없으면 nullptr) */
	static UStaticMesh* Part(FName Key);
	static UMaterialInterface* PartMat(FName Key);

	/** 배열에서 무작위로 하나 로드, 없으면 nullptr */
	static UStaticMesh* PickMesh(const TArray<TSoftObjectPtr<UStaticMesh>>& List, FRandomStream& Rng);
};

/** 엔진 기본 에셋 (항상 존재) */
namespace AdriftAssets
{
	ADRIFT_API UStaticMesh* Cube();
	ADRIFT_API UStaticMesh* Cylinder();
	ADRIFT_API UStaticMesh* Sphere();
	ADRIFT_API UStaticMesh* Cone();
	ADRIFT_API UStaticMesh* Plane();
	ADRIFT_API UMaterialInterface* BasicMaterial();
	/** 기본 셰이프 머티리얼에 색만 입힌 동적 인스턴스 */
	ADRIFT_API UMaterialInterface* Tinted(UObject* Outer, const FLinearColor& Color);
	/** 설정의 머티리얼이 있으면 그것, 없으면 색 입힌 기본 머티리얼 */
	ADRIFT_API UMaterialInterface* OrTinted(const TSoftObjectPtr<UMaterialInterface>& Soft, UObject* Outer, const FLinearColor& Color);
}
