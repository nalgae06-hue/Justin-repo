// 게임 흐름: 타이틀 → 오프닝 컷신 → 플레이(1장 목표) → 사망/재시작, 수면, 일시정지
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AdriftTypes.h"
#include "AdriftGameMode.generated.h"

class AIslandGenerator;
class AAdriftEnvironment;
class AAdriftCutscene;
class AAdriftCharacter;
class ABuildPiece;
class ACreatureDirector;

UENUM()
enum class EAdriftPhase : uint8
{
	Title, Cutscene, Playing, Sleeping, Dead
};

UCLASS()
class ADRIFT_API AAdriftGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAdriftGameMode();

	/** 해수면 높이 (cm) */
	static constexpr float SeaLevelZ = 0.f;

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- 이벤트 ----
	void OnStoryEvent(FName Tag);
	void OnItemGained(EItemId Id);
	void OnBuilt(EBuildPiece Piece);
	void OnPlayerDied(const FString& Cause);
	void TrySleep(AAdriftCharacter* Who, ABuildPiece* Bed);
	void RequestSkipCutscene();
	void TogglePause();
	void StartNewGame();

	// 저장 / 불러오기
	bool SaveProgress(bool bAuto = false);   // F5
	void RequestLoad();                      // F9 · L
	void RequestNewGame();                   // 일시정지 중 N
	void OnPickupTaken(const FVector& Home) { TakenPickups.Add(Home); }
	bool HasSave() const { return bHasSave; }
	const FString& GetSaveSummary() const { return SaveSummary; }
	const FString& GetNote() const { return Note; }
	double GetNoteTime() const { return NoteTime; }
	/** 동굴 입구 위치와, 아직 길잡이 표시를 보여줄지 (입구에 도착하기 전까지) */
	bool GetCaveMarker(FVector& OutLoc) const;

	// ---- 조회 ----
	float GetDayFactor() const;
	float GetSunHeight() const;
	EAdriftPhase GetPhase() const { return Phase; }
	const FString& GetObjective() const { return Objective; }
	const FString& GetDeathText() const { return DeathText; }
	bool IsMenuPaused() const { return bMenuPaused; }
	AAdriftEnvironment* GetEnvironment() const { return Env; }
	AAdriftCutscene* GetCutscene() const { return Cutscene; }
	AIslandGenerator* GetIsland() const { return Island; }
	float GetSleepFade() const { return SleepFade; }

private:
	UPROPERTY() TObjectPtr<AIslandGenerator> Island;
	UPROPERTY() TObjectPtr<AAdriftEnvironment> Env;
	UPROPERTY() TObjectPtr<AAdriftCutscene> Cutscene;
	UPROPERTY() TObjectPtr<ACreatureDirector> Director;

	EAdriftPhase Phase = EAdriftPhase::Title;
	int32 Stage = 0;
	bool bSawCave = false;
	TArray<FVector> TakenPickups;
	bool bHasSave = false;
	FString SaveSummary;
	FString Note;
	double NoteTime = -100.0;
	void ShowNote(const FString& Text);
	void RefreshSaveInfo();
	void StartFromSave();
	bool ApplySave();
	FString Objective;
	FString DeathText;
	bool bMenuPaused = false;
	float SleepFade = 0.f;
	float SleepTimer = 0.f;

	void EnsureWorld();
	AAdriftCharacter* Player() const;
	void BeginPlaying();
	void SetStage(int32 NewStage);
	void CheckGatherObjective();
	TArray<struct FCutShot> BuildOpening();
};
