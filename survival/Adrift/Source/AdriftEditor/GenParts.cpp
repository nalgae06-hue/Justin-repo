// 절차적 부품: 도구·무기(1인칭), 생물(멧돼지·게·할로우), 광맥 머티리얼, 구덩이, 화살
// 텍스처 → 머티리얼 → 메시 순서로 만들고 설정(PartMeshes / PartMaterials)에 넣을 경로를 돌려준다
#include "GenInternal.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshAttributes.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionDesaturation.h"

using namespace AdriftGen;

namespace
{
	// ================================================================ 텍스처
	struct FPartTex
	{
		UTexture2D *FurD, *FurN, *ShellD, *ShellN, *SkinD, *SkinN, *ClothD, *ClothN, *DirtD, *DirtN, *BoneD;
		UTexture2D *OreCopperD, *OreIronD, *OreCoalD, *MetalN;
	};

	void Tex(const FString& Name, int32 S, TFunctionRef<float(float, float)> Height, TFunctionRef<FLinearColor(float, float, float)> Color,
		float NormalStrength, UTexture2D*& OutD, UTexture2D** OutN, TFunctionRef<float(float, float, float)> Alpha = [](float, float, float) { return 1.f; }, bool bAlpha = false)
	{
		TArray<float> H;
		FillF(S, S, H, [&](float U, float V, int32, int32) { return Height(U, V); });
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float h = H[Y * S + X];
			return ToColor(Color(U, V, h), FMath::Clamp(Alpha(U, V, h), 0.f, 1.f));
		});
		OutD = MakeTexture(TEXT("T_") + Name + TEXT("_D"), S, S, D, bAlpha ? ETexKind::ColorAlpha : ETexKind::Color);
		if (OutN)
		{
			TArray<FColor> N; HeightToNormal(H, S, S, NormalStrength, N);
			*OutN = MakeTexture(TEXT("T_") + Name + TEXT("_N"), S, S, N, ETexKind::Normal);
		}
	}

	void BuildPartTextures(FPartTex& T)
	{
		const int32 S = 512;
		// 멧돼지 털: 세로로 길쭉한 뻣뻣한 털 다발
		Tex(TEXT("Fur"), S,
			[](float U, float V) { return FMath::Abs(GNoise(U * 96.f, V * 10.f, 96, 201u)) * 0.6f + Fbm(U, V, 8, 3, 202u) * 0.4f; },
			[](float U, float V, float H)
			{
				FLinearColor C = Mix(FLinearColor(0.07f, 0.05f, 0.04f), FLinearColor(0.27f, 0.2f, 0.14f), 0.4f + Fbm(U, V, 4, 3, 203u) * 0.9f);
				return C * (0.55f + H * 0.8f);
			}, 6.f, T.FurD, &T.FurN);
		// 게 껍데기: 붉은 주황, 오돌토돌한 돌기와 검은 반점
		Tex(TEXT("Shell"), S,
			[](float U, float V) { float F1, F2, Id; Worley(U, V, 18, 211u, F1, F2, Id); return 1.f - FMath::Min(F1 * 1.6f, 1.f) + Fbm(U, V, 12, 3, 212u) * 0.2f; },
			[](float U, float V, float H)
			{
				FLinearColor C = Mix(FLinearColor(0.5f, 0.12f, 0.05f), FLinearColor(0.78f, 0.38f, 0.14f), H);
				if (Fbm(U, V, 10, 3, 213u) > 0.38f) C *= 0.35f;
				return C;
			}, 4.f, T.ShellD, &T.ShellN);
		// 할로우 피부: 잿빛 초록, 검푸른 핏줄, 멍과 흙때
		Tex(TEXT("Skin"), S,
			[](float U, float V) { return Fbm(U, V, 6, 4, 221u) * 0.5f + (1.f - FMath::Abs(Fbm(U, V, 5, 3, 222u))) * 0.25f; },
			[](float U, float V, float H)
			{
				FLinearColor C = Mix(FLinearColor(0.34f, 0.36f, 0.31f), FLinearColor(0.48f, 0.47f, 0.41f), 0.5f + Fbm(U, V, 4, 3, 223u));
				const float Vein = 1.f - FMath::Abs(Fbm(U, V, 7, 3, 224u));
				C = Mix(C, FLinearColor(0.17f, 0.2f, 0.26f), Smooth(0.86f, 0.97f, Vein) * 0.8f);
				C = Mix(C, FLinearColor(0.26f, 0.14f, 0.15f), Smooth(0.3f, 0.6f, Fbm(U, V, 3, 3, 225u)) * 0.5f); // 멍
				C = Mix(C, FLinearColor(0.16f, 0.12f, 0.08f), Smooth(0.25f, 0.6f, Fbm(U, V, 9, 3, 226u)) * 0.6f); // 흙때
				return C;
			}, 3.f, T.SkinD, &T.SkinN);
		// 해진 천: 직조 무늬 + 얼룩 + 찢긴 자리
		Tex(TEXT("Cloth"), S,
			[](float U, float V)
			{
				const float Wx = FMath::Sin(U * 2.f * PI * 128.f), Wy = FMath::Sin(V * 2.f * PI * 128.f);
				return 0.5f + 0.25f * (Wx * 0.5f + 0.5f) * (Wy > 0 ? 1.f : 0.4f) + Fbm(U, V, 6, 3, 231u) * 0.25f;
			},
			[](float U, float V, float H)
			{
				FLinearColor C = Mix(FLinearColor(0.2f, 0.22f, 0.24f), FLinearColor(0.42f, 0.38f, 0.3f), 0.5f + Fbm(U, V, 3, 3, 232u));
				C = Mix(C, FLinearColor(0.16f, 0.07f, 0.05f), Smooth(0.35f, 0.65f, Fbm(U, V, 4, 3, 233u)) * 0.7f); // 마른 피
				C *= 0.7f + H * 0.4f;
				return C;
			}, 2.f, T.ClothD, &T.ClothN);
		// 흙: 검은 흙 + 자갈 + 뿌리
		Tex(TEXT("Dirt"), S,
			[](float U, float V) { float F1, F2, Id; Worley(U, V, 26, 241u, F1, F2, Id); return Fbm(U, V, 8, 4, 242u) * 0.4f + (Id > 0.8f ? Smooth(0.45f, 0.1f, F1) : 0.f) * 0.6f; },
			[](float U, float V, float H)
			{
				FLinearColor C = Mix(FLinearColor(0.1f, 0.075f, 0.05f), FLinearColor(0.24f, 0.18f, 0.12f), 0.5f + Fbm(U, V, 5, 3, 243u));
				if (H > 0.45f) C = Mix(C, FLinearColor(0.38f, 0.35f, 0.31f), (H - 0.45f) * 2.f);
				return C;
			}, 5.f, T.DirtD, &T.DirtN);
		// 뼈 · 엄니
		Tex(TEXT("Bone"), 256,
			[](float U, float V) { return Fbm(U, V, 6, 3, 251u); },
			[](float U, float V, float H) { return Mix(FLinearColor(0.62f, 0.57f, 0.46f), FLinearColor(0.86f, 0.82f, 0.72f), 0.5f + H); },
			0.f, T.BoneD, nullptr);
		// 광맥: 바위 바탕 + 광물 결정 (알파 = 금속성 마스크)
		auto Ore = [&](const TCHAR* Name, uint32 Seed, const FLinearColor& A, const FLinearColor& B, float Cover, UTexture2D*& Out)
		{
			Tex(Name, S,
				[Seed](float U, float V) { return Fbm(U, V, 4, 5, Seed, 0.55f); },
				[Seed, A, B, Cover](float U, float V, float H)
				{
					FLinearColor Rock = Mix(FLinearColor(0.2f, 0.19f, 0.18f), FLinearColor(0.4f, 0.38f, 0.35f), 0.5f + H);
					float F1, F2, Id; Worley(U, V, 14, Seed + 1u, F1, F2, Id);
					const float Vein = Smooth(0.55f, 0.95f, 1.f - FMath::Abs(Fbm(U + 0.1f, V, 3, 3, Seed + 2u)) ) ;
					const float M = FMath::Max(Vein * Cover, Id > 1.f - Cover * 0.6f ? Smooth(0.4f, 0.15f, F1) : 0.f);
					return Mix(Rock, Mix(A, B, Fbm(U, V, 20, 2, Seed + 3u) * 0.5f + 0.5f), M);
				}, 4.f, Out, nullptr,
				[Seed, Cover](float U, float V, float H)
				{
					float F1, F2, Id; Worley(U, V, 14, Seed + 1u, F1, F2, Id);
					const float Vein = Smooth(0.55f, 0.95f, 1.f - FMath::Abs(Fbm(U + 0.1f, V, 3, 3, Seed + 2u)));
					return FMath::Max(Vein * Cover, Id > 1.f - Cover * 0.6f ? Smooth(0.4f, 0.15f, F1) : 0.f);
				}, true);
		};
		Ore(TEXT("OreCopper"), 300u, FLinearColor(0.12f, 0.45f, 0.36f), FLinearColor(0.72f, 0.42f, 0.22f), 0.8f, T.OreCopperD);   // 공작석 초록 + 구리빛
		Ore(TEXT("OreIron"), 310u, FLinearColor(0.42f, 0.15f, 0.07f), FLinearColor(0.55f, 0.52f, 0.5f), 0.75f, T.OreIronD);        // 녹슨 적갈색 + 쇳빛
		Ore(TEXT("OreCoal"), 320u, FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.07f, 0.07f, 0.08f), 1.1f, T.OreCoalD);        // 검은 석탄층
		// 망치로 두드린 금속 표면
		UTexture2D* Dummy = nullptr;
		{
			TArray<float> H;
			FillF(S, S, H, [](float U, float V, int32, int32) { float F1, F2, Id; Worley(U, V, 20, 331u, F1, F2, Id); return F1 * 0.7f + Fbm(U, V, 30, 2, 332u) * 0.15f; });
			TArray<FColor> N; HeightToNormal(H, S, S, 2.f, N);
			T.MetalN = MakeTexture(TEXT("T_Metal_N"), S, S, N, ETexKind::Normal);
		}
		(void)Dummy;
	}

	// ================================================================ 머티리얼
	template <class TExpr>
	TExpr* AddE(UMaterial* M) { return Cast<TExpr>(UMaterialEditingLibrary::CreateMaterialExpression(M, TExpr::StaticClass())); }

	UMaterial* NewMat(const FString& Name)
	{
		UPackage* Pkg = NewPackage(TEXT("/Game/Generated/Materials/") + Name);
		return NewObject<UMaterial>(Pkg, *Name, RF_Public | RF_Standalone | RF_Transactional);
	}
	UMaterial* Done(UMaterial* M)
	{
		M->PreEditChange(nullptr);
		M->PostEditChange();
		for (const FString& E : UMaterialEditingLibrary::RecompileMaterial(M)) UE_LOG(LogAdriftGen, Error, TEXT("%s: %s"), *M->GetName(), *E);
		SaveAsset(M);
		return M;
	}
	UMaterialExpression* K(UMaterial* M, float V) { auto* C = AddE<UMaterialExpressionConstant>(M); C->R = V; return C; }
	UMaterialExpression* K3(UMaterial* M, const FLinearColor& V) { auto* C = AddE<UMaterialExpressionConstant3Vector>(M); C->Constant = V; return C; }

	/** 기본 텍스처 머티리얼. Metal >= 0 이면 금속성 상수, MaskMetal 이면 텍스처 알파로 금속성/거칠기 */
	UMaterial* PartMat(const FString& Name, UTexture2D* D, UTexture2D* N, float Rough, float Tile, const FLinearColor& Tint = FLinearColor::White, float Metal = 0.f, bool bMaskMetal = false)
	{
		UMaterial* M = NewMat(Name);
		auto* UV = AddE<UMaterialExpressionTextureCoordinate>(M);
		UV->UTiling = UV->VTiling = Tile;
		UMaterialExpression* Base = nullptr;
		UMaterialExpressionTextureSample* SD = nullptr;
		if (D)
		{
			SD = AddE<UMaterialExpressionTextureSample>(M);
			SD->Texture = D; SD->SamplerType = SAMPLERTYPE_Color; SD->Coordinates.Expression = UV;
			Base = SD;
			if (!Tint.Equals(FLinearColor::White))
			{
				auto* Mul = AddE<UMaterialExpressionMultiply>(M);
				Mul->A.Expression = SD; Mul->B.Expression = K3(M, Tint);
				Base = Mul;
			}
		}
		else Base = K3(M, Tint);
		UMaterialEditingLibrary::ConnectMaterialProperty(Base, TEXT(""), MP_BaseColor);
		if (N)
		{
			auto* SN = AddE<UMaterialExpressionTextureSample>(M);
			SN->Texture = N; SN->SamplerType = SAMPLERTYPE_Normal; SN->Coordinates.Expression = UV;
			UMaterialEditingLibrary::ConnectMaterialProperty(SN, TEXT(""), MP_Normal);
		}
		if (bMaskMetal && SD)
		{
			auto* LM = AddE<UMaterialExpressionLinearInterpolate>(M);
			LM->A.Expression = K(M, 0.f); LM->B.Expression = K(M, 0.85f);
			UMaterialEditingLibrary::ConnectMaterialExpressions(SD, TEXT("A"), LM, TEXT("Alpha"));
			UMaterialEditingLibrary::ConnectMaterialProperty(LM, TEXT(""), MP_Metallic);
			auto* LR = AddE<UMaterialExpressionLinearInterpolate>(M);
			LR->A.Expression = K(M, Rough); LR->B.Expression = K(M, 0.32f);
			UMaterialEditingLibrary::ConnectMaterialExpressions(SD, TEXT("A"), LR, TEXT("Alpha"));
			UMaterialEditingLibrary::ConnectMaterialProperty(LR, TEXT(""), MP_Roughness);
		}
		else
		{
			if (Metal > 0.f) UMaterialEditingLibrary::ConnectMaterialProperty(K(M, Metal), TEXT(""), MP_Metallic);
			UMaterialEditingLibrary::ConnectMaterialProperty(K(M, Rough), TEXT(""), MP_Roughness);
		}
		return Done(M);
	}

	/** 할로우 몸(사람 골격 메시)용: 썩은 피부 + 허리 아래 해진 바지, 몸통의 찢긴 셔츠. 높이는 기본 자세 기준(cm) */
	UMaterial* FleshMat(const FString& Name, UTexture2D* SkinD, UTexture2D* SkinN, UTexture2D* ClothD)
	{
		UMaterial* M = NewMat(Name);
		M->bUsedWithSkeletalMesh = true;
		auto* UV = AddE<UMaterialExpressionTextureCoordinate>(M); UV->UTiling = UV->VTiling = 4.f;
		auto* UV2 = AddE<UMaterialExpressionTextureCoordinate>(M); UV2->UTiling = UV2->VTiling = 5.f;
		auto* SD = AddE<UMaterialExpressionTextureSample>(M); SD->Texture = SkinD; SD->SamplerType = SAMPLERTYPE_Color; SD->Coordinates.Expression = UV;
		auto* SN = AddE<UMaterialExpressionTextureSample>(M); SN->Texture = SkinN; SN->SamplerType = SAMPLERTYPE_Normal; SN->Coordinates.Expression = UV;
		auto* CD = AddE<UMaterialExpressionTextureSample>(M); CD->Texture = ClothD; CD->SamplerType = SAMPLERTYPE_Color; CD->Coordinates.Expression = UV2;

		// 스키닝 전 위치는 정점 셰이더에서만 읽힌다: 보간기로 픽셀 셰이더에 넘긴다
		auto* PreSkin = AddE<UMaterialExpressionPreSkinnedPosition>(M);
		auto* Pos = AddE<UMaterialExpressionVertexInterpolator>(M); Pos->Input.Expression = PreSkin;
		auto Mask1 = [&](uint32 R, uint32 G, uint32 B)
		{
			auto* C = AddE<UMaterialExpressionComponentMask>(M); C->Input.Expression = Pos; C->R = R; C->G = G; C->B = B; C->A = 0; return C;
		};
		auto* Z = Mask1(0, 0, 1);
		auto* X = Mask1(1, 0, 0);
		// 찢긴 가장자리: 천 텍스처 밝기로 경계를 흔든다
		auto* Noise = AddE<UMaterialExpressionMultiply>(M); Noise->A.Expression = CD; Noise->ConstB = 30.f;
		auto Sat = [&](UMaterialExpression* In) { auto* S = AddE<UMaterialExpressionSaturate>(M); S->Input.Expression = In; return S; };
		auto Mul = [&](UMaterialExpression* A, UMaterialExpression* B) { auto* E = AddE<UMaterialExpressionMultiply>(M); E->A.Expression = A; E->B.Expression = B; return E; };
		auto MulK = [&](UMaterialExpression* A, float B) { auto* E = AddE<UMaterialExpressionMultiply>(M); E->A.Expression = A; E->ConstB = B; return E; };
		auto Sub = [&](UMaterialExpression* A, UMaterialExpression* B) { auto* E = AddE<UMaterialExpressionSubtract>(M); E->A.Expression = A; E->B.Expression = B; return E; };
		auto AddK = [&](UMaterialExpression* A, float B) { auto* E = AddE<UMaterialExpressionAdd>(M); E->A.Expression = A; E->ConstB = B; return E; };
		auto AddExp = [&](UMaterialExpression* A, UMaterialExpression* B) { auto* E = AddE<UMaterialExpressionAdd>(M); E->A.Expression = A; E->B.Expression = B; return E; };
		// 아래 경계(정강이) ~ 위 경계(가슴): 바지 + 셔츠
		auto* Low = Sat(MulK(Sub(Z, AddK(Noise, 30.f)), 0.3f));
		auto* High = Sat(MulK(Sub(AddK(Noise, 128.f), Z), 0.3f));
		auto* AbsX = AddE<UMaterialExpressionAbs>(M); AbsX->Input.Expression = X;
		auto* Torso = Sat(MulK(Sub(AddK(Noise, 17.f), AbsX), 0.3f)); // 팔은 맨살
		auto* Legs = Sat(MulK(Sub(K(M, 98.f), Z), 0.3f));               // 허리 아래는 바지 (다리 폭 제한 없음)
		auto* Cloth = Mul(Mul(Low, High), Sat(AddExp(Torso, Legs)));
		auto* Comp = AddE<UMaterialExpressionComponentMask>(M); Comp->Input.Expression = Cloth; Comp->R = 1; Comp->G = 0; Comp->B = 0; Comp->A = 0;

		auto* SkinCol = AddE<UMaterialExpressionMultiply>(M); SkinCol->A.Expression = SD; SkinCol->B.Expression = K3(M, FLinearColor(1.f, 0.86f, 0.84f)); // 초록기를 빼고 잿빛 · 시체빛으로
		auto* ClothCol = AddE<UMaterialExpressionMultiply>(M); ClothCol->A.Expression = CD; ClothCol->B.Expression = K3(M, FLinearColor(0.55f, 0.5f, 0.45f));
		auto* Desat = AddE<UMaterialExpressionDesaturation>(M); Desat->Input.Expression = SkinCol; Desat->Fraction.Expression = K(M, 0.55f);
		auto* Base = AddE<UMaterialExpressionLinearInterpolate>(M); Base->A.Expression = Desat; Base->B.Expression = ClothCol; Base->Alpha.Expression = Comp;
		UMaterialEditingLibrary::ConnectMaterialProperty(Base, TEXT(""), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(SN, TEXT(""), MP_Normal);
		auto* Rough = AddE<UMaterialExpressionLinearInterpolate>(M); Rough->A.Expression = K(M, 0.48f); Rough->B.Expression = K(M, 0.95f); Rough->Alpha.Expression = Comp;
		UMaterialEditingLibrary::ConnectMaterialProperty(Rough, TEXT(""), MP_Roughness);
		return Done(M);
	}

	struct FPartMats
	{
		UMaterialInterface *Fur, *Shell, *Skin, *Cloth, *Dirt, *Bone, *Iron, *Copper, *Dark, *OreCopper, *OreIron, *OreCoal;
	};

	// ================================================================ 메시 도구
	struct FMB
	{
		struct FVert { FVector3f P, N; FVector2f UV; };
		TArray<FVert> Verts;
		TArray<TArray<int32>> Sections;
		explicit FMB(int32 N) { Sections.SetNum(N); }
		int32 V(const FVector& P, const FVector& N, const FVector2D& UV) { return Verts.Add({ FVector3f(P), FVector3f(N.GetSafeNormal()), FVector2f(UV) }); }
		void Tri(int32 S, int32 A, int32 B, int32 C)
		{
			const FVector3f F = FVector3f::CrossProduct(Verts[B].P - Verts[A].P, Verts[C].P - Verts[A].P);
			const FVector3f W = Verts[A].N + Verts[B].N + Verts[C].N;
			if (FVector3f::DotProduct(F, W) > 0.f) Sections[S].Append({ A, C, B }); else Sections[S].Append({ A, B, C });
		}
		void Quad(int32 S, int32 A, int32 B, int32 C, int32 D) { Tri(S, A, B, C); Tri(S, A, C, D); }
	};

	UStaticMesh* Save(const FString& Name, const FMB& B, const TArray<UMaterialInterface*>& Mats)
	{
		UPackage* Pkg = NewPackage(TEXT("/Game/Generated/Parts/") + Name);
		UStaticMesh* SM = NewObject<UStaticMesh>(Pkg, *Name, RF_Public | RF_Standalone);
		FMeshDescription MD;
		FStaticMeshAttributes Attr(MD);
		Attr.Register();
		auto Pos = Attr.GetVertexPositions();
		auto Nrm = Attr.GetVertexInstanceNormals();
		auto UVs = Attr.GetVertexInstanceUVs();
		auto Slots = Attr.GetPolygonGroupMaterialSlotNames();
		UVs.SetNumChannels(1);
		TArray<FVertexInstanceID> Inst; Inst.SetNum(B.Verts.Num());
		for (int32 i = 0; i < B.Verts.Num(); ++i)
		{
			const FVertexID Vid = MD.CreateVertex();
			Pos[Vid] = B.Verts[i].P;
			Inst[i] = MD.CreateVertexInstance(Vid);
			Nrm[Inst[i]] = B.Verts[i].N;
			UVs.Set(Inst[i], 0, B.Verts[i].UV);
		}
		for (int32 s = 0; s < B.Sections.Num(); ++s)
		{
			if (B.Sections[s].Num() == 0) continue;
			const FPolygonGroupID G = MD.CreatePolygonGroup();
			const FName Slot = *FString::Printf(TEXT("Mat%d"), s);
			Slots[G] = Slot;
			SM->GetStaticMaterials().Add(FStaticMaterial(Mats.IsValidIndex(s) ? Mats[s] : nullptr, Slot, Slot));
			const TArray<int32>& T = B.Sections[s];
			for (int32 t = 0; t + 2 < T.Num(); t += 3) MD.CreateTriangle(G, { Inst[T[t]], Inst[T[t + 1]], Inst[T[t + 2]] });
		}
		FStaticMeshSourceModel& Src = SM->AddSourceModel();
		Src.BuildSettings.bRecomputeNormals = false;
		Src.BuildSettings.bRecomputeTangents = true;
		Src.BuildSettings.bUseMikkTSpace = true;
		Src.BuildSettings.bGenerateLightmapUVs = false;
		Src.BuildSettings.bRemoveDegenerates = true;
		SM->CreateMeshDescription(0, MoveTemp(MD));
		SM->CommitMeshDescription(0);
		SM->CreateBodySetup();
		SM->GetBodySetup()->CollisionTraceFlag = CTF_UseSimpleAsComplex; // 충돌 없음 (부품은 시각용)
		SM->Build(true);
		SM->PostEditChange();
		SaveAsset(SM);
		return SM;
	}

	/** 중심선을 따라가는 관. Radius(t), 단면을 XScale/YScale 로 납작하게 */
	void Tube(FMB& B, int32 Sec, const TArray<FVector>& Path, TFunctionRef<float(float)> Radius, int32 Sides, float VLen = 30.f, float SideScale = 1.f, bool bCaps = true)
	{
		const int32 Rings = Path.Num();
		TArray<int32> Prev, First, Last;
		float Dist = 0.f;
		TArray<FVector> Centers;
		for (int32 r = 0; r < Rings; ++r)
		{
			const float T = (float)r / (Rings - 1);
			if (r > 0) Dist += FVector::Dist(Path[r], Path[r - 1]);
			const FVector Fwd = (Path[FMath::Min(r + 1, Rings - 1)] - Path[FMath::Max(r - 1, 0)]).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(Fwd, FMath::Abs(Fwd.Z) < 0.95f ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
			const FVector Up = FVector::CrossProduct(Side, Fwd);
			const float Rad = Radius(T);
			TArray<int32> Ring;
			for (int32 s = 0; s <= Sides; ++s)
			{
				const float A = 2.f * PI * s / Sides;
				const FVector D = Side * FMath::Cos(A) * SideScale + Up * FMath::Sin(A);
				const FVector N = (Side * FMath::Cos(A) / SideScale + Up * FMath::Sin(A)).GetSafeNormal();
				Ring.Add(B.V(Path[r] + D * Rad, N, FVector2D((float)s / Sides, Dist / VLen)));
			}
			if (r > 0) for (int32 s = 0; s < Sides; ++s) B.Quad(Sec, Prev[s], Prev[s + 1], Ring[s + 1], Ring[s]);
			if (r == 0) First = Ring;
			Prev = Ring;
		}
		if (bCaps)
		{
			auto Cap = [&](const TArray<int32>& Ring, const FVector& C, const FVector& N)
			{
				const int32 Ci = B.V(C, N, FVector2D(0.5f, 0.5f));
				for (int32 s = 0; s < Sides; ++s)
				{
					const int32 A = B.V(FVector(B.Verts[Ring[s]].P), N, FVector2D(0, 0));
					const int32 Bb = B.V(FVector(B.Verts[Ring[s + 1]].P), N, FVector2D(1, 0));
					B.Tri(Sec, Ci, A, Bb);
				}
			};
			Cap(First, Path[0], (Path[0] - Path[1]).GetSafeNormal());
			Cap(Prev, Path.Last(), (Path.Last() - Path[Rings - 2]).GetSafeNormal());
		}
	}

	/** 타원체 (울퉁불퉁 Bump). Deform 으로 모양 조절 */
	void Blob(FMB& B, int32 Sec, const FVector& C, const FVector& R, float Bump, uint32 Seed, int32 Lat = 14, int32 Lon = 20,
		TFunctionRef<FVector(const FVector&)> Deform = [](const FVector& P) { return P; })
	{
		TArray<FVector> Pts; Pts.SetNum((Lat + 1) * (Lon + 1));
		for (int32 i = 0; i <= Lat; ++i)
			for (int32 j = 0; j <= Lon; ++j)
			{
				const float Th = PI * i / Lat, Ph = 2.f * PI * (j % Lon) / Lon;
				const FVector D(FMath::Sin(Th) * FMath::Cos(Ph), FMath::Sin(Th) * FMath::Sin(Ph), FMath::Cos(Th));
				const float N = 1.f + Bump * FMath::PerlinNoise3D(D * 2.2f + FVector(Seed * 0.37f));
				Pts[i * (Lon + 1) + j] = Deform(C + D * R * N);
			}
		const int32 Base = B.Verts.Num();
		for (int32 i = 0; i <= Lat; ++i)
			for (int32 j = 0; j <= Lon; ++j)
			{
				const FVector& P = Pts[i * (Lon + 1) + j];
				const FVector T1 = Pts[i * (Lon + 1) + (j + 1) % (Lon + 1)] - Pts[i * (Lon + 1) + (j + Lon - 1) % (Lon + 1)];
				const FVector T2 = Pts[FMath::Min(i + 1, Lat) * (Lon + 1) + j] - Pts[FMath::Max(i - 1, 0) * (Lon + 1) + j];
				FVector N = FVector::CrossProduct(T1, T2).GetSafeNormal();
				if (N.IsNearlyZero() || FVector::DotProduct(N, P - C) < 0.f) N = N.IsNearlyZero() ? (P - C).GetSafeNormal() : -N;
				B.V(P, N, FVector2D((float)j / Lon * 2.f, (float)i / Lat));
			}
		for (int32 i = 0; i < Lat; ++i)
			for (int32 j = 0; j < Lon; ++j)
				B.Quad(Sec, Base + i * (Lon + 1) + j, Base + (i + 1) * (Lon + 1) + j, Base + (i + 1) * (Lon + 1) + j + 1, Base + i * (Lon + 1) + j + 1);
	}

	/** 8 꼭짓점 육면체 (각진 날 · 판). 순서: 아래 4 (x-y-, x+y-, x+y+, x-y+), 위 4 같은 순서 */
	void Hexa(FMB& B, int32 Sec, const FVector P[8], float UVScale = 20.f)
	{
		const int32 F[6][4] = { {0,1,2,3}, {4,7,6,5}, {0,4,5,1}, {1,5,6,2}, {2,6,7,3}, {3,7,4,0} };
		FVector Ctr = FVector::ZeroVector; for (int32 i = 0; i < 8; ++i) Ctr += P[i] / 8.f;
		for (const auto& Q : F)
		{
			const FVector FC = (P[Q[0]] + P[Q[1]] + P[Q[2]] + P[Q[3]]) / 4.f;
			FVector N = FVector::CrossProduct(P[Q[1]] - P[Q[0]], P[Q[3]] - P[Q[0]]).GetSafeNormal();
			if (FVector::DotProduct(N, FC - Ctr) < 0.f) N = -N;
			int32 Id[4];
			for (int32 k = 0; k < 4; ++k)
			{
				const FVector& V = P[Q[k]];
				Id[k] = B.V(V, N, FVector2D((V.X + V.Y) / UVScale, V.Z / UVScale));
			}
			B.Quad(Sec, Id[0], Id[1], Id[2], Id[3]);
		}
	}
	/** 중심 · 반폭으로 만드는 날: 아래(Z0)와 위(Z1) 단면, 앞쪽(X+) 끝 두께를 EdgeY 로 */
	void Blade(FMB& B, int32 Sec, float X0, float X1, float Z0, float Z1, float BackY, float EdgeY, float FlareZ = 0.f, float Y0 = 0.f)
	{
		const FVector P[8] = {
			FVector(X0, Y0 - BackY, Z0), FVector(X1, Y0 - EdgeY, Z0 - FlareZ), FVector(X1, Y0 + EdgeY, Z0 - FlareZ), FVector(X0, Y0 + BackY, Z0),
			FVector(X0, Y0 - BackY, Z1), FVector(X1, Y0 - EdgeY, Z1 + FlareZ), FVector(X1, Y0 + EdgeY, Z1 + FlareZ), FVector(X0, Y0 + BackY, Z1) };
		Hexa(B, Sec, P);
	}
	TArray<FVector> Line(const FVector& A, const FVector& Bp, int32 N = 6)
	{
		TArray<FVector> L; for (int32 i = 0; i < N; ++i) L.Add(FMath::Lerp(A, Bp, (float)i / (N - 1))); return L;
	}
	/** 끈 감기: 손잡이 둘레에 볼록한 고리 몇 개 */
	void Lashing(FMB& B, int32 Sec, float Z0, float Z1, float R, int32 Wraps)
	{
		for (int32 w = 0; w < Wraps; ++w)
		{
			const float Z = FMath::Lerp(Z0, Z1, (w + 0.5f) / Wraps);
			Tube(B, Sec, Line(FVector(0, 0, Z - 0.6f), FVector(0, 0, Z + 0.6f), 2), [R](float) { return R; }, 10, 5.f);
		}
	}
	void Handle(FMB& B, int32 Sec, float Len, float R0, float R1, float Bend = 0.f)
	{
		TArray<FVector> P;
		for (int32 i = 0; i < 8; ++i) { const float T = i / 7.f; P.Add(FVector(FMath::Sin(T * PI) * Bend, 0, T * Len)); }
		Tube(B, Sec, P, [R0, R1](float T) { return FMath::Lerp(R0, R1, T); }, 10, 25.f);
	}

	// ================================================================ 도구 · 무기
	// 모든 도구: 손잡이 아래쪽이 원점, +Z 로 뻗음, 날은 +X 방향. 섹션 0 = 나무, 1 = 날(돌/금속/뼈), 2 = 끈
	void BuildTools(const FGenMaterials& G, const FPartMats& P, TMap<FName, FString>& Out)
	{
		auto Put = [&](const TCHAR* Key, UStaticMesh* M) { if (M) Out.Add(FName(Key), M->GetPathName()); };

		auto Axe = [&](const TCHAR* Name, UMaterialInterface* HeadMat, bool bStone)
		{
			FMB B(3);
			Handle(B, 0, 62.f, 1.8f, 1.5f, 1.5f);
			if (bStone)
			{
				Blob(B, 1, FVector(5.f, 0, 54.f), FVector(10.f, 2.6f, 6.f), 0.18f, 11u, 10, 14,
					[](const FVector& V) { return FVector(V.X, V.Y * FMath::Lerp(1.f, 0.25f, FMath::Clamp((V.X - 2.f) / 12.f, 0.f, 1.f)), V.Z); });
				Lashing(B, 2, 48.f, 60.f, 2.4f, 6);
			}
			else
			{
				Blade(B, 1, -3.5f, 4.f, 49.f, 59.f, 2.2f, 1.6f);                 // 자루 구멍 부분
				Blade(B, 1, 4.f, 15.f, 49.f, 59.f, 1.6f, 0.25f, 4.f);            // 넓어지는 날
				Blade(B, 1, -8.f, -3.5f, 51.f, 57.f, 1.8f, 2.f);                 // 뒷머리
			}
			return Save(Name, B, { G.Wood, HeadMat, G.Thatch });
		};
		Put(TEXT("Tool_StoneAxe"), Axe(TEXT("SM_Tool_StoneAxe"), G.Rock, true));
		Put(TEXT("Tool_CopperAxe"), Axe(TEXT("SM_Tool_CopperAxe"), P.Copper, false));
		Put(TEXT("Tool_IronAxe"), Axe(TEXT("SM_Tool_IronAxe"), P.Iron, false));

		auto Pick = [&](const TCHAR* Name, UMaterialInterface* HeadMat, float Span, bool bStone)
		{
			FMB B(3);
			Handle(B, 0, 64.f, 1.9f, 1.6f);
			for (int32 s = -1; s <= 1; s += 2)
			{
				TArray<FVector> Arm;
				for (int32 i = 0; i < 6; ++i) { const float T = i / 5.f; Arm.Add(FVector(s * T * Span, 0, 57.f - T * T * 6.f)); }
				Tube(B, 1, Arm, [bStone](float T) { return FMath::Lerp(bStone ? 3.f : 2.2f, 0.3f, FMath::Pow(T, 1.3f)); }, bStone ? 7 : 6, 20.f, bStone ? 1.f : 0.7f);
			}
			Blob(B, 1, FVector(0, 0, 57.f), FVector(4.f, 3.f, 3.5f), 0.1f, 21u, 8, 10);
			if (bStone) Lashing(B, 2, 52.f, 61.f, 2.5f, 5);
			return Save(Name, B, { G.Wood, HeadMat, G.Thatch });
		};
		Put(TEXT("Tool_StonePick"), Pick(TEXT("SM_Tool_StonePick"), G.Rock, 15.f, true));
		Put(TEXT("Tool_CopperPick"), Pick(TEXT("SM_Tool_CopperPick"), P.Copper, 20.f, false));
		Put(TEXT("Tool_IronPick"), Pick(TEXT("SM_Tool_IronPick"), P.Iron, 22.f, false));

		auto Spear = [&](const TCHAR* Name, UMaterialInterface* HeadMat, int32 Style)
		{
			FMB B(3);
			Handle(B, 0, 150.f, 1.7f, 1.4f, 0.8f);
			if (Style == 0)      // 불에 그을려 깎은 나무 끝 + 부싯돌 촉
				Blob(B, 1, FVector(0, 0, 158.f), FVector(2.6f, 1.2f, 9.f), 0.2f, 31u, 10, 10, [](const FVector& V) { const float T = FMath::Clamp((V.Z - 150.f) / 17.f, 0.f, 1.f); return FVector(V.X * (1.f - T * 0.85f), V.Y * (1.f - T * 0.8f), V.Z); });
			else if (Style == 1) // 철: 잎사귀 모양 날
			{
				const FVector Pp[8] = { FVector(-1.4f, -1.f, 149.f), FVector(1.4f, -1.f, 149.f), FVector(1.4f, 1.f, 149.f), FVector(-1.4f, 1.f, 149.f),
					FVector(-4.f, -0.3f, 166.f), FVector(4.f, -0.3f, 166.f), FVector(4.f, 0.3f, 166.f), FVector(-4.f, 0.3f, 166.f) };
				Hexa(B, 1, Pp);
				const FVector Tp[8] = { FVector(-4.f, -0.3f, 166.f), FVector(4.f, -0.3f, 166.f), FVector(4.f, 0.3f, 166.f), FVector(-4.f, 0.3f, 166.f),
					FVector(-0.1f, -0.05f, 182.f), FVector(0.1f, -0.05f, 182.f), FVector(0.1f, 0.05f, 182.f), FVector(-0.1f, 0.05f, 182.f) };
				Hexa(B, 1, Tp);
			}
			else                 // 뼈를 갈아 만든 촉
				Tube(B, 1, Line(FVector(0, 0, 146.f), FVector(0.5f, 0, 172.f), 6), [](float T) { return FMath::Lerp(2.4f, 0.2f, T); }, 7, 15.f, 0.8f);
			Lashing(B, 2, 143.f, 152.f, 2.2f, 5);
			return Save(Name, B, { G.Wood, HeadMat, G.Thatch });
		};
		Put(TEXT("Tool_Spear"), Spear(TEXT("SM_Tool_Spear"), P.Dark, 0));
		Put(TEXT("Tool_IronSpear"), Spear(TEXT("SM_Tool_IronSpear"), P.Iron, 1));
		Put(TEXT("Tool_BoneSpear"), Spear(TEXT("SM_Tool_BoneSpear"), P.Bone, 2));

		{   // 부싯돌 칼: 끈 감은 손잡이 + 떼어 낸 검은 돌날
			FMB B(3);
			Handle(B, 0, 12.f, 1.6f, 1.5f);
			Lashing(B, 2, 1.f, 11.f, 2.0f, 7);
			const FVector Pp[8] = { FVector(-1.6f, -0.7f, 11.f), FVector(1.6f, -0.2f, 11.f), FVector(1.6f, 0.2f, 11.f), FVector(-1.6f, 0.7f, 11.f),
				FVector(-0.6f, -0.25f, 27.f), FVector(0.4f, -0.05f, 27.f), FVector(0.4f, 0.05f, 27.f), FVector(-0.6f, 0.25f, 27.f) };
			Hexa(B, 1, Pp);
			Put(TEXT("Tool_FlintKnife"), Save(TEXT("SM_Tool_FlintKnife"), B, { G.Wood, P.Dark, G.Thatch }));
		}
		{   // 마체테: 가죽 감은 손잡이 + 넓고 긴 철 날
			FMB B(3);
			Handle(B, 0, 13.f, 1.7f, 1.6f);
			Lashing(B, 2, 1.f, 12.f, 2.1f, 6);
			Blade(B, 1, -2.5f, 2.f, 13.f, 50.f, 0.35f, 0.08f, 0.f);
			const FVector Tp[8] = { FVector(-2.5f, -0.35f, 50.f), FVector(2.f, -0.08f, 50.f), FVector(2.f, 0.08f, 50.f), FVector(-2.5f, 0.35f, 50.f),
				FVector(-1.f, -0.2f, 60.f), FVector(4.5f, -0.05f, 57.f), FVector(4.5f, 0.05f, 57.f), FVector(-1.f, 0.2f, 60.f) };
			Hexa(B, 1, Tp);
			Blade(B, 1, -3.5f, 3.5f, 12.5f, 14.f, 1.2f, 1.2f); // 날밑
			Put(TEXT("Tool_Machete"), Save(TEXT("SM_Tool_Machete"), B, { G.Wood, P.Iron, P.Fur }));
		}
		{   // 곤봉: 굵어지는 옹이 몽둥이 + 박아 넣은 돌
			FMB B(3);
			TArray<FVector> Pt; for (int32 i = 0; i < 10; ++i) { const float T = i / 9.f; Pt.Add(FVector(FMath::Sin(T * 2.f) * 1.5f, 0, T * 64.f)); }
			Tube(B, 0, Pt, [](float T) { return FMath::Lerp(1.9f, 5.5f, FMath::Pow(T, 2.2f)) * (1.f + 0.08f * FMath::Sin(T * 40.f)); }, 12, 25.f);
			for (int32 k = 0; k < 5; ++k)
			{
				const float A = k * 2.4f, Z = 48.f + (k % 3) * 5.f;
				Blob(B, 1, FVector(FMath::Cos(A) * 5.f, FMath::Sin(A) * 5.f, Z), FVector(2.2f, 2.f, 1.8f), 0.25f, 40u + k, 6, 8);
			}
			Lashing(B, 2, 4.f, 14.f, 2.3f, 5);
			Put(TEXT("Tool_Club"), Save(TEXT("SM_Tool_Club"), B, { G.Bark, G.Rock, G.Thatch }));
		}
		{   // 삽: 긴 자루 + 넓적한 돌 삽날
			FMB B(3);
			Handle(B, 0, 70.f, 1.8f, 1.6f);
			const FVector Pp[8] = { FVector(-8.f, -0.8f, 68.f), FVector(8.f, -0.8f, 68.f), FVector(8.f, 0.8f, 68.f), FVector(-8.f, 0.8f, 68.f),
				FVector(-10.f, -0.5f, 88.f), FVector(10.f, -0.5f, 88.f), FVector(10.f, 0.5f, 88.f), FVector(-10.f, 0.5f, 88.f) };
			Hexa(B, 1, Pp);
			const FVector Tp[8] = { FVector(-10.f, -0.5f, 88.f), FVector(10.f, -0.5f, 88.f), FVector(10.f, 0.5f, 88.f), FVector(-10.f, 0.5f, 88.f),
				FVector(-3.f, -0.3f, 97.f), FVector(3.f, -0.3f, 97.f), FVector(3.f, 0.3f, 97.f), FVector(-3.f, 0.3f, 97.f) };
			Hexa(B, 1, Tp);
			Lashing(B, 2, 62.f, 70.f, 2.3f, 5);
			Put(TEXT("Tool_Shovel"), Save(TEXT("SM_Tool_Shovel"), B, { G.Wood, G.Rock, G.Thatch }));
		}
		{   // 활: 휘어진 나무 활대 + 시위
			FMB B(3);
			TArray<FVector> Limb;
			for (int32 i = 0; i <= 16; ++i) { const float T = i / 16.f * 2.f - 1.f; Limb.Add(FVector(-(1.f - T * T) * 14.f + FMath::Abs(T) * FMath::Abs(T) * T * 0.f, 0, T * 62.f + 18.f)); }
			Tube(B, 0, Limb, [](float T) { const float C = 1.f - FMath::Abs(T * 2.f - 1.f); return 0.8f + C * 1.1f; }, 8, 20.f, 0.7f);
			Tube(B, 2, Line(Limb[0], Limb.Last(), 2), [](float) { return 0.18f; }, 4, 50.f, 1.f, false);
			Lashing(B, 2, 13.f, 23.f, 2.2f, 4);
			Put(TEXT("Tool_Bow"), Save(TEXT("SM_Tool_Bow"), B, { G.Bark, G.Rock, G.Thatch }));
		}
		{   // 횃불: 막대 + 기름 먹인 천 뭉치 (그을음)
			FMB B(3);
			Handle(B, 0, 52.f, 1.8f, 2.1f, 1.f);
			Blob(B, 2, FVector(0, 0, 53.f), FVector(3.6f, 3.6f, 7.f), 0.25f, 51u, 10, 12);
			Put(TEXT("Tool_Torch"), Save(TEXT("SM_Tool_Torch"), B, { G.Bark, G.Rock, P.Dark }));
		}
		{   // 화살: +X 방향 (촉이 앞), 원점 = 깃 쪽 끝
			FMB B(3);
			Tube(B, 0, Line(FVector(0, 0, 0), FVector(72.f, 0, 0), 2), [](float) { return 0.45f; }, 6, 40.f);
			const FVector Pp[8] = { FVector(72.f, -1.3f, -0.25f), FVector(72.f, 1.3f, -0.25f), FVector(72.f, 1.3f, 0.25f), FVector(72.f, -1.3f, 0.25f),
				FVector(80.f, -0.05f, -0.05f), FVector(80.f, 0.05f, -0.05f), FVector(80.f, 0.05f, 0.05f), FVector(80.f, -0.05f, 0.05f) };
			Hexa(B, 1, Pp);
			for (int32 f = 0; f < 3; ++f) // 깃 (야자잎 조각)
			{
				const float A = f * 2.f * PI / 3.f;
				const FVector D(0, FMath::Cos(A), FMath::Sin(A));
				const FVector Q[8] = { FVector(2.f, 0, 0) + D * 0.4f, FVector(12.f, 0, 0) + D * 0.4f, FVector(12.f, 0, 0) + D * 0.6f, FVector(2.f, 0, 0) + D * 0.6f,
					FVector(1.f, 0, 0) + D * 2.6f, FVector(9.f, 0, 0) + D * 1.6f, FVector(9.f, 0, 0) + D * 1.7f, FVector(1.f, 0, 0) + D * 2.7f };
				Hexa(B, 2, Q);
			}
			Put(TEXT("Arrow"), Save(TEXT("SM_Arrow"), B, { G.Wood, P.Dark, G.Frond }));
		}
	}

	// ================================================================ 생물
	void BuildCreatures(const FPartMats& P, TMap<FName, FString>& Out)
	{
		auto Put = [&](const TCHAR* Key, UStaticMesh* M) { if (M) Out.Add(FName(Key), M->GetPathName()); };

		// ---- 멧돼지: 몸 중심 원점, 앞이 +X. 어깨가 솟은 육중한 몸
		{
			FMB B(2);
			Blob(B, 0, FVector::ZeroVector, FVector(60.f, 26.f, 30.f), 0.08f, 61u, 18, 24, [](const FVector& V)
			{
				const float Front = FMath::Clamp((V.X + 20.f) / 70.f, 0.f, 1.f);
				FVector R = V;
				R.Z += Front * 9.f * FMath::Clamp(V.Z / 30.f + 0.4f, 0.f, 1.f);       // 어깨 혹
				R.Y *= 1.f + Front * 0.18f;
				if (V.Z > 18.f) R.Z += 3.f * FMath::Abs(FMath::Sin(V.X * 0.4f));       // 등줄기 갈기
				if (V.X < -50.f) R.Z -= (V.X + 50.f) * 0.3f;                             // 엉덩이 처짐
				return R;
			});
			// 꼬리
			Tube(B, 0, { FVector(-58.f, 0, 10.f), FVector(-66.f, 0, 2.f), FVector(-68.f, 0, -10.f) }, [](float T) { return FMath::Lerp(2.f, 0.6f, T); }, 6, 10.f);
			Put(TEXT("Boar_Body"), Save(TEXT("SM_Boar_Body"), B, { P.Fur, P.Bone }));
		}
		{   // 머리: 목(원점)에서 +X 로 뻗는 쐐기형 + 주둥이 + 엄니 + 귀 + 눈
			FMB B(3);
			TArray<FVector> Path; for (int32 i = 0; i < 10; ++i) { const float T = i / 9.f; Path.Add(FVector(T * 54.f, 0, -T * T * 12.f)); }
			Tube(B, 0, Path, [](float T) { return FMath::Lerp(19.f, 7.5f, FMath::Pow(T, 0.8f)); }, 16, 30.f, 0.82f);
			Blob(B, 0, FVector(55.f, 0, -12.f), FVector(4.f, 7.f, 6.f), 0.05f, 62u, 8, 12); // 코 끝
			for (int32 s = -1; s <= 1; s += 2)
			{
				Tube(B, 1, { FVector(44.f, s * 6.f, -16.f), FVector(48.f, s * 8.5f, -10.f), FVector(50.f, s * 9.5f, -2.f), FVector(48.f, s * 8.f, 3.f) }, [](float T) { return FMath::Lerp(1.8f, 0.3f, T); }, 6, 10.f);
				Blob(B, 0, FVector(6.f, s * 11.f, 16.f), FVector(5.f, 2.f, 8.f), 0.1f, 63u, 6, 8, [s](const FVector& V) { return FVector(V.X - (V.Z - 16.f) * 0.5f, V.Y + s * (V.Z - 16.f) * 0.3f, V.Z); });
				Blob(B, 2, FVector(24.f, s * 11.5f, 5.f), FVector(1.6f, 1.2f, 1.6f), 0.f, 64u, 6, 8);
			}
			Put(TEXT("Boar_Head"), Save(TEXT("SM_Boar_Head"), B, { P.Fur, P.Bone, P.Dark }));
		}
		{   // 다리: 위(원점)에서 아래로, 발굽
			FMB B(2);
			Tube(B, 0, { FVector(0, 0, 0), FVector(1.f, 0, -18.f), FVector(-1.f, 0, -32.f), FVector(1.f, 0, -42.f) }, [](float T) { return FMath::Lerp(8.f, 3.6f, FMath::Pow(T, 0.7f)); }, 10, 15.f);
			Blob(B, 1, FVector(2.f, 0, -44.f), FVector(4.5f, 4.f, 3.f), 0.05f, 65u, 6, 10);
			Put(TEXT("Boar_Leg"), Save(TEXT("SM_Boar_Leg"), B, { P.Fur, P.Dark }));
		}

		// ---- 야자집게(게)
		{
			FMB B(2);
			Blob(B, 0, FVector::ZeroVector, FVector(15.f, 21.f, 7.5f), 0.12f, 71u, 12, 20, [](const FVector& V) { FVector R = V; if (R.Z < 0) R.Z *= 0.5f; R.X += FMath::Abs(V.Y) * -0.12f; return R; });
			for (int32 s = -1; s <= 1; s += 2)
			{
				Tube(B, 0, Line(FVector(13.f, s * 5.f, 4.f), FVector(17.f, s * 6.f, 11.f), 3), [](float) { return 0.8f; }, 5, 5.f);
				Blob(B, 1, FVector(17.f, s * 6.f, 12.f), FVector(1.5f, 1.5f, 1.5f), 0.f, 72u, 6, 8);
			}
			Put(TEXT("Crab_Body"), Save(TEXT("SM_Crab_Body"), B, { P.Shell, P.Dark }));
		}
		{
			FMB B(1);
			Tube(B, 0, { FVector(0, 0, 0), FVector(0, 9.f, 7.f), FVector(0, 18.f, 6.f), FVector(0, 25.f, -6.f), FVector(0, 28.f, -14.f) }, [](float T) { return FMath::Lerp(2.4f, 0.7f, T); }, 7, 10.f);
			Put(TEXT("Crab_Leg"), Save(TEXT("SM_Crab_Leg"), B, { P.Shell }));
		}
		{
			FMB B(1);
			Tube(B, 0, { FVector(0, 0, 0), FVector(7.f, 0, 3.f), FVector(13.f, 0, 3.f) }, [](float T) { return FMath::Lerp(2.6f, 3.4f, T); }, 8, 10.f);
			Blob(B, 0, FVector(20.f, 0, 3.f), FVector(8.f, 4.5f, 5.f), 0.1f, 73u, 10, 12);
			Tube(B, 0, { FVector(26.f, 0, 5.f), FVector(32.f, 0, 4.f), FVector(35.f, 0, 1.f) }, [](float T) { return FMath::Lerp(2.f, 0.4f, T); }, 6, 8.f);
			Tube(B, 0, { FVector(26.f, 0, 0.f), FVector(31.f, 0, -1.f), FVector(33.f, 0, 1.5f) }, [](float T) { return FMath::Lerp(1.6f, 0.3f, T); }, 6, 8.f);
			Put(TEXT("Crab_Claw"), Save(TEXT("SM_Crab_Claw"), B, { P.Shell }));
		}

		// ---- 할로우: 수척한 사람 (해진 옷 + 잿빛 피부)
		{   // 몸통: 엉덩이(원점)에서 위로. 섹션 0 = 피부(목·가슴 트임), 1 = 옷
			FMB B(2);
			TArray<FVector> Path; for (int32 i = 0; i < 10; ++i) Path.Add(FVector(0, 0, i / 9.f * 58.f));
			Tube(B, 1, Path, [](float T)
			{
				const float Waist = 14.f, Chest = 18.f, Shoulder = 19.5f;
				return T < 0.35f ? FMath::Lerp(16.f, Waist, T / 0.35f) : T < 0.75f ? FMath::Lerp(Waist, Chest, (T - 0.35f) / 0.4f) : FMath::Lerp(Chest, Shoulder * 0.85f, (T - 0.75f) / 0.25f);
			}, 16, 30.f, 0.62f);
			// 앙상한 쇄골 · 목
			Tube(B, 0, Line(FVector(0, 0, 55.f), FVector(2.f, 0, 66.f), 4), [](float T) { return FMath::Lerp(7.5f, 5.5f, T); }, 10, 15.f);
			Blob(B, 0, FVector(4.f, 0, 52.f), FVector(6.f, 14.f, 5.f), 0.08f, 81u, 8, 12); // 드러난 가슴 위쪽
			Put(TEXT("Hollow_Torso"), Save(TEXT("SM_Hollow_Torso"), B, { P.Skin, P.Cloth }));
		}
		{   // 머리: 목 아래(원점) 기준. 퀭한 눈구멍, 벌어진 턱, 듬성한 머리털
			FMB B(3);
			Blob(B, 0, FVector(1.f, 0, 14.f), FVector(10.5f, 9.f, 12.5f), 0.05f, 82u, 16, 20, [](const FVector& V)
			{
				FVector R = V;
				if (V.X > 6.f && V.Z > 12.f && V.Z < 19.f && FMath::Abs(V.Y) > 1.5f && FMath::Abs(V.Y) < 7.f) R.X -= 2.2f; // 눈구멍
				if (V.X > 4.f && V.Z < 10.f) R.X -= 1.f;                                                                     // 홀쭉한 볼
				return R;
			});
			Blob(B, 0, FVector(5.f, 0, 3.f), FVector(7.f, 6.5f, 4.f), 0.05f, 83u, 10, 12, [](const FVector& V) { return FVector(V.X, V.Y, V.Z - FMath::Max(0.f, V.X - 4.f) * 0.5f); }); // 늘어진 턱
			for (int32 s = -1; s <= 1; s += 2) Blob(B, 2, FVector(8.6f, s * 4.f, 15.5f), FVector(1.2f, 1.6f, 1.2f), 0.f, 84u, 6, 8); // 텅 빈 눈
			Blob(B, 1, FVector(-1.f, 0, 19.f), FVector(10.f, 9.f, 7.f), 0.35f, 85u, 10, 14); // 엉킨 머리털
			Put(TEXT("Hollow_Head"), Save(TEXT("SM_Hollow_Head"), B, { P.Skin, P.Fur, P.Dark }));
		}
		{   // 팔: 어깨(원점)에서 아래로. 찢어진 소매 + 앙상한 팔 + 긴 손가락
			FMB B(2);
			Tube(B, 0, { FVector(0, 0, 0), FVector(0.5f, 0, -30.f), FVector(1.5f, 0, -60.f) }, [](float T) { return FMath::Lerp(5.f, 3.2f, T); }, 10, 15.f);
			Tube(B, 1, { FVector(0, 0, 2.f), FVector(0.3f, 0, -22.f) }, [](float T) { return FMath::Lerp(6.5f, 6.0f, T); }, 10, 15.f);
			Blob(B, 0, FVector(1.5f, 0, -64.f), FVector(2.4f, 4.f, 5.f), 0.05f, 86u, 8, 10);
			for (int32 f = 0; f < 4; ++f)
			{
				const float Y = -3.f + f * 2.f;
				Tube(B, 0, { FVector(2.f, Y, -68.f), FVector(3.5f, Y, -73.f), FVector(5.5f, Y, -77.f) }, [](float T) { return FMath::Lerp(0.8f, 0.45f, T); }, 5, 5.f);
			}
			Put(TEXT("Hollow_Arm"), Save(TEXT("SM_Hollow_Arm"), B, { P.Skin, P.Cloth }));
		}
		{   // 다리: 엉덩이(원점)에서 아래로. 해진 바지 + 맨발
			FMB B(2);
			Tube(B, 1, { FVector(0, 0, 0), FVector(1.f, 0, -40.f), FVector(-0.5f, 0, -72.f) }, [](float T) { return FMath::Lerp(8.5f, 6.f, T); }, 12, 20.f);
			Tube(B, 0, { FVector(-0.5f, 0, -70.f), FVector(-0.5f, 0, -84.f) }, [](float T) { return FMath::Lerp(4.2f, 3.6f, T); }, 10, 10.f);
			Blob(B, 0, FVector(5.f, 0, -86.f), FVector(10.f, 4.2f, 3.2f), 0.05f, 87u, 8, 12);
			Put(TEXT("Hollow_Leg"), Save(TEXT("SM_Hollow_Leg"), B, { P.Skin, P.Cloth }));
		}
	}

	// ================================================================ 새 생물: 독사 · 왕도마뱀 · 바다거북 · 갈매기
	void BuildWildlife(const FPartMats& P, TMap<FName, FString>& Out)
	{
		auto Put = [&](const TCHAR* Key, UStaticMesh* M) { if (M) Out.Add(FName(Key), M->GetPathName()); };
		const int32 S = 512;
		UTexture2D *ScaleD, *ScaleN, *TShellD, *TShellN, *FeatherD, *FeatherN;
		// 파충류 비늘: 촘촘한 세포 모양 돌기 + 얼룩 (색은 머티리얼에서 입힌다)
		Tex(TEXT("Scales"), S,
			[](float U, float V) { float F1, F2, Id; Worley(U, V, 56, 401u, F1, F2, Id); return FMath::Clamp((F2 - F1) * 2.2f, 0.f, 1.f) * 0.8f + Fbm(U, V, 8, 3, 402u) * 0.2f; },
			[](float U, float V, float H)
			{
				const float Blot = Smooth(0.15f, 0.45f, Fbm(U, V, 5, 3, 403u));
				const float Speck = Smooth(0.35f, 0.6f, Fbm(U, V, 22, 2, 404u));
				FLinearColor C = Mix(FLinearColor(0.55f, 0.55f, 0.5f), FLinearColor(0.85f, 0.83f, 0.74f), Speck * 0.6f);
				C = Mix(C, FLinearColor(0.2f, 0.2f, 0.18f), Blot * 0.75f);
				return C * (0.45f + H * 0.7f);
			}, 5.f, ScaleD, &ScaleN);
		// 거북 등딱지: 큰 판(인갑) + 어두운 이음매 + 판마다 퍼지는 줄무늬
		Tex(TEXT("TurtleShell"), S,
			[](float U, float V) { float F1, F2, Id; Worley(U, V, 5, 411u, F1, F2, Id); return Smooth(0.f, 0.12f, F2 - F1) * (0.7f + 0.3f * (1.f - F1)) + Fbm(U, V, 16, 3, 412u) * 0.12f; },
			[](float U, float V, float H)
			{
				float F1, F2, Id; Worley(U, V, 5, 411u, F1, F2, Id);
				const float Ring = 0.5f + 0.5f * FMath::Sin(F1 * 60.f + Fbm(U, V, 10, 2, 413u) * 6.f);
				FLinearColor C = Mix(FLinearColor(0.09f, 0.06f, 0.025f), FLinearColor(0.36f, 0.23f, 0.08f), Ring * (0.4f + Id * 0.6f));
				C = Mix(C, FLinearColor(0.03f, 0.025f, 0.015f), 1.f - Smooth(0.f, 0.06f, F2 - F1));
				return C * (0.7f + H * 0.4f);
			}, 5.f, TShellD, &TShellN);
		// 깃털: 가는 결
		Tex(TEXT("Feather"), 256,
			[](float U, float V) { return FMath::Abs(GNoise(U * 6.f, V * 90.f, 90, 421u)) * 0.7f + Fbm(U, V, 4, 2, 422u) * 0.3f; },
			[](float U, float V, float H) { return Mix(FLinearColor(0.62f, 0.63f, 0.62f), FLinearColor(0.9f, 0.9f, 0.88f), 0.4f + H * 0.8f); },
			2.f, FeatherD, &FeatherN);
		UMaterialInterface* Snake   = PartMat(TEXT("M_SnakeSkin"), ScaleD, ScaleN, 0.45f, 2.f, FLinearColor(0.32f, 0.36f, 0.16f));
		UMaterialInterface* Lizard  = PartMat(TEXT("M_LizardSkin"), ScaleD, ScaleN, 0.7f, 2.f, FLinearColor(0.3f, 0.28f, 0.22f));
		UMaterialInterface* TSkin   = PartMat(TEXT("M_TurtleSkin"), ScaleD, ScaleN, 0.6f, 1.f, FLinearColor(0.4f, 0.42f, 0.33f));
		UMaterialInterface* TShell  = PartMat(TEXT("M_TurtleShell"), TShellD, TShellN, 0.35f, 1.f);
		UMaterialInterface* Belly   = PartMat(TEXT("M_TurtleBelly"), ScaleD, ScaleN, 0.7f, 1.f, FLinearColor(0.85f, 0.75f, 0.5f));
		UMaterialInterface* White   = PartMat(TEXT("M_Feather"), FeatherD, FeatherN, 0.8f, 2.f);
		UMaterialInterface* Grey    = PartMat(TEXT("M_FeatherGrey"), FeatherD, FeatherN, 0.8f, 2.f, FLinearColor(0.5f, 0.54f, 0.58f));
		UMaterialInterface* Beak    = PartMat(TEXT("M_Beak"), nullptr, nullptr, 0.4f, 1.f, FLinearColor(0.75f, 0.52f, 0.08f));

		// ---- 독사: 머리(목이 원점, +X 앞) · 몸 마디(가장 굵은 마디 기준, 코드에서 가늘게)
		{
			FMB B(2);
			Blob(B, 0, FVector(4.f, 0, 0), FVector(6.5f, 3.6f, 2.3f), 0.03f, 431u, 10, 14, [](const FVector& V)
			{
				FVector R = V;
				R.Y *= FMath::Lerp(1.1f, 0.6f, FMath::Clamp((V.X + 2.f) / 13.f, 0.f, 1.f)); // 삼각형 독사 머리
				if (R.Z < 0) R.Z *= 0.6f;
				return R;
			});
			for (int32 s = -1; s <= 1; s += 2) Blob(B, 1, FVector(6.f, s * 2.4f, 1.2f), FVector(0.9f, 0.7f, 0.8f), 0.f, 432u, 6, 8);
			Put(TEXT("Snake_Head"), Save(TEXT("SM_Snake_Head"), B, { Snake, P.Dark }));
		}
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(8.f, 5.5f, 4.2f), 0.02f, 433u, 8, 12, [](const FVector& V) { FVector R = V; if (R.Z < 0) R.Z *= 0.55f; return R; });
			Put(TEXT("Snake_Seg"), Save(TEXT("SM_Snake_Seg"), B, { Snake }));
		}
		// ---- 왕도마뱀
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(48.f, 17.f, 10.f), 0.05f, 441u, 16, 22, [](const FVector& V)
			{
				FVector R = V;
				if (R.Z < 0) R.Z *= 0.6f;
				if (V.Z > 7.f) R.Z += 1.2f * FMath::Abs(FMath::Sin(V.X * 0.5f)); // 등줄기 돌기
				R.Y *= 1.f - FMath::Clamp(FMath::Abs(V.X) / 48.f, 0.f, 1.f) * 0.15f;
				return R;
			});
			Put(TEXT("Lizard_Body"), Save(TEXT("SM_Lizard_Body"), B, { Lizard }));
		}
		{
			FMB B(2);
			Tube(B, 0, Line(FVector(-16.f, 0, -2.f), FVector(-2.f, 0, 0), 4), [](float T) { return FMath::Lerp(8.f, 7.f, T); }, 12, 15.f, 0.7f); // 목
			Blob(B, 0, FVector(6.f, 0, 0), FVector(16.f, 7.f, 5.f), 0.03f, 442u, 12, 16, [](const FVector& V)
			{
				FVector R = V;
				R.Y *= FMath::Lerp(1.05f, 0.55f, FMath::Clamp((V.X + 10.f) / 32.f, 0.f, 1.f));
				R.Z *= FMath::Lerp(1.f, 0.6f, FMath::Clamp((V.X + 10.f) / 32.f, 0.f, 1.f));
				return R;
			});
			for (int32 s = -1; s <= 1; s += 2) Blob(B, 1, FVector(4.f, s * 5.2f, 2.5f), FVector(1.2f, 1.f, 1.1f), 0.f, 443u, 6, 8);
			Put(TEXT("Lizard_Head"), Save(TEXT("SM_Lizard_Head"), B, { Lizard, P.Dark }));
		}
		{   // 다리: 위(원점)에서 아래로, 발가락 발톱
			FMB B(2);
			Tube(B, 0, { FVector(0, 0, 0), FVector(0, 0, -7.f), FVector(1.f, 0, -13.f) }, [](float T) { return FMath::Lerp(4.f, 2.4f, T); }, 8, 10.f);
			for (int32 f = -2; f <= 2; ++f)
				Tube(B, 1, { FVector(1.f, 0, -13.f), FVector(4.f, f * 1.6f, -15.f), FVector(7.f, f * 2.4f, -16.f) }, [](float T) { return FMath::Lerp(0.8f, 0.25f, T); }, 5, 5.f);
			Put(TEXT("Lizard_Leg"), Save(TEXT("SM_Lizard_Leg"), B, { Lizard, P.Dark }));
		}
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(11.f, 10.f, 7.5f), 0.02f, 444u, 8, 12);
			Put(TEXT("Lizard_Tail"), Save(TEXT("SM_Lizard_Tail"), B, { Lizard }));
		}
		// ---- 바다거북
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(48.f, 38.f, 17.f), 0.03f, 451u, 18, 26, [](const FVector& V)
			{
				FVector R = V;
				if (R.Z < 0) R.Z *= 0.25f;
				R.X += (V.X < 0 ? -0.08f : 0.f) * FMath::Abs(V.Y);                            // 뒤가 살짝 뾰족
				R.Z -= FMath::Max(0.f, FMath::Abs(V.Y) - 30.f) * 0.3f;                         // 가장자리가 얇게
				return R;
			});
			Put(TEXT("Turtle_Shell"), Save(TEXT("SM_Turtle_Shell"), B, { TShell }));
		}
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(42.f, 33.f, 5.f), 0.02f, 452u, 12, 18);
			Put(TEXT("Turtle_Plastron"), Save(TEXT("SM_Turtle_Plastron"), B, { Belly }));
		}
		{
			FMB B(2);
			Tube(B, 0, Line(FVector(-14.f, 0, -3.f), FVector(-2.f, 0, 0), 4), [](float T) { return FMath::Lerp(6.5f, 5.5f, T); }, 12, 15.f);
			Blob(B, 0, FVector(5.f, 0, 1.f), FVector(10.f, 7.f, 6.5f), 0.03f, 453u, 12, 16, [](const FVector& V) { FVector R = V; if (V.X > 8.f) R.Z -= (V.X - 8.f) * 0.35f; return R; });
			for (int32 s = -1; s <= 1; s += 2) Blob(B, 1, FVector(9.f, s * 5.f, 3.f), FVector(1.4f, 1.1f, 1.3f), 0.f, 454u, 6, 8);
			Put(TEXT("Turtle_Head"), Save(TEXT("SM_Turtle_Head"), B, { TSkin, P.Dark }));
		}
		{   // 지느러미: 가운데가 원점, 앞쪽 큰 지느러미 기준 (뒤쪽은 코드에서 줄인다)
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(21.f, 7.5f, 2.2f), 0.03f, 455u, 10, 14, [](const FVector& V)
			{
				FVector R = V;
				R.Y -= V.X * V.X * 0.006f * (V.X > 0 ? 1.f : 0.3f); // 뒤로 휜 노 모양
				return R;
			});
			Put(TEXT("Turtle_Flipper"), Save(TEXT("SM_Turtle_Flipper"), B, { TSkin }));
		}
		// ---- 갈매기
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(15.f, 6.f, 6.f), 0.02f, 461u, 12, 16, [](const FVector& V)
			{
				FVector R = V;
				const float Back = FMath::Clamp(-V.X / 15.f, 0.f, 1.f);
				R.Y *= 1.f - Back * 0.45f; R.Z *= 1.f - Back * 0.5f;                            // 꼬리 쪽으로 가늘게
				return R;
			});
			Put(TEXT("Gull_Body"), Save(TEXT("SM_Gull_Body"), B, { White }));
		}
		{
			FMB B(2);
			Blob(B, 0, FVector::ZeroVector, FVector(4.6f, 3.7f, 4.f), 0.f, 462u, 10, 12);
			for (int32 s = -1; s <= 1; s += 2) Blob(B, 1, FVector(2.6f, s * 2.9f, 1.f), FVector(0.6f, 0.5f, 0.6f), 0.f, 463u, 6, 8);
			Put(TEXT("Gull_Head"), Save(TEXT("SM_Gull_Head"), B, { White, P.Dark }));
		}
		{
			FMB B(1);
			Tube(B, 0, Line(FVector(0, 0, -3.f), FVector(0, 0, 4.f), 4), [](float T) { return FMath::Lerp(1.1f, 0.3f, T); }, 6, 5.f);
			Put(TEXT("Gull_Beak"), Save(TEXT("SM_Gull_Beak"), B, { Beak }));
		}
		{
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(10.f, 6.f, 1.f), 0.f, 464u, 8, 10, [](const FVector& V) { FVector R = V; if (V.X < 0) R.Y *= 1.f - V.X / 20.f; return R; });
			Put(TEXT("Gull_Tail"), Save(TEXT("SM_Gull_Tail"), B, { Grey }));
		}
		{   // 날개: 가운데가 원점, 양 끝이 뒤로 젖혀진 좁고 긴 날개 (좌우 공용)
			FMB B(1);
			Blob(B, 0, FVector::ZeroVector, FVector(7.f, 22.f, 1.2f), 0.f, 465u, 8, 18, [](const FVector& V)
			{
				FVector R = V;
				R.X -= FMath::Abs(V.Y) * 0.35f;
				R.X *= 1.f - FMath::Abs(V.Y) / 22.f * 0.5f;
				return R;
			});
			Put(TEXT("Gull_Wing"), Save(TEXT("SM_Gull_Wing"), B, { Grey }));
		}
	}

	// ================================================================ 구덩이
	UStaticMesh* DigHole(const FPartMats& P)
	{
		// 지름 약 150cm: 가운데 움푹 꺼진 구덩이 + 파낸 흙이 쌓인 둔덕
		FMB B(1);
		const int32 Rr = 14, Sides = 28;
		auto H = [](float R, float A) { const float N = FMath::PerlinNoise2D(FVector2D(FMath::Cos(A) * 2.f + R * 0.03f, FMath::Sin(A) * 2.f)) * 4.f; return R < 38.f ? -22.f * (1.f - FMath::Square(R / 38.f)) + N * 0.3f : 12.f * FMath::Sin(PI * FMath::Clamp((R - 38.f) / 38.f, 0.f, 1.f)) + N; };
		TArray<int32> Id; Id.SetNum((Rr + 1) * (Sides + 1));
		for (int32 r = 0; r <= Rr; ++r)
			for (int32 s = 0; s <= Sides; ++s)
			{
				const float R = r / (float)Rr * 76.f, A = 2.f * PI * (s % Sides) / Sides;
				const FVector Pp(FMath::Cos(A) * R, FMath::Sin(A) * R, H(R, A));
				const float E = 1.5f;
				const float Hx = H(R + E, A) - H(FMath::Max(R - E, 0.f), A);
				const FVector N = FVector(-FMath::Cos(A) * Hx / (2 * E), -FMath::Sin(A) * Hx / (2 * E), 1.f).GetSafeNormal();
				Id[r * (Sides + 1) + s] = B.V(Pp, N, FVector2D(Pp.X / 60.f, Pp.Y / 60.f));
			}
		for (int32 r = 0; r < Rr; ++r)
			for (int32 s = 0; s < Sides; ++s)
				B.Quad(0, Id[r * (Sides + 1) + s], Id[(r + 1) * (Sides + 1) + s], Id[(r + 1) * (Sides + 1) + s + 1], Id[r * (Sides + 1) + s + 1]);
		return Save(TEXT("SM_DigHole"), B, { P.Dirt });
	}
}

