#include "AdriftWorldBuilder.h"
#include "GenInternal.h"
#include "AdriftSettings.h"
#include "GameMapsSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, AdriftEditor);

bool UAdriftWorldBuilder::BuildAll(bool bBuildLevel)
{
	const double T0 = FPlatformTime::Seconds();
	FGenTextures Tex;
	FGenMaterials Mat;
	TMap<FString, TArray<FString>> Meshes;

	AdriftGen::BuildTextures(Tex);
	AdriftGen::BuildMaterials(Tex, Mat);
	AdriftGen::BuildMeshes(Mat, Meshes);
	TMap<FName, FString> PartMeshes, PartMats;
	AdriftGen::BuildParts(Tex, Mat, PartMeshes, PartMats);

	// 프로젝트 설정에 연결
	UAdriftSettings* S = GetMutableDefault<UAdriftSettings>();
	auto Fill = [&](TArray<TSoftObjectPtr<UStaticMesh>>& List, const TCHAR* Key)
	{
		List.Reset();
		for (const FString& P : Meshes.FindRef(Key)) List.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(P)));
	};
	Fill(S->PalmMeshes, TEXT("PalmMeshes"));
	Fill(S->TreeMeshes, TEXT("TreeMeshes"));
	Fill(S->BushMeshes, TEXT("BushMeshes"));
	Fill(S->RockMeshes, TEXT("RockMeshes"));
	auto One = [&](const TCHAR* Key) { const TArray<FString> L = Meshes.FindRef(Key); return L.Num() ? TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(L[0])) : TSoftObjectPtr<UStaticMesh>(); };
	S->StickMesh = One(TEXT("StickMesh"));
	S->PebbleMesh = One(TEXT("PebbleMesh"));
	S->CoconutMesh = One(TEXT("CoconutMesh"));
	S->CaveMesh = One(TEXT("CaveMesh"));
	S->GroundMaterial = Mat.Ground;
	S->OceanMaterial = Mat.Ocean;
	S->WoodMaterial = Mat.Wood;
	S->ThatchMaterial = Mat.Thatch;
	S->StoneMaterial = Mat.Rock;
	S->PartMeshes.Reset();
	for (const TPair<FName, FString>& P : PartMeshes) S->PartMeshes.Add(P.Key, TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(P.Value)));
	S->PartMaterials.Reset();
	for (const TPair<FName, FString>& P : PartMats) S->PartMaterials.Add(P.Key, TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(P.Value)));
	S->TryUpdateDefaultConfigFile();

	bool bOk = true;
	if (bBuildLevel)
	{
		bOk = AdriftGen::BuildLevel(Mat.Ground);
		if (bOk)
		{
			UGameMapsSettings* Maps = GetMutableDefault<UGameMapsSettings>();
			Maps->EditorStartupMap = FSoftObjectPath(TEXT("/Game/Maps/Island.Island"));
			UGameMapsSettings::SetGameDefaultMap(TEXT("/Game/Maps/Island.Island"));
			Maps->TryUpdateDefaultConfigFile();
		}
	}
	UE_LOG(LogAdriftGen, Display, TEXT("ADRIFT 생성 완료 %.1f초"), FPlatformTime::Seconds() - T0);
	return bOk;
}
