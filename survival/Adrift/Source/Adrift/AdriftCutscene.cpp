#include "AdriftCutscene.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

AAdriftCutscene::AAdriftCutscene()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
}

void AAdriftCutscene::EnsureCamera()
{
	if (Cam) return;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, P);
	UCameraComponent* C = Cam->GetCameraComponent();
	C->bConstrainAspectRatio = false;
	C->SetFieldOfView(70.f);
	// 영화 느낌: 약한 피사계 심도 + 비네팅 + 필름 그레인
	C->PostProcessSettings.bOverride_VignetteIntensity = true;
	C->PostProcessSettings.VignetteIntensity = 0.55f;
	C->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	C->PostProcessSettings.FilmGrainIntensity = 0.2f;
	C->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
	C->PostProcessSettings.DepthOfFieldFstop = 2.8f;
}

void AAdriftCutscene::ViewThrough()
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTarget(Cam);
	}
}

void AAdriftCutscene::StartOrbit(const FVector& Center, float Radius, float Height)
{
	EnsureCamera();
	bOrbit = true;
	OrbitCenter = Center; OrbitRadius = Radius; OrbitHeight = Height;
	ViewThrough();
}

void AAdriftCutscene::StopOrbit() { bOrbit = false; }

void AAdriftCutscene::Play(TArray<FCutShot>&& InShots, TFunction<void()> InOnDone)
{
	EnsureCamera();
	bOrbit = false;
	Shots = MoveTemp(InShots);
	OnDone = MoveTemp(InOnDone);
	Fired.Reset();
	Index = 0; T = 0.f;
	bPlaying = Shots.Num() > 0;
	ViewThrough();
	if (!bPlaying) End();
}

void AAdriftCutscene::RequestSkip()
{
	if (!bPlaying) return;
	if (SkipHintTime > 0.f) { Finish(); return; }
	SkipHintTime = 3.f;
}

void AAdriftCutscene::Finish()
{
	if (!bPlaying) return;
	for (int32 i = Index; i < Shots.Num(); ++i)
	{
		for (int32 e = 0; e < Shots[i].Events.Num(); ++e)
		{
			const int64 Key = (int64)i * 1000 + e;
			if (Shots[i].Events[e].bAlways && !Fired.Contains(Key)) { Fired.Add(Key); Shots[i].Events[e].Fn(); }
		}
	}
	const FCutShot& Last = Shots.Last();
	Cam->SetActorLocationAndRotation(Last.ToPos, (Last.ToLook - Last.ToPos).Rotation());
	End();
}

void AAdriftCutscene::End()
{
	bPlaying = false;
	SubSpeaker.Reset(); SubText.Reset(); Caption.Reset();
	bTitleCard = false; Fade = 0.f; FlashWhite = 0.f; SkipHintTime = 0.f;
	if (OnDone) { TFunction<void()> Done = MoveTemp(OnDone); OnDone = nullptr; Done(); }
}

void AAdriftCutscene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SkipHintTime = FMath::Max(0.f, SkipHintTime - DeltaSeconds);
	FlashWhite = FMath::Max(0.f, FlashWhite - DeltaSeconds * 4.f);
	Letterbox = FMath::FInterpTo(Letterbox, bPlaying ? 1.f : 0.f, DeltaSeconds, 2.5f);

	if (bOrbit && Cam)
	{
		OrbitAngle += DeltaSeconds * 0.025f;
		const FVector P = OrbitCenter + FVector(FMath::Cos(OrbitAngle) * OrbitRadius, FMath::Sin(OrbitAngle) * OrbitRadius, OrbitHeight);
		Cam->SetActorLocationAndRotation(P, (OrbitCenter + FVector(0, 0, 1500.f) - P).Rotation());
	}
	if (!bPlaying || !Cam) return;

	FCutShot& S = Shots[Index];
	T += DeltaSeconds;
	const float K = FMath::Clamp(T / S.Duration, 0.f, 1.f);
	const float E = K * K * (3.f - 2.f * K);
	FVector Pos = FMath::Lerp(S.FromPos, S.ToPos, E);
	const FVector Look = FMath::Lerp(S.FromLook, S.ToLook, E);
	if (S.Shake > 0.f) Pos += FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * S.Shake;
	FRotator Rot = (Look - Pos).Rotation();
	Rot.Roll = S.Roll * (1.f - E);
	Cam->SetActorLocationAndRotation(Pos, Rot);
	Cam->GetCameraComponent()->SetFieldOfView(S.Fov);

	float F = S.bBlack ? 1.f : 0.f;
	if (S.FadeIn > 0.f) F = FMath::Max(F, 1.f - FMath::Min(T / S.FadeIn, 1.f));
	if (S.FadeOut > 0.f) F = FMath::Max(F, 1.f - FMath::Min((S.Duration - T) / S.FadeOut, 1.f));
	for (const FVector2D& B : S.Blinks)
	{
		if (T > B.X && T < B.X + B.Y) F = FMath::Max(F, FMath::Sin((T - B.X) / B.Y * PI));
	}
	Fade = F;

	for (int32 e = 0; e < S.Events.Num(); ++e)
	{
		const int64 Key = (int64)Index * 1000 + e;
		if (T >= S.Events[e].Time && !Fired.Contains(Key)) { Fired.Add(Key); S.Events[e].Fn(); }
	}
	SubSpeaker.Reset(); SubText.Reset();
	for (const FCutSub& Sub : S.Subs)
	{
		if (T >= Sub.Time && T < Sub.Time + Sub.Duration) { SubSpeaker = Sub.Speaker; SubText = Sub.Text; }
	}

	if (T >= S.Duration)
	{
		++Index; T = 0.f;
		if (Index >= Shots.Num()) End();
	}
}
