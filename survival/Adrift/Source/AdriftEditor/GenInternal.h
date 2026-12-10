// 생성 단계 사이에 주고받는 에셋 묶음
#pragma once

#include "GenCommon.h"

class UTexture2D;
class UMaterialInterface;
class UStaticMesh;

struct FGenTextures
{
	UTexture2D* SandD = nullptr;  UTexture2D* SandN = nullptr;
	UTexture2D* GrassD = nullptr; UTexture2D* GrassN = nullptr;
	UTexture2D* RockD = nullptr;  UTexture2D* RockN = nullptr;
	UTexture2D* PalmBarkD = nullptr; UTexture2D* PalmBarkN = nullptr;
	UTexture2D* BarkD = nullptr;  UTexture2D* BarkN = nullptr;
	UTexture2D* FrondD = nullptr;
	UTexture2D* LeavesD = nullptr;
	UTexture2D* WoodD = nullptr;  UTexture2D* WoodN = nullptr;
	UTexture2D* ThatchD = nullptr; UTexture2D* ThatchN = nullptr;
	UTexture2D* WavesN = nullptr;
	UTexture2D* Macro = nullptr;
};

struct FGenMaterials
{
	UMaterialInterface* Ground = nullptr;
	UMaterialInterface* Ocean = nullptr;
	UMaterialInterface* Rock = nullptr;
	UMaterialInterface* PalmBark = nullptr;
	UMaterialInterface* Bark = nullptr;
	UMaterialInterface* Frond = nullptr;
	UMaterialInterface* Leaves = nullptr;
	UMaterialInterface* Wood = nullptr;
	UMaterialInterface* Thatch = nullptr;
	UMaterialInterface* Coconut = nullptr;
};

namespace AdriftGen
{
	void BuildTextures(FGenTextures& T);
	void BuildMaterials(const FGenTextures& T, FGenMaterials& M);
	/** 메시 생성, 반환: 설정에 넣을 경로 목록 */
	void BuildMeshes(const FGenMaterials& M, TMap<FString, TArray<FString>>& OutPaths);
	bool BuildLevel(UMaterialInterface* GroundMaterial);
	/** 도구 · 생물 · 광맥 · 구덩이 부품. 키 → 에셋 경로 */
	void BuildParts(const FGenTextures& T, const FGenMaterials& M, TMap<FName, FString>& OutMeshes, TMap<FName, FString>& OutMats);
}
