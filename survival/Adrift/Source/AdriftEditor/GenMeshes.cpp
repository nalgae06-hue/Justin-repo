// 절차적 메시: 야자수 · 활엽수 · 덤불 · 바위 · 나뭇가지 · 돌멩이 · 코코넛
#include "GenInternal.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshAttributes.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "Materials/MaterialInterface.h"
#include "IslandGenerator.h"

using namespace AdriftGen;

namespace
{
	/** 섹션(머티리얼)별 삼각형을 모으는 간단한 메시 빌더 */
	struct FMeshBuilder
	{
		struct FVert { FVector3f P, N; FVector2f UV; FVector4f C; };
		TArray<FVert> Verts;
		TArray<TArray<int32>> Sections;

		explicit FMeshBuilder(int32 NumSections) { Sections.SetNum(NumSections); }

		int32 V(const FVector& P, const FVector& N, const FVector2D& UV, float Sway = 0.f)
		{
			return Verts.Add({ FVector3f(P), FVector3f(N.GetSafeNormal()), FVector2f(UV), FVector4f(Sway, 0, 0, 1) });
		}
		/** 의도한 바깥 방향(정점 노멀 평균)에 맞게 감김 순서를 자동으로 맞춤 */
		void Tri(int32 Sec, int32 A, int32 B, int32 C)
		{
			const FVector3f& Pa = Verts[A].P; const FVector3f& Pb = Verts[B].P; const FVector3f& Pc = Verts[C].P;
			const FVector3f Face = FVector3f::CrossProduct(Pb - Pa, Pc - Pa);
			const FVector3f Want = Verts[A].N + Verts[B].N + Verts[C].N;
			// 언리얼(왼손 좌표계)의 앞면: 수학적 외적이 바깥 반대쪽
			if (FVector3f::DotProduct(Face, Want) > 0.f) Sections[Sec].Append({ A, C, B });
			else Sections[Sec].Append({ A, B, C });
		}
		void Quad(int32 Sec, int32 A, int32 B, int32 C, int32 D) { Tri(Sec, A, B, C); Tri(Sec, A, C, D); }
	};

	UStaticMesh* SaveMesh(const FString& Name, const FMeshBuilder& B, const TArray<UMaterialInterface*>& Mats, TFunctionRef<void(FKAggregateGeom&)> Collision)
	{
		const FString Long = TEXT("/Game/Generated/Meshes/") + Name;
		UPackage* Pkg = NewPackage(Long);
		UStaticMesh* SM = NewObject<UStaticMesh>(Pkg, *Name, RF_Public | RF_Standalone);

		FMeshDescription MD;
		FStaticMeshAttributes Attr(MD);
		Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attr.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector4f> Col = Attr.GetVertexInstanceColors();
		TPolygonGroupAttributesRef<FName> Slots = Attr.GetPolygonGroupMaterialSlotNames();
		UVs.SetNumChannels(1);

		TArray<FVertexInstanceID> Inst;
		Inst.SetNum(B.Verts.Num());
		for (int32 i = 0; i < B.Verts.Num(); ++i)
		{
			const FVertexID Vid = MD.CreateVertex();
			Pos[Vid] = B.Verts[i].P;
			Inst[i] = MD.CreateVertexInstance(Vid);
			Nrm[Inst[i]] = B.Verts[i].N;
			UVs.Set(Inst[i], 0, B.Verts[i].UV);
			Col[Inst[i]] = B.Verts[i].C;
		}
		for (int32 s = 0; s < B.Sections.Num(); ++s)
		{
			const FPolygonGroupID G = MD.CreatePolygonGroup();
			const FName Slot = *FString::Printf(TEXT("Mat%d"), s);
			Slots[G] = Slot;
			SM->GetStaticMaterials().Add(FStaticMaterial(Mats.IsValidIndex(s) ? Mats[s] : nullptr, Slot, Slot));
			const TArray<int32>& Tris = B.Sections[s];
			for (int32 t = 0; t + 2 < Tris.Num(); t += 3)
			{
				MD.CreateTriangle(G, { Inst[Tris[t]], Inst[Tris[t + 1]], Inst[Tris[t + 2]] });
			}
		}

		FStaticMeshSourceModel& Src = SM->AddSourceModel();
		Src.BuildSettings.bRecomputeNormals = false;
		Src.BuildSettings.bRecomputeTangents = true;
		Src.BuildSettings.bUseMikkTSpace = true;
		Src.BuildSettings.bGenerateLightmapUVs = false;
		Src.BuildSettings.bRemoveDegenerates = true;
		Src.BuildSettings.DistanceFieldResolutionScale = 1.f;
		SM->CreateMeshDescription(0, MoveTemp(MD));
		SM->CommitMeshDescription(0);

		SM->CreateBodySetup();
		UBodySetup* Body = SM->GetBodySetup();
		Body->AggGeom.EmptyElements();
		Collision(Body->AggGeom);
		// 단순 충돌이 없으면(동굴) 실제 삼각형으로 충돌
		Body->CollisionTraceFlag = Body->AggGeom.GetElementCount() == 0 ? CTF_UseComplexAsSimple : CTF_UseDefault;
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();

		SM->Build(true);
		SM->PostEditChange();
		SaveAsset(SM);
		return SM;
	}

