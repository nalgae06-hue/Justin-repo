// 절차적 머티리얼: 지형(높이·경사로 모래/풀/바위 혼합), 바다(Single Layer Water), 바위(트라이플래너), 줄기·잎(바람 흔들림), 목재·이엉
#include "GenInternal.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Engine/Texture2D.h"

using namespace AdriftGen;

namespace
{
	// BC5 노멀맵 언팩 (Custom 노드 안에서 텍스처를 직접 샘플할 때)
	const TCHAR* UnpackDefine = TEXT("#define UNPK(t) float3((t).xy * 2.0 - 1.0, sqrt(saturate(1.0 - dot((t).xy * 2.0 - 1.0, (t).xy * 2.0 - 1.0))))\n");

	template <class T>
	T* Add(UMaterial* M)
	{
		return Cast<T>(UMaterialEditingLibrary::CreateMaterialExpression(M, T::StaticClass()));
	}

	UMaterialExpression* TexObj(UMaterial* M, UTexture2D* T)
	{
		auto* E = Add<UMaterialExpressionTextureObject>(M);
		E->Texture = T;
		E->SamplerType = T->CompressionSettings == TC_Normalmap ? SAMPLERTYPE_Normal
			: T->CompressionSettings == TC_Masks ? SAMPLERTYPE_Masks
			: SAMPLERTYPE_Color;
		return E;
	}

	UMaterialExpression* Const(UMaterial* M, float V)
	{
		auto* E = Add<UMaterialExpressionConstant>(M); E->R = V; return E;
	}

	UMaterialExpression* Const3(UMaterial* M, const FLinearColor& C)
	{
		auto* E = Add<UMaterialExpressionConstant3Vector>(M); E->Constant = C; return E;
	}

	UMaterialExpression* WorldPos(UMaterial* M)
	{
		auto* E = Add<UMaterialExpressionWorldPosition>(M);
		E->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets; // WPO(바람) 영향 없이
		return E;
	}

	struct FIn { const TCHAR* Name; UMaterialExpression* Expr; };
	struct FOut { const TCHAR* Name; ECustomMaterialOutputType Type; };

	UMaterialExpressionCustom* Custom(UMaterial* M, const FString& Code, ECustomMaterialOutputType Ret, std::initializer_list<FIn> Ins, std::initializer_list<FOut> Extra = {})
	{
		auto* C = Add<UMaterialExpressionCustom>(M);
		C->Code = Code;
		C->OutputType = Ret;
		C->Inputs.Reset();
		for (const FIn& In : Ins)
		{
			FCustomInput CI;
			CI.InputName = In.Name;
			CI.Input.Expression = In.Expr;
			C->Inputs.Add(CI);
		}
		for (const FOut& O : Extra)
		{
			FCustomOutput CO;
			CO.OutputName = O.Name;
			CO.OutputType = O.Type;
			C->AdditionalOutputs.Add(CO);
		}
		C->RebuildOutputs();
		return C;
	}

	UMaterial* NewMaterial(const FString& Name)
	{
		UPackage* Pkg = NewPackage(TEXT("/Game/Generated/Materials/") + Name);
		return NewObject<UMaterial>(Pkg, *Name, RF_Public | RF_Standalone | RF_Transactional);
	}

	UMaterial* Finish(UMaterial* M)
	{
		M->PreEditChange(nullptr);
		M->PostEditChange();
		const TArray<FString> Errors = UMaterialEditingLibrary::RecompileMaterial(M);
		for (const FString& E : Errors) UE_LOG(LogAdriftGen, Error, TEXT("%s: %s"), *M->GetName(), *E);
		SaveAsset(M);
		return M;
	}

