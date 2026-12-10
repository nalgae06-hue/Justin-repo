// 절차적 텍스처: 모래 · 풀밭 · 바위 · 야자 줄기 · 나무 껍질 · 야자잎 · 활엽 잎 · 목재 · 이엉 · 파도 노멀 · 매크로 노이즈
#include "GenInternal.h"
#include "Engine/Texture2D.h"

using namespace AdriftGen;

namespace
{
	inline float Lum(const FLinearColor& C) { return C.R * 0.3f + C.G * 0.59f + C.B * 0.11f; }

	void Sand(FGenTextures& T)
	{
		const int32 S = 1024;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [](float U, float V, int32 X, int32 Y)
		{
			const float Warp = Fbm(U, V, 4, 3, 11u);
			// 바람 물결: 정수 파수 → 이음새 없음
			const float Rip = FMath::Sin(2.f * PI * (7.f * U + 3.f * V + 0.9f * Warp));
			const float RipAmp = 0.5f + 0.5f * Fbm(U, V, 3, 2, 12u);
			const float Fine = Fbm(U, V, 64, 3, 13u);
			const float Grain = Rand01(X, Y, 14u);
			return Rip * 0.35f * RipAmp + Fine * 0.25f + Grain * 0.18f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float Low = Fbm(U, V, 4, 4, 15u);
			const float Mid = Fbm(U, V, 24, 3, 16u);
			FLinearColor C = Mix(FLinearColor(0.70f, 0.60f, 0.45f), FLinearColor(0.80f, 0.71f, 0.56f), 0.5f + Low * 0.8f);
			C = Mix(C, FLinearColor(0.62f, 0.54f, 0.42f), FMath::Max(0.f, Mid) * 0.6f);
			const float H = Hgt[Y * S + X];
			C *= 0.88f + H * 0.25f;
			const float R = Rand01(X, Y, 17u);
			if (R > 0.988f) C = Mix(C, FLinearColor(0.25f, 0.22f, 0.19f), 0.8f);       // 검은 모래알
			else if (R < 0.006f) C = Mix(C, FLinearColor(0.96f, 0.94f, 0.9f), 0.85f);   // 조개 부스러기
			else if (R < 0.02f) C = Mix(C, FLinearColor(0.72f, 0.45f, 0.32f), 0.4f);    // 붉은 알갱이
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 3.f, N);
		T.SandD = MakeTexture(TEXT("T_Sand_D"), S, S, D, ETexKind::Color);
		T.SandN = MakeTexture(TEXT("T_Sand_N"), S, S, N, ETexKind::Normal);
	}

