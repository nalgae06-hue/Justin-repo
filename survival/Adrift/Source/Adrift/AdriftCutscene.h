// 컷신 연출: 카메라 샷(이동·흔들림·기울기), 자막, 캡션, 타이틀, 페이드, 레터박스
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AdriftCutscene.generated.h"

class ACameraActor;

struct FCutSub
{
	float Time = 0.f, Duration = 3.f;
	FString Speaker, Text;
};

struct FCutEvent
{
	float Time = 0.f;
	bool bAlways = false;   // 건너뛰어도 실행 (상태 일관성)
	TFunction<void()> Fn;
};

struct FCutShot
{
	float Duration = 5.f;
	FVector FromPos, FromLook, ToPos, ToLook;
	float FadeIn = 0.f, FadeOut = 0.f;
	bool bBlack = false;
	float Roll = 0.f;
	float Shake = 0.f;
	float Fov = 70.f;
	TArray<FVector2D> Blinks;   // (시작, 길이)
	TArray<FCutSub> Subs;
	TArray<FCutEvent> Events;
};

UCLASS()
class ADRIFT_API AAdriftCutscene : public AActor
{
	GENERATED_BODY()

public:
	AAdriftCutscene();

	void Play(TArray<FCutShot>&& InShots, TFunction<void()> InOnDone);
	void RequestSkip();
	void Finish();
	bool IsPlaying() const { return bPlaying; }

	/** 타이틀 화면용: 섬 주위를 천천히 도는 카메라 */
	void StartOrbit(const FVector& Center, float Radius, float Height);
	void StopOrbit();

	// ---- HUD 가 읽는 상태 ----
	FString SubSpeaker, SubText;
	FString Caption;
	bool bTitleCard = false;
	float Letterbox = 0.f;   // 0..1
	float Fade = 0.f;        // 0..1 (검은 화면)
	float FlashWhite = 0.f;
	float SkipHintTime = 0.f;

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<ACameraActor> Cam;
	TArray<FCutShot> Shots;
	TFunction<void()> OnDone;
	TSet<int64> Fired;
	int32 Index = 0;
	float T = 0.f;
	bool bPlaying = false;
	bool bOrbit = false;
	FVector OrbitCenter;
	float OrbitRadius = 0.f, OrbitHeight = 0.f, OrbitAngle = 0.6f;

	void EnsureCamera();
	void ViewThrough();
	void End();
};