	// ------------------------------------------------------------------ 지형
	UMaterial* Ground(const FGenTextures& T)
	{
		UMaterial* M = NewMaterial(TEXT("M_Ground"));
		M->bTangentSpaceNormal = false; // 월드 공간 노멀 출력 (경사면 트라이플래너)
		const FString Code = FString(UnpackDefine) + TEXT(R"(
float3 P = WP * 0.01;
float3 N = normalize(VN);
float var  = Texture2DSample(Mac, MacSampler, P.xy / 170.0).r * 0.6 + Texture2DSample(Mac, MacSampler, P.xy / 31.0).g * 0.4;
float var2 = Texture2DSample(Mac, MacSampler, P.xy / 9.0).b;

float2 su = P.xy / 2.2;
float3 sC = Texture2DSample(SandD, SandDSampler, su).rgb;
float3 sN = UNPK(Texture2DSample(SandN, SandNSampler, su));
float2 gu = P.xy / 2.8;
float3 gC = Texture2DSample(GrassD, GrassDSampler, gu).rgb;
float3 gC2 = Texture2DSample(GrassD, GrassDSampler, float2(-gu.y, gu.x) * 0.37 + 0.31).rgb;
float3 gN = UNPK(Texture2DSample(GrassN, GrassNSampler, gu));
gC = lerp(gC, gC2, saturate(var2 * 1.6 - 0.3));
gC *= lerp(0.7, 1.25, var);
sC *= lerp(0.88, 1.08, var);

float3 bw = pow(abs(N), 6.0); bw /= (bw.x + bw.y + bw.z);
float3 rC = Texture2DSample(RockD, RockDSampler, P.yz / 6.0).rgb * bw.x
          + Texture2DSample(RockD, RockDSampler, P.xz / 6.0).rgb * bw.y
          + Texture2DSample(RockD, RockDSampler, P.xy / 6.0).rgb * bw.z;
float3 nx = UNPK(Texture2DSample(RockN, RockNSampler, P.yz / 6.0));
float3 ny = UNPK(Texture2DSample(RockN, RockNSampler, P.xz / 6.0));
float3 nz = UNPK(Texture2DSample(RockN, RockNSampler, P.xy / 6.0));
float3 rN = normalize(N + float3(0, nx.x, nx.y) * bw.x + float3(ny.x, 0, ny.y) * bw.y + float3(nz.x, nz.y, 0) * bw.z);
rC *= lerp(0.8, 1.15, var2);

float h = P.z + (var - 0.5) * 2.5;
float sandW = 1.0 - smoothstep(2.3, 3.6, h);
float slope = 1.0 - N.z;
float rockW = saturate(smoothstep(0.24, 0.42, slope + (var2 - 0.5) * 0.12) + smoothstep(52.0, 64.0, P.z + var * 12.0));

float3 col = lerp(gC, sC, sandW);
float3 nrm = normalize(lerp(normalize(N + float3(gN.xy, 0)), normalize(N + float3(sN.xy, 0) * 0.8), sandW));
float rough = lerp(0.93, 0.9, sandW);

float wet = (1.0 - smoothstep(-0.1, 0.9, P.z + (var2 - 0.5) * 0.5)) * sandW;
col *= lerp(1.0, 0.5, wet);
rough = lerp(rough, 0.22, wet);
nrm = normalize(lerp(nrm, N, wet * 0.6));
float under = 1.0 - smoothstep(-3.0, -0.3, P.z);
col = lerp(col, col * float3(0.72, 0.85, 0.8), under);

col = lerp(col, rC, rockW);
nrm = normalize(lerp(nrm, rN, rockW));
rough = lerp(rough, 0.8, rockW);
Nrm = nrm;
Rough = rough;
return col;
)");
		auto* C = Custom(M, Code, CMOT_Float3, {
			{ TEXT("WP"), WorldPos(M) }, { TEXT("VN"), Add<UMaterialExpressionVertexNormalWS>(M) },
			{ TEXT("Mac"), TexObj(M, T.Macro) },
			{ TEXT("SandD"), TexObj(M, T.SandD) }, { TEXT("SandN"), TexObj(M, T.SandN) },
			{ TEXT("GrassD"), TexObj(M, T.GrassD) }, { TEXT("GrassN"), TexObj(M, T.GrassN) },
			{ TEXT("RockD"), TexObj(M, T.RockD) }, { TEXT("RockN"), TexObj(M, T.RockN) } },
			{ { TEXT("Nrm"), CMOT_Float3 }, { TEXT("Rough"), CMOT_Float1 } });
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT(""), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT("Nrm"), MP_Normal);
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT("Rough"), MP_Roughness);
		return Finish(M);
	}

	// ------------------------------------------------------------------ 바위 메시 (월드 트라이플래너 + 윗면 이끼)
	UMaterial* Rock(const FGenTextures& T)
	{
		UMaterial* M = NewMaterial(TEXT("M_Rock"));
		M->bTangentSpaceNormal = false;
		const FString Code = FString(UnpackDefine) + TEXT(R"(
float3 P = WP * 0.01;
float3 N = normalize(VN);
float3 bw = pow(abs(N), 4.0); bw /= (bw.x + bw.y + bw.z);
float s = 1.0 / 2.5;
float3 rC = Texture2DSample(RockD, RockDSampler, P.yz * s).rgb * bw.x
          + Texture2DSample(RockD, RockDSampler, P.xz * s).rgb * bw.y
          + Texture2DSample(RockD, RockDSampler, P.xy * s).rgb * bw.z;
float3 nx = UNPK(Texture2DSample(RockN, RockNSampler, P.yz * s));
float3 ny = UNPK(Texture2DSample(RockN, RockNSampler, P.xz * s));
float3 nz = UNPK(Texture2DSample(RockN, RockNSampler, P.xy * s));
float3 nrm = normalize(N + (float3(0, nx.x, nx.y) * bw.x + float3(ny.x, 0, ny.y) * bw.y + float3(nz.x, nz.y, 0) * bw.z) * 1.3);
float var = Texture2DSample(Mac, MacSampler, P.xy / 7.0).g;
rC *= lerp(0.75, 1.2, var);
float moss = smoothstep(0.55, 0.85, N.z + (var - 0.5) * 0.5) * (1.0 - VC.g);
float3 mossC = Texture2DSample(GrassD, GrassDSampler, P.xy / 1.5).rgb * float3(0.75, 0.95, 0.6);
float3 col = lerp(rC, mossC, moss * 0.85);
Nrm = normalize(lerp(nrm, N, moss * 0.4));
Rough = lerp(0.78, 0.95, moss);
return col;
)");
		auto* C = Custom(M, Code, CMOT_Float3, {
			{ TEXT("WP"), WorldPos(M) }, { TEXT("VN"), Add<UMaterialExpressionVertexNormalWS>(M) },
			{ TEXT("Mac"), TexObj(M, T.Macro) }, { TEXT("GrassD"), TexObj(M, T.GrassD) },
			{ TEXT("RockD"), TexObj(M, T.RockD) }, { TEXT("RockN"), TexObj(M, T.RockN) },
			{ TEXT("VC"), Add<UMaterialExpressionVertexColor>(M) } },
			{ { TEXT("Nrm"), CMOT_Float3 }, { TEXT("Rough"), CMOT_Float1 } });
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT(""), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT("Nrm"), MP_Normal);
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT("Rough"), MP_Roughness);
		return Finish(M);
	}

	// ------------------------------------------------------------------ 단순 텍스처 (줄기·목재·이엉·코코넛)
	UMaterial* Simple(const FString& Name, UTexture2D* D, UTexture2D* N, float Rough, float UTile, float VTile, const FLinearColor& Tint = FLinearColor::White)
	{
		UMaterial* M = NewMaterial(Name);
		auto* UV = Add<UMaterialExpressionTextureCoordinate>(M);
		UV->UTiling = UTile; UV->VTiling = VTile;

		auto* SD = Add<UMaterialExpressionTextureSample>(M);
		SD->Texture = D; SD->SamplerType = SAMPLERTYPE_Color;
		SD->Coordinates.Expression = UV;
		UMaterialExpression* Base = SD;
		if (!Tint.Equals(FLinearColor::White))
		{
			auto* Mul = Add<UMaterialExpressionMultiply>(M);
			Mul->A.Expression = SD; Mul->B.Expression = Const3(M, Tint);
			Base = Mul;
		}
		UMaterialEditingLibrary::ConnectMaterialProperty(Base, TEXT(""), MP_BaseColor);
		if (N)
		{
			auto* SN = Add<UMaterialExpressionTextureSample>(M);
			SN->Texture = N; SN->SamplerType = SAMPLERTYPE_Normal;
			SN->Coordinates.Expression = UV;
			UMaterialEditingLibrary::ConnectMaterialProperty(SN, TEXT(""), MP_Normal);
		}
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(M, Rough), TEXT(""), MP_Roughness);
		return Finish(M);
	}

	// ------------------------------------------------------------------ 잎 (양면 식생 셰이딩 + 바람)
	UMaterial* Foliage(const FString& Name, UTexture2D* D, float WindAmp)
	{
		UMaterial* M = NewMaterial(Name);
		M->BlendMode = BLEND_Masked;
		M->TwoSided = true;
		M->OpacityMaskClipValue = 0.4f;
		M->SetShadingModel(MSM_TwoSidedFoliage);

		auto* SD = Add<UMaterialExpressionTextureSample>(M);
		SD->Texture = D; SD->SamplerType = SAMPLERTYPE_Color;
		SD->Coordinates.Expression = Add<UMaterialExpressionTextureCoordinate>(M);
		UMaterialEditingLibrary::ConnectMaterialProperty(SD, TEXT("RGB"), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(SD, TEXT("A"), MP_OpacityMask);

		// 투과광: 잎 색을 밝고 노랗게
		auto* Sub = Add<UMaterialExpressionMultiply>(M);
		Sub->A.Expression = SD; Sub->A.OutputIndex = 0;
		Sub->B.Expression = Const3(M, FLinearColor(0.9f, 1.1f, 0.45f));
		UMaterialEditingLibrary::ConnectMaterialProperty(Sub, TEXT(""), MP_SubsurfaceColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(M, 0.55f), TEXT(""), MP_Roughness);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(M, 0.3f), TEXT(""), MP_Specular);

		// 바람: 정점 색 R = 흔들림 정도 (메시 생성 시 끝으로 갈수록 큼)
		const FString Wind = FString::Printf(TEXT(R"(
float w = VC.r;
float ph = dot(OP.xy, float2(0.0013, 0.0017));
float g = sin(T * 0.37 + ph) * 0.5 + 0.5;
float s = sin(T * 1.3 + ph + WP.x * 0.002) * 0.6 + sin(T * 2.9 + ph * 1.7 + WP.y * 0.004) * 0.3 + sin(T * 7.1 + WP.x * 0.03 + WP.y * 0.02) * 0.12;
s *= 0.55 + g * 0.6;
return float3(s * w * %.2f, s * w * %.2f, -abs(s) * w * %.2f);
)"), WindAmp, WindAmp * 0.6f, WindAmp * 0.35f);
		auto* Time = Add<UMaterialExpressionTime>(M);
		auto* W = Custom(M, Wind, CMOT_Float3, {
			{ TEXT("VC"), Add<UMaterialExpressionVertexColor>(M) }, { TEXT("T"), Time },
			{ TEXT("OP"), Add<UMaterialExpressionObjectPositionWS>(M) }, { TEXT("WP"), WorldPos(M) } });
		UMaterialEditingLibrary::ConnectMaterialProperty(W, TEXT(""), MP_WorldPositionOffset);
		return Finish(M);
	}

	// ------------------------------------------------------------------ 바다
	UMaterial* Ocean(const FGenTextures& T)
	{
		UMaterial* M = NewMaterial(TEXT("M_Ocean"));
		M->SetShadingModel(MSM_SingleLayerWater);
		const FString Code = FString(UnpackDefine) + TEXT(R"(
float2 p = WP.xy * 0.01;
float d = length(WP - CP) * 0.01;
float2 r1 = float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8);
float2 r2 = float2(p.x * 0.28 + p.y * 0.96, -p.x * 0.96 + p.y * 0.28);
float3 n1 = UNPK(Texture2DSample(Wv, WvSampler, r1 / 17.3 + float2(0.011, 0.005) * T));
float3 n2 = UNPK(Texture2DSample(Wv, WvSampler, r2 / 53.7 + float2(-0.004, 0.008) * T));
float3 n3 = UNPK(Texture2DSample(Wv, WvSampler, p / 4.1 + float2(0.027, -0.019) * T));
float3 n4 = UNPK(Texture2DSample(Wv, WvSampler, r1 / 211.0 + float2(0.002, 0.001) * T));
float2 xy = n1.xy * 0.45 + n2.xy * 0.5 + n4.xy * 0.6 + n3.xy * 0.25 * saturate(1.0 - d / 60.0);
xy *= lerp(0.8, 0.25, saturate(d / 400.0));
return normalize(float3(xy, 1.0));
)");
		auto* C = Custom(M, Code, CMOT_Float3, {
			{ TEXT("WP"), WorldPos(M) }, { TEXT("CP"), Add<UMaterialExpressionCameraPositionWS>(M) },
			{ TEXT("T"), Add<UMaterialExpressionTime>(M) }, { TEXT("Wv"), TexObj(M, T.WavesN) } });
		UMaterialEditingLibrary::ConnectMaterialProperty(C, TEXT(""), MP_Normal);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(M, 0.03f), TEXT(""), MP_Roughness);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const3(M, FLinearColor(0.f, 0.f, 0.f)), TEXT(""), MP_BaseColor);

		// 물빛: 산란(청록) / 흡수(붉은빛을 빨리 잃음) — 열대 바다
		auto* Out = Add<UMaterialExpressionSingleLayerWaterMaterialOutput>(M);
		Out->ScatteringCoefficients.Expression = Const3(M, FLinearColor(0.004f, 0.018f, 0.02f));
		Out->AbsorptionCoefficients.Expression = Const3(M, FLinearColor(0.12f, 0.022f, 0.012f));
		Out->PhaseG.Expression = Const(M, 0.15f);
		return Finish(M);
	}
}