	void Grass(FGenTextures& T)
	{
		const int32 S = 1024;
		TArray<float> Hgt;
		TArray<float> Dirt;
		FillF(S, S, Dirt, [](float U, float V, int32, int32) { return Smooth(0.15f, 0.45f, Fbm(U, V, 3, 4, 21u) + 0.25f * Fbm(U, V, 16, 2, 22u)); });
		FillF(S, S, Hgt, [&](float U, float V, int32 X, int32 Y)
		{
			// 풀 다발: 보로노이 셀마다 솟은 덩어리 + 가는 잎 결
			float F1, F2, Id; Worley(U, V, 48, 23u, F1, F2, Id);
			const float Clump = FMath::Max(0.f, 1.f - F1 * 1.4f);
			const float Blades = Fbm(U * 1.f, V * 1.f, 128, 2, 24u);
			const float Dn = Dirt[Y * S + X];
			return (Clump * 0.7f + Blades * 0.35f) * (1.f - Dn * 0.8f) + Fbm(U, V, 32, 3, 25u) * 0.2f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			float F1, F2, Id; Worley(U, V, 48, 23u, F1, F2, Id);
			const float H = Hgt[Y * S + X];
			FLinearColor G = Mix(FLinearColor(0.16f, 0.25f, 0.07f), FLinearColor(0.33f, 0.38f, 0.12f), Id);
			G = Mix(G, FLinearColor(0.42f, 0.40f, 0.18f), Smooth(0.6f, 1.f, Fbm(U, V, 6, 3, 26u) + 0.5f) * 0.5f); // 마른 풀
			G *= 0.6f + H * 0.6f;
			FLinearColor Soil = Mix(FLinearColor(0.24f, 0.18f, 0.12f), FLinearColor(0.36f, 0.28f, 0.19f), 0.5f + Fbm(U, V, 20, 3, 27u));
			// 낙엽
			float L1, L2, LId; Worley(U, V, 90, 28u, L1, L2, LId);
			if (L1 < 0.22f && LId > 0.55f) Soil = Mix(FLinearColor(0.33f, 0.2f, 0.09f), FLinearColor(0.45f, 0.34f, 0.15f), LId);
			const float Dn = Dirt[Y * S + X];
			return ToColor(Mix(G, Soil, Dn * (1.f - Smooth(0.6f, 1.f, F1 < 0.3f ? 1.f : 0.f))));
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 4.f, N);
		T.GrassD = MakeTexture(TEXT("T_Grass_D"), S, S, D, ETexKind::Color);
		T.GrassN = MakeTexture(TEXT("T_Grass_N"), S, S, N, ETexKind::Normal);
	}

	void Rock(FGenTextures& T)
	{
		const int32 S = 1024;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [](float U, float V, int32, int32)
		{
			// 결이 있는 화산암: 비틀린 층리 + 굵은 기복 + 가는 균열
			const float Wu = U + Fbm(U, V, 2, 3, 36u) * 0.15f, Wv = V + Fbm(U, V, 2, 3, 37u) * 0.15f;
			const float Ridge = 1.f - FMath::Abs(Fbm(Wu, Wv, 3, 6, 33u, 0.55f));
			const float Strata = FMath::Sin(2.f * PI * (Wv * 9.f + Fbm(U, V, 4, 3, 38u) * 0.8f)) * 0.5f + 0.5f;
			float F1, F2, Id; Worley(Wu, Wv, 5, 31u, F1, F2, Id);
			const float Crack = 1.f - Smooth(0.f, 0.035f, F2 - F1);
			return Ridge * 0.65f + Strata * 0.18f + Fbm(U, V, 48, 3, 39u) * 0.12f - Crack * 0.12f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float H = Hgt[Y * S + X];
			const float Id = 0.5f + 0.5f * Fbm(U, V, 3, 4, 30u);
			FLinearColor C = Mix(FLinearColor(0.31f, 0.30f, 0.28f), FLinearColor(0.45f, 0.42f, 0.38f), Id);
			C = Mix(C, FLinearColor(0.42f, 0.33f, 0.24f), Smooth(0.2f, 0.7f, Fbm(U, V, 3, 3, 34u) + 0.4f) * 0.35f); // 산화철 얼룩
			C *= 0.55f + 0.7f * FMath::Clamp(H + 0.4f, 0.f, 1.f);
			const float Spot = Fbm(U, V, 40, 2, 35u);
			if (Spot > 0.45f) C = Mix(C, FLinearColor(0.55f, 0.55f, 0.48f), (Spot - 0.45f) * 3.f); // 지의류
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 6.f, N);
		T.RockD = MakeTexture(TEXT("T_Rock_D"), S, S, D, ETexKind::Color);
		T.RockN = MakeTexture(TEXT("T_Rock_N"), S, S, N, ETexKind::Normal);
	}

	void PalmBark(FGenTextures& T)
	{
		// U = 둘레, V = 길이 방향. 야자 줄기 특유의 고리 자국 + 세로 섬유
		const int32 S = 1024;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [](float U, float V, int32, int32)
		{
			const float Wob = Fbm(U, V, 4, 2, 41u) * 0.06f;
			const float Ring = FMath::Frac(V * 10.f + Wob);
			const float Scar = Smooth(0.f, 0.12f, Ring) * (1.f - Smooth(0.75f, 1.f, Ring));
			const float Fiber = Fbm(U * 1.f, V * 1.f, 64, 2, 42u) * 0.3f + GNoise(U * 96.f, V * 6.f, 96, 43u) * 0.25f;
			return Scar * 0.7f + Fiber;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float H = Hgt[Y * S + X];
			FLinearColor C = Mix(FLinearColor(0.36f, 0.31f, 0.25f), FLinearColor(0.55f, 0.50f, 0.43f), 0.5f + Fbm(U, V, 5, 3, 44u));
			C *= 0.55f + 0.6f * FMath::Clamp(H + 0.2f, 0.f, 1.f);
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 5.f, N);
		T.PalmBarkD = MakeTexture(TEXT("T_PalmBark_D"), S, S, D, ETexKind::Color);
		T.PalmBarkN = MakeTexture(TEXT("T_PalmBark_N"), S, S, N, ETexKind::Normal);
	}

	void Bark(FGenTextures& T)
	{
		// 활엽수 껍질: 세로로 길게 갈라진 틈
		const int32 S = 1024;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [](float U, float V, int32, int32)
		{
			const float Wu = U + Fbm(U, V, 3, 3, 51u) * 0.04f;
			float F1, F2, Id;
			Worley(Wu, V, 10, 52u, F1, F2, Id);
			// V 방향으로 늘이기: 같은 U 열의 셀을 길게
			const float Ridge = FMath::Abs(GNoise(Wu * 14.f, V * 3.f, 14, 53u));
			return (1.f - Ridge) * 0.6f + Fbm(U, V, 32, 3, 54u) * 0.3f + Smooth(0.f, 0.2f, F2 - F1) * 0.2f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float H = Hgt[Y * S + X];
			FLinearColor C = Mix(FLinearColor(0.22f, 0.17f, 0.12f), FLinearColor(0.40f, 0.33f, 0.25f), 0.5f + Fbm(U, V, 6, 3, 55u));
			C *= 0.45f + 0.75f * FMath::Clamp(H, 0.f, 1.f);
			if (Fbm(U, V, 12, 3, 56u) > 0.35f) C = Mix(C, FLinearColor(0.24f, 0.32f, 0.12f), 0.5f); // 이끼
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 7.f, N);
		T.BarkD = MakeTexture(TEXT("T_Bark_D"), S, S, D, ETexKind::Color);
		T.BarkN = MakeTexture(TEXT("T_Bark_N"), S, S, N, ETexKind::Normal);
	}

	void Frond(FGenTextures& T)
	{
		// 야자잎 한 장: U = 가로 (0.5 = 잎줄기), V = 밑동(0) → 끝(1). 비스듬한 작은 잎(우상복엽)
		const int32 W = 512, H = 1024;
		const int32 Count = 34; // 한쪽 작은 잎 수
		TArray<FColor> D;
		Fill(W, H, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float Side = U - 0.5f, A = FMath::Abs(Side);
			const float Rachis = 0.006f + 0.01f * (1.f - V);
			if (A < Rachis && V > 0.f)
			{
				return ToColor(Mix(FLinearColor(0.50f, 0.47f, 0.24f), FLinearColor(0.38f, 0.42f, 0.16f), V));
			}
			// 잎 윤곽: 밑동은 짧고, 가운데가 가장 길고, 끝으로 갈수록 짧아짐
			const float Env = 0.48f * FMath::Pow(FMath::Sin(PI * FMath::Clamp(V * 0.92f + 0.06f, 0.f, 1.f)), 0.7f);
			if (A > Env || V < 0.04f) return FColor(0, 0, 0, 0);
			const float T01 = A / FMath::Max(Env, 0.001f); // 0 = 잎줄기, 1 = 잎 끝
			// 작은 잎은 끝 방향으로 기울어 있음 → V 를 거리만큼 밀어 측정
			const float Vs = (V - A * 0.55f) * Count + (Side < 0 ? 0.5f : 0.f);
			const int32 Idx = FMath::FloorToInt(Vs);
			const float F = FMath::Frac(Vs);
			const float Wd = 0.30f * (1.f - T01 * 0.85f) * (0.85f + 0.3f * Rand01(Idx, Side < 0, 61u));
			const float Dist = FMath::Abs(F - 0.5f);
			if (Dist > Wd) return FColor(0, 0, 0, 0);
			// 일부 작은 잎은 찢어졌거나 짧다
			const float Cut = 0.55f + 0.45f * Rand01(Idx, Side < 0, 62u);
			if (T01 > Cut && Rand01(Idx, Side < 0, 63u) < 0.35f) return FColor(0, 0, 0, 0);
			const float Var = Rand01(Idx, Side < 0, 64u);
			FLinearColor C = Mix(FLinearColor(0.16f, 0.30f, 0.06f), FLinearColor(0.27f, 0.40f, 0.10f), Var);
			C = Mix(C, FLinearColor(0.50f, 0.45f, 0.20f), Smooth(0.75f, 1.f, T01) * (Var > 0.7f ? 0.9f : 0.3f)); // 마른 끝
			C *= 0.85f + 0.3f * (1.f - Dist / Wd);  // 가운데 잎맥 쪽이 밝음
			if (Dist < Wd * 0.12f) C = Mix(C, FLinearColor(0.4f, 0.48f, 0.2f), 0.5f);
			return ToColor(C);
		});
		T.FrondD = MakeTexture(TEXT("T_Frond_D"), W, H, D, ETexKind::ColorAlpha);
	}

