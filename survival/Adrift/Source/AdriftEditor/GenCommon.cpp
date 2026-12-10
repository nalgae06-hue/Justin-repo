#include "GenCommon.h"
#include "Engine/Texture2D.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "Async/ParallelFor.h"

DEFINE_LOG_CATEGORY(LogAdriftGen);

namespace AdriftGen
{
	UPackage* NewPackage(const FString& LongName)
	{
		UPackage* Pkg = CreatePackage(*LongName);
		Pkg->FullyLoad();
		// 같은 이름의 기존 에셋은 옆으로 치워 새로 만든다
		const FString AssetName = FPackageName::GetLongPackageAssetName(LongName);
		if (UObject* Old = StaticFindObject(UObject::StaticClass(), Pkg, *AssetName))
		{
			Old->Rename(*MakeUniqueObjectName(GetTransientPackage(), Old->GetClass(), *(AssetName + TEXT("_Old"))).ToString(),
				GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			Old->ClearFlags(RF_Public | RF_Standalone);
			Old->MarkAsGarbage();
		}
		return Pkg;
	}

	bool SaveAsset(UObject* Asset)
	{
		UPackage* Pkg = Asset->GetOutermost();
		Pkg->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Asset);
		const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		const bool bOk = UPackage::SavePackage(Pkg, Asset, *File, Args);
		UE_LOG(LogAdriftGen, Display, TEXT("%s %s"), bOk ? TEXT("저장") : TEXT("저장 실패"), *Pkg->GetName());
		return bOk;
	}

	void Fill(int32 W, int32 H, TArray<FColor>& Out, TFunctionRef<FColor(float, float, int32, int32)> Fn)
	{
		Out.SetNumUninitialized(W * H);
		ParallelFor(H, [&](int32 Y)
		{
			for (int32 X = 0; X < W; ++X) Out[Y * W + X] = Fn((X + 0.5f) / W, (Y + 0.5f) / H, X, Y);
		});
	}

	void FillF(int32 W, int32 H, TArray<float>& Out, TFunctionRef<float(float, float, int32, int32)> Fn)
	{
		Out.SetNumUninitialized(W * H);
		ParallelFor(H, [&](int32 Y)
		{
			for (int32 X = 0; X < W; ++X) Out[Y * W + X] = Fn((X + 0.5f) / W, (Y + 0.5f) / H, X, Y);
		});
	}

	void HeightToNormal(const TArray<float>& Hgt, int32 W, int32 H, float Strength, TArray<FColor>& Out)
	{
		Out.SetNumUninitialized(W * H);
		ParallelFor(H, [&](int32 Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const float L = Hgt[Y * W + Wrap(X - 1, W)], R = Hgt[Y * W + Wrap(X + 1, W)];
				const float D = Hgt[Wrap(Y - 1, H) * W + X], U = Hgt[Wrap(Y + 1, H) * W + X];
				// 텍스처 V 는 아래로 증가 → 탄젠트 Y 와 맞추기 위해 부호 반전
				FVector3f N(-(R - L) * Strength, (U - D) * Strength, 1.f);
				N.Normalize();
				Out[Y * W + X] = FColor(
					(uint8)FMath::Clamp(FMath::RoundToInt((N.X * 0.5f + 0.5f) * 255.f), 0, 255),
					(uint8)FMath::Clamp(FMath::RoundToInt((N.Y * 0.5f + 0.5f) * 255.f), 0, 255),
					(uint8)FMath::Clamp(FMath::RoundToInt((N.Z * 0.5f + 0.5f) * 255.f), 0, 255), 255);
			}
		});
	}

	UTexture2D* MakeTexture(const FString& Name, int32 W, int32 H, const TArray<FColor>& Pixels, ETexKind Kind)
	{
		const FString Long = TEXT("/Game/Generated/Textures/") + Name;
		UPackage* Pkg = NewPackage(Long);
		UTexture2D* T = NewObject<UTexture2D>(Pkg, *Name, RF_Public | RF_Standalone);
		T->Source.Init(W, H, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
		switch (Kind)
		{
		case ETexKind::Color:      T->SRGB = true;  T->CompressionSettings = TC_Default; T->CompressionNoAlpha = true; break;
		case ETexKind::ColorAlpha: T->SRGB = true;  T->CompressionSettings = TC_Default; T->CompressionNoAlpha = false; break;
		case ETexKind::Normal:     T->SRGB = false; T->CompressionSettings = TC_Normalmap; T->LODGroup = TEXTUREGROUP_WorldNormalMap; break;
		case ETexKind::Linear:     T->SRGB = false; T->CompressionSettings = TC_Masks; break;
		}
		T->MipGenSettings = TMGS_FromTextureGroup;
		T->AddressX = T->AddressY = TA_Wrap;
		T->PostEditChange();
		SaveAsset(T);
		return T;
	}
}
