// 생성기 공용: 이음새 없이 반복되는(tileable) 노이즈, 에셋 저장
#pragma once

#include "CoreMinimal.h"

class UTexture2D;
class UPackage;

DECLARE_LOG_CATEGORY_EXTERN(LogAdriftGen, Log, All);

namespace AdriftGen
{
	// ---------------------------------------------------------------- 노이즈
	inline uint32 Hash(int32 X, int32 Y, uint32 Seed)
	{
		uint32 H = Seed * 2654435761u ^ (uint32)X * 374761393u ^ (uint32)Y * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return H ^ (H >> 16);
	}
	inline float Rand01(int32 X, int32 Y, uint32 Seed) { return (Hash(X, Y, Seed) & 0xFFFFFF) / 16777215.f; }
	inline int32 Wrap(int32 I, int32 P) { return ((I % P) + P) % P; }

	/** 주기 P(격자 칸) 로 반복되는 그래디언트 노이즈, 대략 [-1,1] */
	inline float GNoise(float X, float Y, int32 P, uint32 Seed)
	{
		const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y);
		const float Fx = X - X0, Fy = Y - Y0;
		auto G = [&](int32 Ix, int32 Iy, float Dx, float Dy)
		{
			const float A = Rand01(Wrap(Ix, P), Wrap(Iy, P), Seed) * 6.2831853f;
			return FMath::Cos(A) * Dx + FMath::Sin(A) * Dy;
		};
		const float U = Fx * Fx * Fx * (Fx * (Fx * 6.f - 15.f) + 10.f);
		const float V = Fy * Fy * Fy * (Fy * (Fy * 6.f - 15.f) + 10.f);
		const float A = FMath::Lerp(G(X0, Y0, Fx, Fy), G(X0 + 1, Y0, Fx - 1.f, Fy), U);
		const float B = FMath::Lerp(G(X0, Y0 + 1, Fx, Fy - 1.f), G(X0 + 1, Y0 + 1, Fx - 1.f, Fy - 1.f), U);
		return FMath::Lerp(A, B, V) * 1.414f;
	}

	/** U,V ∈ [0,1) 텍스처 좌표. 기본 주기 BaseP 칸부터 옥타브마다 2배. 결과 대략 [-1,1] */
	inline float Fbm(float U, float V, int32 BaseP, int32 Oct, uint32 Seed, float Gain = 0.5f)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f;
		int32 P = BaseP;
		for (int32 i = 0; i < Oct; ++i)
		{
			Sum += Amp * GNoise(U * P, V * P, P, Seed + i * 101u);
			Norm += Amp; Amp *= Gain; P *= 2;
		}
		return Sum / Norm;
	}

	/** 주기 있는 보로노이: F1, F2 (칸 단위 거리), Id = 가장 가까운 점의 난수 */
	inline void Worley(float U, float V, int32 P, uint32 Seed, float& F1, float& F2, float& Id)
	{
		const float X = U * P, Y = V * P;
		const int32 Cx = FMath::FloorToInt(X), Cy = FMath::FloorToInt(Y);
		F1 = F2 = 9.f; Id = 0.f;
		for (int32 j = -1; j <= 1; ++j)
		{
			for (int32 i = -1; i <= 1; ++i)
			{
				const int32 Ix = Wrap(Cx + i, P), Iy = Wrap(Cy + j, P);
				const float Px = Cx + i + Rand01(Ix, Iy, Seed), Py = Cy + j + Rand01(Ix, Iy, Seed + 7u);
				const float D = FMath::Sqrt((Px - X) * (Px - X) + (Py - Y) * (Py - Y));
				if (D < F1) { F2 = F1; F1 = D; Id = Rand01(Ix, Iy, Seed + 13u); }
				else if (D < F2) { F2 = D; }
			}
		}
	}

	inline float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
	inline FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float T) { return FMath::Lerp(A, B, FMath::Clamp(T, 0.f, 1.f)); }
	/** sRGB 로 생각한 색 → 저장용 FColor */
	inline FColor ToColor(const FLinearColor& C, float Alpha = 1.f)
	{
		return FColor(
			(uint8)FMath::Clamp(FMath::RoundToInt(C.R * 255.f), 0, 255),
			(uint8)FMath::Clamp(FMath::RoundToInt(C.G * 255.f), 0, 255),
			(uint8)FMath::Clamp(FMath::RoundToInt(C.B * 255.f), 0, 255),
			(uint8)FMath::Clamp(FMath::RoundToInt(Alpha * 255.f), 0, 255));
	}

	// ---------------------------------------------------------------- 저장
	enum class ETexKind { Color, ColorAlpha, Normal, Linear };

	/** 패키지 생성 (이미 있으면 같은 이름 에셋을 지우고 다시 만듦) */
	UPackage* NewPackage(const FString& LongName);
	bool SaveAsset(UObject* Asset);

	/** 픽셀 배열(BGRA8, sRGB 값) → 텍스처 에셋 */
	UTexture2D* MakeTexture(const FString& Name, int32 W, int32 H, const TArray<FColor>& Pixels, ETexKind Kind);

	/** 높이맵 → 탄젠트 공간 노멀맵 픽셀 (주기 경계 처리) */
	void HeightToNormal(const TArray<float>& Height, int32 W, int32 H, float Strength, TArray<FColor>& Out);

	/** Fn(u,v,x,y) 를 병렬로 돌려 픽셀 채우기 */
	void Fill(int32 W, int32 H, TArray<FColor>& Out, TFunctionRef<FColor(float U, float V, int32 X, int32 Y)> Fn);
	void FillF(int32 W, int32 H, TArray<float>& Out, TFunctionRef<float(float U, float V, int32 X, int32 Y)> Fn);
}