	void Leaves(FGenTextures& T)
	{
		// 활엽 잎 덩어리 카드: 무작위 타원형 잎 ~70장
		const int32 S = 1024;
		struct FLeaf { FVector2f C; float Ang, Len, Wid, Tone; };
		TArray<FLeaf> List;
		FRandomStream R(71);
		for (int32 i = 0; i < 70; ++i)
		{
			FVector2f C((float)R.FRandRange(0.12f, 0.88f), (float)R.FRandRange(0.12f, 0.88f));
			List.Add({ C, (float)R.FRandRange(0.f, 6.2831853f), (float)R.FRandRange(0.09f, 0.15f), (float)R.FRandRange(0.035f, 0.055f), (float)R.FRand() });
		}
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32, int32)
		{
			// 뒤에 그린 잎이 위
			for (int32 i = List.Num() - 1; i >= 0; --i)
			{
				const FLeaf& L = List[i];
				const float Dx = U - L.C.X, Dy = V - L.C.Y;
				const float Ca = FMath::Cos(L.Ang), Sa = FMath::Sin(L.Ang);
				const float Ax = (Dx * Ca + Dy * Sa) / L.Len;   // -1..1 잎 길이
				const float Ay = (-Dx * Sa + Dy * Ca) / L.Wid;  // 잎 폭
				if (Ax < -1.f || Ax > 1.f) continue;
				const float Prof = FMath::Sin(PI * (Ax * 0.5f + 0.5f));   // 양 끝 뾰족
				const float Half = FMath::Pow(Prof, 0.8f);
				if (FMath::Abs(Ay) > Half) continue;
				FLinearColor C = Mix(FLinearColor(0.10f, 0.22f, 0.04f), FLinearColor(0.24f, 0.36f, 0.08f), L.Tone);
				C *= 0.8f + 0.35f * (1.f - FMath::Abs(Ay) / FMath::Max(Half, 0.01f));
				if (FMath::Abs(Ay) < 0.06f) C = Mix(C, FLinearColor(0.35f, 0.45f, 0.18f), 0.6f); // 주맥
				// 측맥
				if (FMath::Abs(FMath::Frac(Ax * 5.f + FMath::Abs(Ay) * 1.5f) - 0.5f) < 0.04f) C *= 1.12f;
				if (L.Tone > 0.92f) C = Mix(C, FLinearColor(0.45f, 0.38f, 0.12f), 0.6f); // 누렇게 변한 잎
				return ToColor(C);
			}
			// 잔가지
			return FColor(0, 0, 0, 0);
		});
		T.LeavesD = MakeTexture(TEXT("T_Leaves_D"), S, S, D, ETexKind::ColorAlpha);
	}

	void Wood(FGenTextures& T)
	{
		// 쪼갠 통나무 목재: V 방향 결
		const int32 S = 1024;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [](float U, float V, int32, int32)
		{
			const float W = Fbm(U, V, 2, 4, 81u) * 0.8f + GNoise(U * 4.f, V * 1.f, 4, 82u) * 0.5f;
			const float Ring = FMath::Frac(U * 9.f + W);
			return Smooth(0.f, 0.6f, Ring) * 0.5f + GNoise(U * 128.f, V * 8.f, 128, 83u) * 0.2f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float H = Hgt[Y * S + X];
			FLinearColor C = Mix(FLinearColor(0.32f, 0.21f, 0.12f), FLinearColor(0.52f, 0.38f, 0.22f), H + 0.3f);
			C *= 0.85f + 0.2f * Fbm(U, V, 4, 2, 84u);
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 4.f, N);
		T.WoodD = MakeTexture(TEXT("T_Wood_D"), S, S, D, ETexKind::Color);
		T.WoodN = MakeTexture(TEXT("T_Wood_N"), S, S, N, ETexKind::Normal);
	}

	void Thatch(FGenTextures& T)
	{
		// 마른 야자잎 이엉: 겹겹이 늘어진 섬유 줄
		const int32 S = 1024;
		const int32 Rows = 5;
		TArray<float> Hgt;
		FillF(S, S, Hgt, [&](float U, float V, int32, int32)
		{
			const float Row = V * Rows;
			const float InRow = FMath::Frac(Row);
			const int32 RowId = FMath::FloorToInt(Row);
			const float Strand = GNoise(U * 160.f, InRow * 3.f + RowId * 17.f, 160, 91u + RowId);
			return InRow * 0.6f + Strand * 0.35f + Fbm(U, V, 16, 2, 92u) * 0.1f;
		});
		TArray<FColor> D;
		Fill(S, S, D, [&](float U, float V, int32 X, int32 Y)
		{
			const float H = Hgt[Y * S + X];
			const float Tone = 0.5f + 0.5f * GNoise(U * 80.f, FMath::FloorToFloat(V * Rows) * 3.f, 80, 93u);
			FLinearColor C = Mix(FLinearColor(0.36f, 0.29f, 0.16f), FLinearColor(0.62f, 0.52f, 0.30f), Tone);
			C *= 0.45f + 0.7f * FMath::Clamp(H, 0.f, 1.f);
			return ToColor(C);
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 5.f, N);
		T.ThatchD = MakeTexture(TEXT("T_Thatch_D"), S, S, D, ETexKind::Color);
		T.ThatchN = MakeTexture(TEXT("T_Thatch_N"), S, S, N, ETexKind::Normal);
	}

	void Waves(FGenTextures& T)
	{
		// 여러 방향의 뾰족한(트로코이드형) 파도 합. 정수 파수로 이음새 없음
		const int32 S = 512;
		struct FW { int32 Kx, Ky; float A, Ph; };
		const FW List[] = { {3,1,1.f,0.f}, {-2,3,0.7f,1.3f}, {5,-2,0.45f,2.1f}, {1,6,0.35f,0.4f}, {-7,4,0.25f,3.3f}, {9,5,0.18f,1.7f}, {-4,-11,0.12f,5.1f}, {13,-7,0.1f,2.6f} };
		TArray<float> Hgt;
		FillF(S, S, Hgt, [&](float U, float V, int32, int32)
		{
			float H = 0.f;
			for (const FW& W : List)
			{
				const float P = 2.f * PI * (W.Kx * U + W.Ky * V) + W.Ph;
				H += W.A * (1.f - FMath::Pow(FMath::Abs(FMath::Sin(P * 0.5f)), 0.7f)); // 뾰족한 마루
			}
			return H * 0.25f + Fbm(U, V, 16, 3, 101u) * 0.08f;
		});
		TArray<FColor> N; HeightToNormal(Hgt, S, S, 6.f, N);
		T.WavesN = MakeTexture(TEXT("T_Waves_N"), S, S, N, ETexKind::Normal);
	}

	void Macro(FGenTextures& T)
	{
		const int32 S = 256;
		TArray<FColor> D;
		Fill(S, S, D, [](float U, float V, int32, int32)
		{
			return FColor(
				(uint8)FMath::Clamp(FMath::RoundToInt((Fbm(U, V, 3, 5, 111u) * 0.6f + 0.5f) * 255.f), 0, 255),
				(uint8)FMath::Clamp(FMath::RoundToInt((Fbm(U, V, 6, 4, 112u) * 0.6f + 0.5f) * 255.f), 0, 255),
				(uint8)FMath::Clamp(FMath::RoundToInt((Fbm(U, V, 12, 3, 113u) * 0.6f + 0.5f) * 255.f), 0, 255), 255);
		});
		T.Macro = MakeTexture(TEXT("T_Macro"), S, S, D, ETexKind::Linear);
	}
}

void AdriftGen::BuildTextures(FGenTextures& T)
{
	const double T0 = FPlatformTime::Seconds();
	Sand(T); Grass(T); Rock(T); PalmBark(T); Bark(T); Frond(T); Leaves(T); Wood(T); Thatch(T); Waves(T); Macro(T);
	UE_LOG(LogAdriftGen, Display, TEXT("텍스처 생성 %.1f초"), FPlatformTime::Seconds() - T0);
}
