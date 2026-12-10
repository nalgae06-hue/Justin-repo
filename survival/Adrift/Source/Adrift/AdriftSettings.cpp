#include "AdriftSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UStaticMesh* UAdriftSettings::PickMesh(const TArray<TSoftObjectPtr<UStaticMesh>>& List, FRandomStream& Rng)
{
	if (List.Num() == 0) return nullptr;
	const int32 Start = Rng.RandRange(0, List.Num() - 1);
	for (int32 i = 0; i < List.Num(); ++i)
	{
		if (UStaticMesh* M = List[(Start + i) % List.Num()].LoadSynchronous()) return M;
	}
	return nullptr;
}

namespace
{
	template <typename T>
	T* LoadEngine(const TCHAR* Path)
	{
		return LoadObject<T>(nullptr, Path);
	}
}

UStaticMesh* AdriftAssets::Cube()     { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadEngine<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube")); return M.Get(); }
UStaticMesh* AdriftAssets::Cylinder() { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadEngine<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); return M.Get(); }
UStaticMesh* AdriftAssets::Sphere()   { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadEngine<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere")); return M.Get(); }
UStaticMesh* AdriftAssets::Cone()     { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadEngine<UStaticMesh>(TEXT("/Engine/BasicShapes/Cone.Cone")); return M.Get(); }
UStaticMesh* AdriftAssets::Plane()    { static TWeakObjectPtr<UStaticMesh> M; if (!M.IsValid()) M = LoadEngine<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane")); return M.Get(); }

UMaterialInterface* AdriftAssets::BasicMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> M;
	if (!M.IsValid()) M = LoadEngine<UMaterialInterface>(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	return M.Get();
}

UMaterialInterface* AdriftAssets::Tinted(UObject* Outer, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BasicMaterial(), Outer);
	if (MID) MID->SetVectorParameterValue(TEXT("Color"), Color);
	return MID;
}

UMaterialInterface* AdriftAssets::OrTinted(const TSoftObjectPtr<UMaterialInterface>& Soft, UObject* Outer, const FLinearColor& Color)
{
	if (!Soft.IsNull())
	{
		if (UMaterialInterface* M = Soft.LoadSynchronous()) return M;
	}
	return Tinted(Outer, Color);
}

UStaticMesh* UAdriftSettings::Part(FName Key)
{
	const TSoftObjectPtr<UStaticMesh>* P = Get()->PartMeshes.Find(Key);
	return P ? P->LoadSynchronous() : nullptr;
}

UMaterialInterface* UAdriftSettings::PartMat(FName Key)
{
	const TSoftObjectPtr<UMaterialInterface>* P = Get()->PartMaterials.Find(Key);
	return P ? P->LoadSynchronous() : nullptr;
}