void AdriftGen::BuildMaterials(const FGenTextures& T, FGenMaterials& M)
{
	const double T0 = FPlatformTime::Seconds();
	M.Ground   = Ground(T);
	M.Rock     = Rock(T);
	M.Ocean    = Ocean(T);
	M.PalmBark = Simple(TEXT("M_PalmBark"), T.PalmBarkD, T.PalmBarkN, 0.88f, 2.f, 1.f);
	M.Bark     = Simple(TEXT("M_Bark"), T.BarkD, T.BarkN, 0.9f, 2.f, 1.f);
	M.Wood     = Simple(TEXT("M_Wood"), T.WoodD, T.WoodN, 0.82f, 1.f, 1.f);
	M.Thatch   = Simple(TEXT("M_Thatch"), T.ThatchD, T.ThatchN, 0.9f, 1.f, 1.f);
	M.Coconut  = Simple(TEXT("M_Coconut"), T.PalmBarkD, T.PalmBarkN, 0.7f, 3.f, 2.f, FLinearColor(0.55f, 0.42f, 0.26f));
	M.Frond    = Foliage(TEXT("M_Frond"), T.FrondD, 14.f);
	M.Leaves   = Foliage(TEXT("M_Leaves"), T.LeavesD, 9.f);
	UE_LOG(LogAdriftGen, Display, TEXT("머티리얼 생성 %.1f초"), FPlatformTime::Seconds() - T0);
}