void AdriftGen::BuildParts(const FGenTextures& GT, const FGenMaterials& G, TMap<FName, FString>& OutMeshes, TMap<FName, FString>& OutMats)
{
	const double T0 = FPlatformTime::Seconds();
	FPartTex T;
	BuildPartTextures(T);

	FPartMats P;
	P.Fur    = PartMat(TEXT("M_Fur"), T.FurD, T.FurN, 0.85f, 3.f);
	P.Shell  = PartMat(TEXT("M_Shell"), T.ShellD, T.ShellN, 0.42f, 2.f);
	P.Skin   = PartMat(TEXT("M_Skin"), T.SkinD, T.SkinN, 0.62f, 1.5f);
	P.Cloth  = PartMat(TEXT("M_Cloth"), T.ClothD, T.ClothN, 0.95f, 2.f);
	P.Dirt   = PartMat(TEXT("M_Dirt"), T.DirtD, T.DirtN, 0.97f, 1.f);
	P.Bone   = PartMat(TEXT("M_Bone"), T.BoneD, nullptr, 0.55f, 1.f);
	P.Iron   = PartMat(TEXT("M_Iron"), nullptr, T.MetalN, 0.38f, 2.f, FLinearColor(0.42f, 0.42f, 0.43f), 1.f);
	P.Copper = PartMat(TEXT("M_Copper"), nullptr, T.MetalN, 0.33f, 2.f, FLinearColor(0.78f, 0.42f, 0.25f), 1.f);
	P.Dark   = PartMat(TEXT("M_DarkGloss"), nullptr, nullptr, 0.25f, 1.f, FLinearColor(0.015f, 0.014f, 0.013f));
	P.OreCopper = PartMat(TEXT("M_Ore_Copper"), T.OreCopperD, GT.RockN, 0.85f, 1.f, FLinearColor::White, 0.f, true);
	P.OreIron   = PartMat(TEXT("M_Ore_Iron"), T.OreIronD, GT.RockN, 0.85f, 1.f, FLinearColor::White, 0.f, true);
	P.OreCoal   = PartMat(TEXT("M_Ore_Coal"), T.OreCoalD, GT.RockN, 0.6f, 1.f, FLinearColor::White, 0.f, true);
	OutMats.Add(TEXT("Ore_Copper"), P.OreCopper->GetPathName());
	OutMats.Add(TEXT("Ore_Iron"), P.OreIron->GetPathName());
	OutMats.Add(TEXT("Ore_Coal"), P.OreCoal->GetPathName());
	if (UMaterial* Flesh = FleshMat(TEXT("M_HollowFlesh"), T.SkinD, T.SkinN, T.ClothD)) OutMats.Add(TEXT("HollowFlesh"), Flesh->GetPathName());

	BuildTools(G, P, OutMeshes);
	BuildCreatures(P, OutMeshes);
	BuildWildlife(P, OutMeshes);
	if (UStaticMesh* H = DigHole(P)) OutMeshes.Add(TEXT("DigHole"), H->GetPathName());
	UE_LOG(LogAdriftGen, Display, TEXT("부품 생성 %.1f초 (메시 %d)"), FPlatformTime::Seconds() - T0, OutMeshes.Num());
}