	/** 두 점을 잇는 캡슐 충돌 */
	void AddCapsule(FKAggregateGeom& G, const FVector& A, const FVector& B, float Radius)
	{
		FKSphylElem E;
		E.Center = (A + B) * 0.5f;
		E.Rotation = FRotationMatrix::MakeFromZ((B - A).GetSafeNormal()).Rotator();
		E.Radius = Radius;
		E.Length = FMath::Max(0.f, (B - A).Size() - 2.f * Radius);
		G.SphylElems.Add(E);
	}

	/** 중심선 Path 를 따라가는 원통 (끝으로 갈수록 가늘게). UV: U = 둘레 ×URep, V = 길이/VLen */
	void Tube(FMeshBuilder& B, int32 Sec, const TArray<FVector>& Path, TFunctionRef<float(float)> Radius, int32 Sides, float URep, float VLen, TFunctionRef<float(float)> Sway)
	{
		const int32 Rings = Path.Num();
		TArray<int32> Prev;
		float Dist = 0.f;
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
				const FVector N = Side * FMath::Cos(A) + Up * FMath::Sin(A);
				Ring.Add(B.V(Path[r] + N * Rad, N, FVector2D((float)s / Sides * URep, Dist / VLen), Sway(T)));
			}
			if (r > 0)
			{
				for (int32 s = 0; s < Sides; ++s) B.Quad(Sec, Prev[s], Prev[s + 1], Ring[s + 1], Ring[s]);
			}
			Prev = Ring;
		}
	}

	/** 늘어진 잎 한 장 (야자잎·양치 잎). 가운데가 살짝 접힌 V 자 단면 */
	void Frond(FMeshBuilder& B, int32 Sec, const FVector& Base, float Yaw, float Pitch, float Len, float Width, float Droop, float SwayBase, FRandomStream& R)
	{
		const int32 Segs = 10;
		const FVector Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)), 0.f);
		const FVector Side(-Dir.Y, Dir.X, 0.f);
		const float Pr = FMath::DegreesToRadians(Pitch);
		const float Twist = R.FRandRange(-0.25f, 0.25f);
		TArray<int32> Prev;
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float T = (float)i / Segs;
			const float S = T * Len;
			// 처음엔 위로 뻗다가 무게로 휘어 내려옴
			const FVector C = Base + Dir * (S * FMath::Cos(Pr)) + FVector(0, 0, S * FMath::Sin(Pr) - Droop * T * T * Len);
			const FVector Tan = (Dir * FMath::Cos(Pr) + FVector(0, 0, FMath::Sin(Pr) - 2.f * Droop * T)).GetSafeNormal();
			FVector Sd = Side.RotateAngleAxis(FMath::RadiansToDegrees(Twist * T), Tan);
			const FVector Up = FVector::CrossProduct(Tan, Sd).GetSafeNormal() * -1.f;
			const float W = Width * 0.5f;
			const float Fold = W * 0.35f; // V 자로 접힘
			const float Sway = FMath::Pow(T, 1.4f) * (1.f - SwayBase) + SwayBase;
			const FVector Nup = Up.Z < 0 ? -Up : Up;
			const int32 L = B.V(C - Sd * W - Nup * Fold, Nup, FVector2D(0.f, T), Sway);
			const int32 M = B.V(C, Nup, FVector2D(0.5f, T), Sway);
			const int32 Rr = B.V(C + Sd * W - Nup * Fold, Nup, FVector2D(1.f, T), Sway);
			if (i > 0)
			{
				B.Quad(Sec, Prev[0], Prev[1], M, L);
				B.Quad(Sec, Prev[1], Prev[2], Rr, M);
			}
			Prev = { L, M, Rr };
		}
	}

	/** 잎 덩어리 카드: 중심에서 바깥을 향하는 노멀 (부드러운 수관 음영) */
	void LeafCard(FMeshBuilder& B, int32 Sec, const FVector& Center, const FVector& ClusterCenter, float Size, FRandomStream& R, float Sway)
	{
		const FRotator Rot(R.FRandRange(-50.f, 50.f), R.FRandRange(0.f, 360.f), R.FRandRange(-40.f, 40.f));
		const FVector X = Rot.RotateVector(FVector::ForwardVector) * Size * 0.5f;
		const FVector Y = Rot.RotateVector(FVector::RightVector) * Size * 0.5f;
		auto Nrm = [&](const FVector& P) { return ((P - ClusterCenter).GetSafeNormal() + FVector(0, 0, 0.4f)).GetSafeNormal(); };
		const FVector P0 = Center - X - Y, P1 = Center + X - Y, P2 = Center + X + Y, P3 = Center - X + Y;
		const int32 A = B.V(P0, Nrm(P0), FVector2D(0, 0), Sway), Bb = B.V(P1, Nrm(P1), FVector2D(1, 0), Sway);
		const int32 C = B.V(P2, Nrm(P2), FVector2D(1, 1), Sway), D = B.V(P3, Nrm(P3), FVector2D(0, 1), Sway);
		B.Quad(Sec, A, Bb, C, D);
	}

	// ---------------------------------------------------------------- 야자수
	UStaticMesh* Palm(const FString& Name, int32 Seed, const FGenMaterials& M)
	{
		FRandomStream R(Seed);
		FMeshBuilder B(2);
		const float H = R.FRandRange(820.f, 1080.f);
		const float Lean = R.FRandRange(120.f, 320.f);
		const FVector LeanDir = FVector(1, 0, 0).RotateAngleAxis(R.FRandRange(0.f, 360.f), FVector::UpVector);
		TArray<FVector> Path;
		const int32 Rings = 22;
		for (int32 i = 0; i < Rings; ++i)
		{
			const float T = (float)i / (Rings - 1);
			const float Wig = FMath::Sin(T * 5.f + Seed) * 8.f;
			Path.Add(LeanDir * (Lean * T * T + Wig) + FVector(0, 0, H * T - 10.f));
		}
		Tube(B, 0, Path, [](float T) { return 19.f * (1.f - 0.3f * T) + 14.f * FMath::Pow(1.f - T, 8.f); }, 12, 2.f, 130.f, [](float) { return 0.f; });

		// 수관: 늘어진 잎 + 위로 솟은 어린 잎
		const FVector Top = Path.Last();
		const int32 Fronds = R.RandRange(13, 17);
		for (int32 i = 0; i < Fronds; ++i)
		{
			const float Yaw = 360.f * i / Fronds + R.FRandRange(-12.f, 12.f);
			const bool bYoung = i % 4 == 0;
			Frond(B, 1, Top + FVector(0, 0, R.FRandRange(-10.f, 10.f)), Yaw,
				bYoung ? R.FRandRange(45.f, 65.f) : R.FRandRange(5.f, 35.f),
				R.FRandRange(360.f, 470.f), R.FRandRange(150.f, 190.f),
				bYoung ? R.FRandRange(0.4f, 0.7f) : R.FRandRange(0.9f, 1.5f), 0.f, R);
		}
		// 마른 잎 몇 장 (줄기 쪽으로 축 처짐)
		for (int32 i = 0; i < 3; ++i)
		{
			Frond(B, 1, Top - FVector(0, 0, 25.f), R.FRandRange(0.f, 360.f), -50.f, R.FRandRange(220.f, 300.f), 100.f, 0.3f, 0.f, R);
		}
		// 코코넛 송이
		for (int32 i = 0; i < R.RandRange(3, 6); ++i)
		{
			const FVector C = Top + FVector(R.FRandRange(-25.f, 25.f), R.FRandRange(-25.f, 25.f), R.FRandRange(-40.f, -20.f));
			TArray<FVector> P = { C - FVector(0, 0, 12.f), C, C + FVector(0, 0, 12.f) };
			Tube(B, 0, P, [](float T) { return 11.f * FMath::Sin(PI * FMath::Clamp(T * 0.9f + 0.05f, 0.f, 1.f)); }, 8, 1.f, 40.f, [](float) { return 0.f; });
		}
		return SaveMesh(Name, B, { M.PalmBark, M.Frond }, [&](FKAggregateGeom& G) { AddCapsule(G, Path[0], Path.Last(), 22.f); });
	}

	// ---------------------------------------------------------------- 활엽수
	UStaticMesh* Tree(const FString& Name, int32 Seed, const FGenMaterials& M)
	{
		FRandomStream R(Seed);
		FMeshBuilder B(2);
		const float H = R.FRandRange(650.f, 850.f);
		TArray<FVector> Trunk;
		FVector P(0, 0, -15.f);
		FVector Drift(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), 0.f);
		for (int32 i = 0; i < 14; ++i)
		{
			Trunk.Add(P);
			P += FVector(0, 0, H / 13.f) + Drift * 6.f + FVector(R.FRandRange(-6.f, 6.f), R.FRandRange(-6.f, 6.f), 0);
		}
		Tube(B, 0, Trunk, [](float T) { return 30.f * (1.f - 0.55f * T) + 22.f * FMath::Pow(1.f - T, 10.f); }, 12, 3.f, 160.f, [](float) { return 0.f; });

		TArray<FVector> Clusters;
		const int32 Branches = R.RandRange(5, 7);
		for (int32 b = 0; b < Branches; ++b)
		{
			const float T = R.FRandRange(0.5f, 0.9f);
			const FVector Start = Trunk[FMath::RoundToInt(T * (Trunk.Num() - 1))];
			const FVector Dir = (FVector(1, 0, 0).RotateAngleAxis(360.f * b / Branches + R.FRandRange(-20.f, 20.f), FVector::UpVector) + FVector(0, 0, R.FRandRange(0.5f, 1.1f))).GetSafeNormal();
			const float L = R.FRandRange(230.f, 380.f);
			TArray<FVector> BP;
			for (int32 i = 0; i < 6; ++i)
			{
				const float S = i / 5.f;
				BP.Add(Start + Dir * L * S + FVector(0, 0, -30.f * S * S));
			}
			Tube(B, 0, BP, [](float T) { return 12.f * (1.f - 0.7f * T); }, 7, 1.f, 120.f, [](float) { return 0.f; });
			Clusters.Add(BP.Last());
			Clusters.Add(FMath::Lerp(BP[2], BP.Last(), 0.5f) + FVector(0, 0, 40.f));
		}
		Clusters.Add(Trunk.Last() + FVector(0, 0, 60.f));
		const FVector CrownC = Trunk.Last() + FVector(0, 0, -40.f);
		for (const FVector& C : Clusters)
		{
			const int32 Cards = R.RandRange(9, 13);
			for (int32 i = 0; i < Cards; ++i)
			{
				const FVector Off = FVector(R.FRandRange(-1.f, 1.f), R.FRandRange(-1.f, 1.f), R.FRandRange(-0.6f, 0.8f)) * 110.f;
				LeafCard(B, 1, C + Off, CrownC, R.FRandRange(170.f, 240.f), R, FMath::Clamp(Off.Size() / 160.f + 0.35f, 0.f, 1.f));
			}
		}
		return SaveMesh(Name, B, { M.Bark, M.Leaves }, [&](FKAggregateGeom& G) { AddCapsule(G, Trunk[0], Trunk.Last(), 32.f); });
	}

	// ---------------------------------------------------------------- 덤불 (양치·야자 새순 + 잎 카드)
	UStaticMesh* Bush(const FString& Name, int32 Seed, const FGenMaterials& M)
	{
		FRandomStream R(Seed);
		FMeshBuilder B(2);
		const int32 N = R.RandRange(11, 16);
		for (int32 i = 0; i < N; ++i)
		{
			Frond(B, 0, FVector(R.FRandRange(-15.f, 15.f), R.FRandRange(-15.f, 15.f), -5.f), 360.f * i / N + R.FRandRange(-15.f, 15.f),
				R.FRandRange(35.f, 70.f), R.FRandRange(110.f, 170.f), R.FRandRange(60.f, 85.f), R.FRandRange(0.9f, 1.4f), 0.05f, R);
		}
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector C(R.FRandRange(-60.f, 60.f), R.FRandRange(-60.f, 60.f), R.FRandRange(30.f, 80.f));
			LeafCard(B, 1, C, FVector(0, 0, 0), R.FRandRange(90.f, 130.f), R, 0.6f);
		}
		return SaveMesh(Name, B, { M.Frond, M.Leaves }, [](FKAggregateGeom& G)
		{
			FKSphereElem S(90.f); S.Center = FVector(0, 0, 50.f); G.SphereElems.Add(S);
		});
	}

	// ---------------------------------------------------------------- 바위 (잡음으로 변형한 구 + 평평한 바닥)
	void RockShape(FMeshBuilder& B, int32 Sec, float Radius, const FVector& Stretch, int32 Seed, int32 Lat, int32 Lon, TArray<FVector>* OutHull)
	{
		FRandomStream R(Seed);
		const FVector Off(R.FRandRange(-100.f, 100.f), R.FRandRange(-100.f, 100.f), R.FRandRange(-100.f, 100.f));
		auto Disp = [&](const FVector& D)
		{
			float S = 0.f, A = 0.5f, F = 1.3f;
			for (int32 o = 0; o < 5; ++o) { S += A * FMath::PerlinNoise3D(D * F + Off); A *= 0.5f; F *= 2.1f; }
			// 깎인 면: 노이즈를 계단처럼
			const float Facet = FMath::PerlinNoise3D(D * 0.9f + Off * 1.7f);
			return 1.f + S * 0.45f + FMath::Abs(Facet) * -0.18f;
		};
		TArray<FVector> Pts; TArray<int32> Ids;
		Pts.SetNum((Lat + 1) * (Lon + 1));
		for (int32 i = 0; i <= Lat; ++i)
		{
			const float Th = PI * i / Lat;
			for (int32 j = 0; j <= Lon; ++j)
			{
				const float Ph = 2.f * PI * (j % Lon) / Lon;
				const FVector D(FMath::Sin(Th) * FMath::Cos(Ph), FMath::Sin(Th) * FMath::Sin(Ph), FMath::Cos(Th));
				FVector P = D * Radius * Disp(D) * Stretch;
				if (P.Z < -Radius * 0.25f) P.Z = -Radius * 0.25f + (P.Z + Radius * 0.25f) * 0.25f; // 바닥은 땅에 묻히게 납작
				Pts[i * (Lon + 1) + j] = P;
			}
		}
		// 면 노멀 평균 → 정점 노멀
		TArray<FVector> Nrm; Nrm.Init(FVector::ZeroVector, Pts.Num());
		auto Idx = [&](int32 i, int32 j) { return i * (Lon + 1) + j; };
		for (int32 i = 0; i < Lat; ++i)
			for (int32 j = 0; j < Lon; ++j)
			{
				const FVector& A = Pts[Idx(i, j)]; const FVector& Bp = Pts[Idx(i + 1, j)]; const FVector& C = Pts[Idx(i + 1, j + 1)];
				FVector F = FVector::CrossProduct(Bp - A, C - A);
				if (FVector::DotProduct(F, A + Bp + C) < 0) F = -F;
				Nrm[Idx(i, j)] += F; Nrm[Idx(i + 1, j)] += F; Nrm[Idx(i + 1, j + 1)] += F; Nrm[Idx(i, j + 1)] += F;
			}
		// 이음매(j=0, j=Lon) 노멀 합치기
		for (int32 i = 0; i <= Lat; ++i) { const FVector S = Nrm[Idx(i, 0)] + Nrm[Idx(i, Lon)]; Nrm[Idx(i, 0)] = Nrm[Idx(i, Lon)] = S; }
		const int32 Base = B.Verts.Num();
		for (int32 k = 0; k < Pts.Num(); ++k)
		{
			B.V(Pts[k], Nrm[k], FVector2D((k % (Lon + 1)) / (float)Lon, (k / (Lon + 1)) / (float)Lat), 0.f);
		}
		for (int32 i = 0; i < Lat; ++i)
			for (int32 j = 0; j < Lon; ++j)
				B.Quad(Sec, Base + Idx(i, j), Base + Idx(i + 1, j), Base + Idx(i + 1, j + 1), Base + Idx(i, j + 1));
		if (OutHull)
		{
			for (int32 k = 0; k < Pts.Num(); k += 3) OutHull->Add(Pts[k]);
		}
	}

	UStaticMesh* Rock(const FString& Name, int32 Seed, const FGenMaterials& M)
	{
		FRandomStream R(Seed);
		FMeshBuilder B(1);
		TArray<FVector> Hull;
		RockShape(B, 0, 100.f, FVector(R.FRandRange(1.f, 1.5f), R.FRandRange(0.8f, 1.2f), R.FRandRange(0.55f, 0.9f)), Seed, 24, 40, &Hull);
		return SaveMesh(Name, B, { M.Rock }, [&](FKAggregateGeom& G)
		{
			FKConvexElem C; C.VertexData = Hull; C.UpdateElemBox(); G.ConvexElems.Add(C);
		});
	}

	UStaticMesh* Pebble(const FGenMaterials& M)
	{
		FMeshBuilder B(1);
		TArray<FVector> Hull;
		RockShape(B, 0, 9.f, FVector(1.3f, 1.f, 0.7f), 501, 10, 16, &Hull);
		return SaveMesh(TEXT("SM_Pebble"), B, { M.Rock }, [&](FKAggregateGeom& G) { FKConvexElem C; C.VertexData = Hull; C.UpdateElemBox(); G.ConvexElems.Add(C); });
	}

	UStaticMesh* Stick(const FGenMaterials& M)
	{
		FMeshBuilder B(1);
		TArray<FVector> P;
		for (int32 i = 0; i < 7; ++i) { const float T = i / 6.f; P.Add(FVector(T * 90.f - 45.f, FMath::Sin(T * 3.f) * 5.f, 3.f + FMath::Sin(T * 2.f) * 2.f)); }
		Tube(B, 0, P, [](float T) { return 3.2f * (1.f - 0.4f * T); }, 7, 1.f, 60.f, [](float) { return 0.f; });
		// 잔가지
		TArray<FVector> Tw = { P[3], P[3] + FVector(15.f, 14.f, 2.f), P[3] + FVector(28.f, 26.f, 3.f) };
		Tube(B, 0, Tw, [](float T) { return 1.6f * (1.f - 0.6f * T); }, 5, 1.f, 40.f, [](float) { return 0.f; });
		return SaveMesh(TEXT("SM_Stick"), B, { M.Bark }, [&](FKAggregateGeom& G) { AddCapsule(G, P[0], P.Last(), 4.f); });
	}

	// ---------------------------------------------------------------- 용암 동굴
	// 안쪽 벽(안을 향한 노멀) + 바깥 껍질(밖을 향한 노멀) + 입구 테두리 + 막힌 끝. 바닥은 평평하게 잘라 걸을 수 있게
	UStaticMesh* Cave(const FGenMaterials& M)
	{
		TArray<FVector> Pts; TArray<float> Rad;
		AIslandGenerator::CavePath(Pts, Rad);
		TArray<FVector> C; TArray<float> R;
		const int32 Sub = 6;
		for (int32 i = 0; i + 1 < Pts.Num(); ++i)
			for (int32 k = 0; k < Sub; ++k)
			{
				const float T = (float)k / Sub;
				C.Add(FMath::Lerp(Pts[i], Pts[i + 1], T));
				R.Add(FMath::Lerp(Rad[i], Rad[i + 1], FMath::SmoothStep(0.f, 1.f, T)));
			}
		C.Add(Pts.Last()); R.Add(Rad.Last());

		const int32 Sides = 32, Rings = C.Num(), Row = Sides + 1;
		TArray<FVector> In, Out, Ctr, Fwd;
		In.SetNum(Rings * Row); Out.SetNum(Rings * Row); Ctr.SetNum(Rings); Fwd.SetNum(Rings);
		TArray<float> Dist; Dist.SetNum(Rings);
		for (int32 r = 0; r < Rings; ++r)
		{
			Dist[r] = r == 0 ? 0.f : Dist[r - 1] + FVector::Dist(C[r], C[r - 1]);
			Fwd[r] = (C[FMath::Min(r + 1, Rings - 1)] - C[FMath::Max(r - 1, 0)]).GetSafeNormal();
			const FVector Right(-Fwd[r].Y, Fwd[r].X, 0.f);
			Ctr[r] = C[r] + FVector(0, 0, R[r] * 0.55f);
			for (int32 s = 0; s <= Sides; ++s)
			{
				const float A = 2.f * PI * (s % Sides) / Sides;
				const FVector D = Right * FMath::Cos(A) + FVector::UpVector * FMath::Sin(A);
				const float N1 = FMath::PerlinNoise3D(D * 1.7f + C[r] / 300.f);
				const float N2 = FMath::PerlinNoise3D((C[r] + D * R[r]) / 90.f);
				FVector P = Ctr[r] + D * R[r] * (1.f + N1 * 0.18f + N2 * 0.07f);
				if (P.Z < 0.f) P.Z = FMath::Max(0.f, N2 * 6.f); // 평평한 바닥 (살짝 울퉁불퉁)
				In[r * Row + s] = P;
				FVector Q = Ctr[r] + D * (R[r] + 230.f + 120.f * FMath::PerlinNoise3D(D * 2.3f + C[r] / 500.f + FVector(7.f))) * (1.f + N1 * 0.1f);
				if (Q.Z < -80.f) Q.Z = -80.f; // 땅에 묻힌 아랫부분
				Out[r * Row + s] = Q;
			}
		}

		FMeshBuilder B(1);
		auto Surface = [&](const TArray<FVector>& G, bool bInner)
		{
			TArray<int32> Ids; Ids.SetNum(G.Num());
			for (int32 r = 0; r < Rings; ++r)
				for (int32 s = 0; s <= Sides; ++s)
				{
					const FVector& P = G[r * Row + s];
					const FVector T1 = G[r * Row + (s + 1) % Sides] - G[r * Row + (s + Sides - 1) % Sides];
					const FVector T2 = G[FMath::Min(r + 1, Rings - 1) * Row + s] - G[FMath::Max(r - 1, 0) * Row + s];
					FVector N = FVector::CrossProduct(T1, T2).GetSafeNormal();
					const FVector Away = P - Ctr[r];
					if ((FVector::DotProduct(N, Away) > 0.f) == bInner) N = -N;
					if (bInner && P.Z < 8.f) N = FVector::UpVector;
					Ids[r * Row + s] = B.V(P, N, FVector2D((float)s / Sides * 4.f, Dist[r] / 400.f));
				}
			for (int32 r = 0; r + 1 < Rings; ++r)
				for (int32 s = 0; s < Sides; ++s)
					B.Quad(0, Ids[r * Row + s], Ids[r * Row + s + 1], Ids[(r + 1) * Row + s + 1], Ids[(r + 1) * Row + s]);
		};
		Surface(In, true);
		Surface(Out, false);

		// 입구 테두리 (안쪽 벽과 바깥 껍질을 잇는 두꺼운 바위 테)
		for (int32 s = 0; s < Sides; ++s)
		{
			const FVector N = -Fwd[0];
			const int32 A = B.V(In[s], N, FVector2D(0, 0)), Bb = B.V(In[s + 1], N, FVector2D(0.3f, 0));
			const int32 Cc = B.V(Out[s + 1], N, FVector2D(0.3f, 0.6f)), D = B.V(Out[s], N, FVector2D(0, 0.6f));
			B.Quad(0, A, Bb, Cc, D);
		}
		// 막힌 끝
		{
			const int32 L = Rings - 1;
			const int32 CI = B.V(Ctr[L], -Fwd[L], FVector2D(0.5f, 0.5f)), CO = B.V(Ctr[L] + Fwd[L] * 200.f, Fwd[L], FVector2D(0.5f, 0.5f));
			for (int32 s = 0; s < Sides; ++s)
			{
				B.Tri(0, CI, B.V(In[L * Row + s], -Fwd[L], FVector2D(0, 0)), B.V(In[L * Row + s + 1], -Fwd[L], FVector2D(1, 0)));
				B.Tri(0, CO, B.V(Out[L * Row + s], Fwd[L], FVector2D(0, 0)), B.V(Out[L * Row + s + 1], Fwd[L], FVector2D(1, 0)));
			}
		}
		// 종유석 (천장에서 늘어진 돌고드름)과 석순
		FRandomStream Rs(777);
		for (int32 k = 0; k < 46; ++k)
		{
			const int32 r = Rs.RandRange(Sub, Rings - Sub - 1);
			const bool bUp = k % 4 == 0;
			const int32 s = bUp ? Rs.RandRange(Sides * 3 / 4 - 3, Sides * 3 / 4 + 3) : Rs.RandRange(Sides / 4 - 4, Sides / 4 + 4);
			const FVector Base = In[r * Row + s];
			const float Len = bUp ? Rs.FRandRange(30.f, 90.f) : Rs.FRandRange(40.f, 160.f);
			const float Thick = Rs.FRandRange(8.f, 18.f);
			TArray<FVector> P = { Base + FVector(0, 0, bUp ? -10.f : 15.f), Base + FVector(0, 0, bUp ? Len * 0.5f : -Len * 0.5f), Base + FVector(0, 0, bUp ? Len : -Len) };
			Tube(B, 0, P, [Thick](float T) { return FMath::Max(1.f, Thick * (1.f - T)); }, 6, 1.f, 100.f, [](float) { return 0.f; });
		}
		for (FMeshBuilder::FVert& V : B.Verts) V.C.Y = 1.f; // 동굴 안: 이끼 없음
		return SaveMesh(TEXT("SM_Cave"), B, { M.Rock }, [](FKAggregateGeom&) {});
	}

	UStaticMesh* Coconut(const FGenMaterials& M)
	{
		FMeshBuilder B(1);
		TArray<FVector> P;
		for (int32 i = 0; i < 9; ++i) P.Add(FVector(0, 0, i / 8.f * 26.f));
		Tube(B, 0, P, [](float T) { return 12.5f * FMath::Pow(FMath::Sin(PI * FMath::Clamp(T * 0.96f + 0.02f, 0.f, 1.f)), 0.7f) * (1.f - 0.15f * T); }, 12, 1.f, 30.f, [](float) { return 0.f; });
		return SaveMesh(TEXT("SM_Coconut"), B, { M.Coconut }, [](FKAggregateGeom& G) { FKSphereElem S(12.f); S.Center = FVector(0, 0, 13.f); G.SphereElems.Add(S); });
	}
}

void AdriftGen::BuildMeshes(const FGenMaterials& M, TMap<FString, TArray<FString>>& Out)
{
	const double T0 = FPlatformTime::Seconds();
	auto Path = [](UStaticMesh* SM) { return SM->GetPathName(); };
	for (int32 i = 0; i < 4; ++i) Out.FindOrAdd(TEXT("PalmMeshes")).Add(Path(Palm(FString::Printf(TEXT("SM_Palm_%d"), i), 1000 + i * 17, M)));
	for (int32 i = 0; i < 3; ++i) Out.FindOrAdd(TEXT("TreeMeshes")).Add(Path(Tree(FString::Printf(TEXT("SM_Tree_%d"), i), 2000 + i * 29, M)));
	for (int32 i = 0; i < 3; ++i) Out.FindOrAdd(TEXT("BushMeshes")).Add(Path(Bush(FString::Printf(TEXT("SM_Bush_%d"), i), 3000 + i * 13, M)));
	for (int32 i = 0; i < 5; ++i) Out.FindOrAdd(TEXT("RockMeshes")).Add(Path(Rock(FString::Printf(TEXT("SM_Rock_%d"), i), 4000 + i * 31, M)));
	Out.FindOrAdd(TEXT("PebbleMesh")).Add(Path(Pebble(M)));
	Out.FindOrAdd(TEXT("StickMesh")).Add(Path(Stick(M)));
	Out.FindOrAdd(TEXT("CoconutMesh")).Add(Path(Coconut(M)));
	Out.FindOrAdd(TEXT("CaveMesh")).Add(Path(Cave(M)));
	UE_LOG(LogAdriftGen, Display, TEXT("메시 생성 %.1f초"), FPlatformTime::Seconds() - T0);
}
