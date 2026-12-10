#include "AdriftGameMode.h"
#include "AdriftCharacter.h"
#include "AdriftCutscene.h"
#include "AdriftEnvironment.h"
#include "AdriftHUD.h"
#include "AdriftSettings.h"
#include "BuildPiece.h"
#include "CreatureDirector.h"
#include "AdriftSaveGame.h"
#include "PickupItem.h"
#include "InventoryComponent.h"
#include "IslandGenerator.h"
#include "SurvivalComponent.h"
#include "Adrift.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "UnrealClient.h"

AAdriftGameMode::AAdriftGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = AAdriftCharacter::StaticClass();
	HUDClass = AAdriftHUD::StaticClass();
}

void AAdriftGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 첫 실행 시 PC 성능을 측정해 그래픽 품질 자동 설정 (내장 그래픽에서도 끊기지 않게)
	if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		if (GUS->GetLastCPUBenchmarkResult() < 0.f)
		{
			GUS->RunHardwareBenchmark();
			GUS->ApplyHardwareBenchmarkResults();
			UE_LOG(LogAdrift, Log, TEXT("하드웨어 벤치마크 적용: 품질 %d"), GUS->GetOverallScalabilityLevel());
		}
	}
}

void AAdriftGameMode::EnsureWorld()
{
	UWorld* W = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (!Island)
	{
		for (TActorIterator<AIslandGenerator> It(W); It; ++It) { Island = *It; break; }
		if (!Island) Island = W->SpawnActor<AIslandGenerator>(AIslandGenerator::StaticClass(), FTransform::Identity, P);
		Island->Generate();
	}
	if (!Env)
	{
		for (TActorIterator<AAdriftEnvironment> It(W); It; ++It) { Env = *It; break; }
		// 레벨에 직접 배치한 조명이 없을 때만 생성
		bool bHasSun = false;
		for (TActorIterator<ADirectionalLight> It(W); It; ++It) { bHasSun = true; break; }
		if (!Env && !bHasSun) Env = W->SpawnActor<AAdriftEnvironment>(AAdriftEnvironment::StaticClass(), FTransform::Identity, P);
	}
	if (!Cutscene)
	{
		Cutscene = W->SpawnActor<AAdriftCutscene>(AAdriftCutscene::StaticClass(), FTransform::Identity, P);
	}
	if (!Director)
	{
		Director = W->SpawnActor<ACreatureDirector>(ACreatureDirector::StaticClass(), FTransform::Identity, P);
		Director->Init(Island, Env);
	}
}

APawn* AAdriftGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	EnsureWorld();
	return SpawnDefaultPawnAtTransform(NewPlayer, Island->GetSpawnTransform());
}

void AAdriftGameMode::StartPlay()
{
	EnsureWorld();
	Super::StartPlay();

	// 타이틀: 노을 진 섬 주위를 도는 카메라
	Phase = EAdriftPhase::Title;
	if (Env) { Env->SetHours(17.4f); Env->bRunning = false; }
	if (AAdriftCharacter* C = Player()) C->SetControlsEnabled(false);
	Cutscene->StartOrbit(FVector::ZeroVector, 43000.f, 5500.f);
	RefreshSaveInfo();

	// 불러오기로 레벨을 다시 연 경우: 타이틀 없이 저장한 곳에서 시작
	if (UGameplayStatics::HasOption(OptionsString, TEXT("load")) && bHasSave)
	{
		StartFromSave();
		return;
	}

	// 명령줄 -skipintro : 바로 플레이 (테스트용)
	if (FParse::Param(FCommandLine::Get(), TEXT("skipintro")))
	{
		Cutscene->StopOrbit();
		if (Env) { Env->SetHours(9.f); Env->bRunning = true; }
		BeginPlaying();
	}

	// 명령줄 -autoshot=초 : 그 시간 뒤 스크린샷을 Saved/Screenshots 에 저장하고 종료 (자동 점검용)
	float ShotDelay = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("autoshot="), ShotDelay) && ShotDelay > 0.f)
	{
		FTimerHandle ShotTimer, QuitTimer;
		FTimerDelegate Shot = FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/autoshot.png"), true, false);
		});
		const bool bCave = FParse::Param(FCommandLine::Get(), TEXT("shotcave"));
		if (FParse::Param(FCommandLine::Get(), TEXT("shotzoo")))
		{
			// 생물 점검: 플레이어 앞에 종류별로 한 마리씩 세워 둔다
			FTimerHandle Zoo;
			GetWorldTimerManager().SetTimer(Zoo, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				AAdriftCharacter* C = Player();
				APlayerController* PC = GetWorld()->GetFirstPlayerController();
				if (!C || !PC || !Island) return;
				if (Env) Env->SetHours(12.f);
				const FVector L = C->GetActorLocation();
				const float Yaw = PC->GetControlRotation().Yaw;
				PC->SetControlRotation(FRotator(-6.f, Yaw, 0.f));
				const ECreatureKind Kinds[] = { ECreatureKind::Snake, ECreatureKind::Turtle, ECreatureKind::Lizard, ECreatureKind::Goat, ECreatureKind::Hollow, ECreatureKind::Dog, ECreatureKind::Boar, ECreatureKind::Hollow, ECreatureKind::Gull };
				for (int32 i = 0; i < UE_ARRAY_COUNT(Kinds); ++i)
				{
					const float A = FMath::DegreesToRadians(Yaw + (i - 4) * 11.f);
					const float D = Kinds[i] == ECreatureKind::Hollow ? 600.f : Kinds[i] == ECreatureKind::Gull ? 900.f : 480.f;
					FVector P = L + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * D;
					P.Z = Island->GroundZ(P.X, P.Y) + 110.f;
					FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
					const FRotator Face(0.f, (L - P).Rotation().Yaw, 0.f);
					if (ACreature* Cr = GetWorld()->SpawnActor<ACreature>(ACreature::StaticClass(), FTransform(Face, P), SP)) Cr->Setup(Kinds[i], Island, false);
				}
			}), FMath::Max(0.5f, ShotDelay - 3.f), false);
		}
		if (bCave)
		{
			// 동굴 점검: 입구 앞에서 한 장, 횃불 들고 안에서 한 장
			FTimerHandle Pre;
			GetWorldTimerManager().SetTimer(Pre, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				const FTransform CT = Island->GetCaveTransform();
				if (AAdriftCharacter* C = Player())
				{
					C->SetActorLocation(CT.TransformPosition(FVector(-1500.f, 0.f, 200.f)));
					if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetControlRotation(FRotator(-2.f, CT.Rotator().Yaw, 0.f));
				}
			}), FMath::Max(0.5f, ShotDelay - 4.f), false);
		}
		FTimerDelegate Turn = FTimerDelegate::CreateWeakLambda(this, [this, bCave]()
		{
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (!PC) return;
			if (bCave)
			{
				const FTransform CT = Island->GetCaveTransform();
				TArray<FVector> Pts; TArray<float> Rad; AIslandGenerator::CavePath(Pts, Rad);
				if (AAdriftCharacter* C = Player())
				{
					C->SetActorLocation(CT.TransformPosition(Pts[7] + FVector(0, 0, 120.f)));
					C->Inventory->Add(EItemId::Torch, 1);
					C->Equip(EItemId::Torch);
					const FVector Dir = CT.TransformVectorNoScale((Pts[10] - Pts[7]).GetSafeNormal());
					PC->SetControlRotation(FRotator(-5.f, Dir.Rotation().Yaw, 0.f));
				}
				if (Env) Env->SetHours(13.f);
			}
			else if (!FParse::Param(FCommandLine::Get(), TEXT("shotzoo"))) PC->SetControlRotation(PC->GetControlRotation() + FRotator(-8.f, 180.f, 0.f));
		});
		FTimerDelegate Shot2 = FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/autoshot2.png"), true, false);
		});
		FTimerHandle TurnTimer, Shot2Timer;
		GetWorldTimerManager().SetTimer(TurnTimer, Turn, ShotDelay + 1.f, false);
		GetWorldTimerManager().SetTimer(Shot2Timer, Shot2, ShotDelay + 4.f, false);
		FTimerDelegate Quit = FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->ConsoleCommand(TEXT("quit"));
		});
		GetWorldTimerManager().SetTimer(ShotTimer, Shot, ShotDelay, false);
		GetWorldTimerManager().SetTimer(QuitTimer, Quit, ShotDelay + 7.f, false);
	}
}

AAdriftCharacter* AAdriftGameMode::Player() const
{
	return Cast<AAdriftCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

float AAdriftGameMode::GetDayFactor() const { return Env ? Env->GetDayFactor() : 1.f; }
float AAdriftGameMode::GetSunHeight() const { return Env ? Env->GetSunHeight() : 0.7f; }

void AAdriftGameMode::StartNewGame()
{
	if (Phase != EAdriftPhase::Title) return;
	Phase = EAdriftPhase::Cutscene;
	Cutscene->StopOrbit();
	if (Env) { Env->SetHours(6.05f); Env->bRunning = true; }
	Cutscene->Play(BuildOpening(), [this]() { BeginPlaying(); });
}

void AAdriftGameMode::RequestSkipCutscene()
{
	if (Phase == EAdriftPhase::Title) { StartNewGame(); return; }
	if (Phase == EAdriftPhase::Cutscene) Cutscene->RequestSkip();
	if (Phase == EAdriftPhase::Dead) UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()));
}

void AAdriftGameMode::BeginPlaying()
{
	Phase = EAdriftPhase::Playing;
	AAdriftCharacter* C = Player();
	if (!C) return;
	APlayerController* PC = Cast<APlayerController>(C->GetController());
	if (PC)
	{
		PC->SetViewTarget(C);
		PC->SetControlRotation(Island->GetOutDir().Rotation());
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	C->SetActorLocation(Island->GetSpawnTransform().GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
	C->SetControlsEnabled(true);
	SetStage(0);
	C->Say(TEXT("목이 탄다. 잔해 속에 뭐라도 남아 있을지 몰라."), 5.f);
}

// ------------------------------------------------------------------ 1장 목표

void AAdriftGameMode::SetStage(int32 NewStage)
{
	Stage = NewStage;
	static const TCHAR* Texts[] =
	{
		TEXT("마실 것을 찾아라"),
		TEXT("목재 5 · 돌 3 · 섬유 3을 모아라"),
		TEXT("돌도끼를 만들어라  [Tab]"),
		TEXT("해가 지기 전에 모닥불을 피워라  [B]"),
		TEXT("바닥 · 벽 · 지붕으로 은신처를 지어라"),
		TEXT("잠자리를 만들고 첫날 밤을 버텨라"),
		TEXT("산기슭의 동굴을 찾아라  (횃불을 챙길 것)"),
		TEXT("광석을 캐 용광로에서 녹여라 · 철 무기를 만들어라"),
	};
	Objective = Texts[FMath::Clamp(Stage, 0, (int32)UE_ARRAY_COUNT(Texts) - 1)];
	if (Stage == 1) CheckGatherObjective();
}

void AAdriftGameMode::CheckGatherObjective()
{
	AAdriftCharacter* C = Player();
	if (Stage != 1 || !C) return;
	UInventoryComponent* I = C->Inventory;
	if (I->Count(EItemId::Wood) >= 5 && I->Count(EItemId::Stone) >= 3 && I->Count(EItemId::Fiber) >= 3)
	{
		C->Say(TEXT("이 정도면 도끼 하나는 만들 수 있겠다."));
		SetStage(2);
	}
}

void AAdriftGameMode::OnStoryEvent(FName Tag)
{
	if (Tag == TEXT("Suitcase") && Stage == 0) SetStage(1);
	if (Tag == TEXT("FireLit") && Stage <= 3) SetStage(FMath::Max(Stage, 4));
	if (Tag == TEXT("CaveRemains"))
	{
		if (AAdriftCharacter* C = Player()) C->Toast(TEXT("이 섬에 온 건 내가 처음이 아니다."));
		SetStage(FMath::Max(Stage, 7));
	}
}

void AAdriftGameMode::OnItemGained(EItemId Id)
{
	if (Stage == 1) CheckGatherObjective();
	if (Stage == 2 && Id == EItemId::StoneAxe)
	{
		if (AAdriftCharacter* C = Player()) C->Say(TEXT("조잡하지만 날은 섰다. 이제 나무를 벨 수 있다."));
		SetStage(3);
	}
}

void AAdriftGameMode::OnBuilt(EBuildPiece Piece)
{
	if (Stage == 4 && Piece == EBuildPiece::Roof) { if (AAdriftCharacter* C = Player()) C->Say(TEXT("비는 피할 수 있겠다. 집이라고 부르기엔 초라하지만.")); SetStage(5); }
	if (Stage == 3 && Piece == EBuildPiece::Campfire) { if (AAdriftCharacter* C = Player()) C->Say(TEXT("돌을 둘렀다. 이제 부싯돌로 불을 붙이자  [E]")); }
}

void AAdriftGameMode::TrySleep(AAdriftCharacter* Who, ABuildPiece* Bed)
{
	if (!Env || !Who || Phase != EAdriftPhase::Playing) return;
	if (Env->GetDayFactor() > 0.5f && Env->Hours > 5.f && Env->Hours < 17.f) { Who->Say(TEXT("아직 해가 높다. 할 일이 많다.")); return; }
	Phase = EAdriftPhase::Sleeping;
	SleepTimer = 0.f;
	Who->SetControlsEnabled(false);
}

void AAdriftGameMode::OnPlayerDied(const FString& Cause)
{
	if (Phase == EAdriftPhase::Dead) return;
	Phase = EAdriftPhase::Dead;
	if (AAdriftCharacter* C = Player()) C->SetControlsEnabled(false);
	if (Env) Env->bRunning = false;
	DeathText = FString::Printf(TEXT("사인: %s   ·   생존 기간: %d일 %s"), *Cause, Env ? Env->Day : 1, Env ? *Env->ClockString() : TEXT(""));
}

void AAdriftGameMode::TogglePause()
{
	if (Phase != EAdriftPhase::Playing && !bMenuPaused) return;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	bMenuPaused = !bMenuPaused;
	if (PC) PC->SetPause(bMenuPaused);
}

void AAdriftGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 동굴 입구에 다가가면 한 마디
	if (!bSawCave && Phase == EAdriftPhase::Playing && Island && UAdriftSettings::Get()->CaveMesh.ToSoftObjectPath().IsValid())
	{
		if (AAdriftCharacter* C = Player())
		{
			if (FVector::Dist2D(C->GetActorLocation(), Island->GetCaveTransform().GetLocation()) < 1600.f)
			{
				bSawCave = true;
				C->Say(C->Inventory->Count(EItemId::Torch) > 0 ? TEXT("동굴이다. 안쪽에서 찬 바람이 분다. 횃불을 들자.")
					: TEXT("동굴이다. 안은 칠흑 같다. 횃불 없이 들어가는 건 미친 짓이다."));
			}
		}
	}
	if (Phase == EAdriftPhase::Sleeping)
	{
		// 어두워졌다가 → 시간 건너뛰기 → 밝아짐
		SleepTimer += DeltaSeconds;
		SleepFade = FMath::Clamp(SleepTimer < 2.f ? SleepTimer / 2.f : SleepTimer < 3.5f ? 1.f : 1.f - (SleepTimer - 3.5f) / 2.f, 0.f, 1.f);
		if (SleepTimer >= 2.f && SleepTimer - DeltaSeconds < 2.f)
		{
			Env->SkipTo(6.3f);
			if (AAdriftCharacter* C = Player())
			{
				C->Survival->Consume(-18.f, -22.f, 15.f); // 자는 동안 배고프고 목마르다
				C->Survival->Stamina = 100.f;
				C->Survival->Warmth = FMath::Max(C->Survival->Warmth, 70.f);
			}
		}
		if (SleepTimer >= 5.5f)
		{
			Phase = EAdriftPhase::Playing;
			SleepFade = 0.f;
			if (AAdriftCharacter* C = Player())
			{
				C->SetControlsEnabled(true);
				C->Say(FString::Printf(TEXT("%d일째 아침. 아직 살아 있다."), Env->Day));
			}
			if (Stage == 5) SetStage(6);
			SaveProgress(true); // 아침마다 자동 저장
		}
	}
}

// ------------------------------------------------------------------ 오프닝 컷신

TArray<FCutShot> AAdriftGameMode::BuildOpening()
{
	const FVector B = Island->GetShorePoint();
	const FVector Out = Island->GetOutDir();
	const FVector Side(-Out.Y, Out.X, 0.f);
	const FVector Spawn = Island->GetSpawnTransform().GetLocation();
	const FVector Center = Island->GetMountainTop() * FVector(0.5f, 0.5f, 0.f) + FVector(0, 0, 2500.f);
	auto From = [&](float O, float S, float Up) { return B + Out * O * 100.f + Side * S * 100.f + FVector(0, 0, Up * 100.f - B.Z); };
	const float GroundAtSpawn = Island->GroundZ(Spawn.X, Spawn.Y);
	AAdriftCutscene* Cut = Cutscene;
	TWeakObjectPtr<AAdriftGameMode> Self(this);

	auto Sub = [](float T, float D, const TCHAR* Who, const TCHAR* Text) { FCutSub S; S.Time = T; S.Duration = D; S.Speaker = Who; S.Text = Text; return S; };
	auto Ev = [](float T, TFunction<void()> Fn, bool bAlways = false) { FCutEvent E; E.Time = T; E.Fn = MoveTemp(Fn); E.bAlways = bAlways; return E; };

	TArray<FCutShot> Shots;
	// 1. 암전 — 기내, 추락 직전
	{
		FCutShot S; S.Duration = 12.5f; S.bBlack = true;
		S.FromPos = S.ToPos = From(300, 0, 30); S.FromLook = S.ToLook = Center;
		S.Events.Add(Ev(0.8f, [Cut]() { Cut->Caption = TEXT("11월 14일  ·  남태평양 상공 11,000m\n코랄 에어 719편"); }));
		S.Events.Add(Ev(4.6f, [Cut]() { Cut->Caption.Reset(); }, true));
		S.Events.Add(Ev(11.2f, [Cut]() { Cut->FlashWhite = 1.f; }));
		S.Subs.Add(Sub(5.0f, 2.8f, TEXT("기장"), TEXT("난디 컨트롤, 코랄 719. 전기 계통 전부 나갔다. 고도 유지 불가.")));
		S.Subs.Add(Sub(7.9f, 1.6f, TEXT("기장"), TEXT("메이데이, 메이데이, 메이데이...")));
		S.Subs.Add(Sub(9.6f, 1.6f, TEXT("기장"), TEXT("진우 씨, 머리 숙여요! 지금!")));
		Shots.Add(MoveTemp(S));
	}
	// 2. 정적
	{
		FCutShot S; S.Duration = 4.f; S.bBlack = true;
		S.FromPos = S.ToPos = From(320, -40, 26); S.FromLook = S.ToLook = Center;
		S.Subs.Add(Sub(2.f, 2.f, TEXT(""), TEXT(". . .")));
		Shots.Add(MoveTemp(S));
	}
	// 3. 새벽 바다, 멀리 섬
	{
		FCutShot S; S.Duration = 10.f; S.FadeIn = 3.5f; S.Fov = 55.f;
		S.FromPos = From(340, -60, 4); S.FromLook = Center;
		S.ToPos = From(230, -25, 3); S.ToLook = Center;
		S.Subs.Add(Sub(3.5f, 3.f, TEXT("진우"), TEXT("...아직, 숨이 붙어 있다.")));
		S.Subs.Add(Sub(6.8f, 3.f, TEXT("진우"), TEXT("얼마나 떠내려온 걸까.")));
		Shots.Add(MoveTemp(S));
	}
	// 4. 섬 상공 — 타이틀
	{
		FCutShot S; S.Duration = 11.f; S.Fov = 65.f;
		S.FromPos = From(120, 90, 85); S.FromLook = Center;
		S.ToPos = From(70, 25, 40); S.ToLook = B + FVector(0, 0, 200.f);
		S.Events.Add(Ev(0.6f, [Cut]() { Cut->bTitleCard = true; }));
		S.Events.Add(Ev(4.8f, [Cut]() { Cut->bTitleCard = false; }, true));
		S.Subs.Add(Sub(6.f, 2.6f, TEXT("진우"), TEXT("지도에도 없는 섬.")));
		S.Subs.Add(Sub(8.7f, 2.3f, TEXT("진우"), TEXT("비행기는... 보이지 않는다.")));
		Shots.Add(MoveTemp(S));
	}
	// 5. 해변의 잔해
	{
		FCutShot S; S.Duration = 9.f; S.Fov = 50.f;
		S.FromPos = From(16, 14, 0) + FVector(0, 0, Island->GroundZ(B.X, B.Y) + 350.f);
		S.FromLook = From(-2, 6, 0) + FVector(0, 0, Island->GroundZ(B.X, B.Y) + 100.f);
		S.ToPos = From(5, 4, 0) + FVector(0, 0, Island->GroundZ(B.X, B.Y) + 160.f);
		S.ToLook = FVector(Spawn.X, Spawn.Y, GroundAtSpawn + 30.f);
		S.Subs.Add(Sub(1.f, 3.2f, TEXT("진우"), TEXT("찢겨나간 동체 한 조각. 그리고 나.")));
		S.Subs.Add(Sub(4.6f, 3.6f, TEXT("진우"), TEXT("기장님... 다른 사람들은?")));
		Shots.Add(MoveTemp(S));
	}
	// 6. 1인칭으로 깨어남
	{
		FCutShot S; S.Duration = 7.5f; S.Fov = 80.f; S.FadeIn = 1.2f; S.Roll = 30.f;
		S.FromPos = FVector(Spawn.X, Spawn.Y, GroundAtSpawn + 35.f);
		S.FromLook = FVector(Spawn.X, Spawn.Y, 0) + Out * 200.f + FVector(0, 0, 3000.f);
		S.ToPos = FVector(Spawn.X, Spawn.Y, GroundAtSpawn + 158.f);
		S.ToLook = FVector(Spawn.X, Spawn.Y, 0) + Out * 2000.f + FVector(0, 0, GroundAtSpawn + 140.f);
		S.Blinks = { FVector2D(1.6f, 0.6f), FVector2D(3.f, 0.9f) };
		S.Subs.Add(Sub(2.f, 2.6f, TEXT("진우"), TEXT("구조가 올 때까지 버텨야 한다.")));
		S.Subs.Add(Sub(4.8f, 2.6f, TEXT("진우"), TEXT("아니면... 내 발로 이곳을 벗어나야 한다.")));
		Shots.Add(MoveTemp(S));
	}
	return Shots;
}

// ------------------------------------------------------------------ 저장 / 불러오기

void AAdriftGameMode::ShowNote(const FString& Text)
{
	Note = Text;
	NoteTime = GetWorld()->GetRealTimeSeconds();
}

void AAdriftGameMode::RefreshSaveInfo()
{
	bHasSave = UGameplayStatics::DoesSaveGameExist(UAdriftSaveGame::Slot, 0);
	SaveSummary.Reset();
	if (!bHasSave) return;
	if (const UAdriftSaveGame* G = Cast<UAdriftSaveGame>(UGameplayStatics::LoadGameFromSlot(UAdriftSaveGame::Slot, 0)))
	{
		SaveSummary = FString::Printf(TEXT("%d일째 %02d:%02d  ·  저장 %s"), G->Day, (int32)G->Hours, (int32)(FMath::Frac(G->Hours) * 60.f), *G->SavedAt.ToString(TEXT("%m/%d %H:%M")));
	}
	else bHasSave = false;
}

bool AAdriftGameMode::SaveProgress(bool bAuto)
{
	AAdriftCharacter* C = Player();
	if (Phase != EAdriftPhase::Playing || !C || C->Survival->bDead)
	{
		if (!bAuto) ShowNote(TEXT("지금은 저장할 수 없다"));
		return false;
	}
	UAdriftSaveGame* G = Cast<UAdriftSaveGame>(UGameplayStatics::CreateSaveGameObject(UAdriftSaveGame::StaticClass()));
	G->SavedAt = FDateTime::Now();
	G->Stage = Stage;
	G->bSawCave = bSawCave;
	if (Env) { G->Day = Env->Day; G->Hours = Env->Hours; }
	G->Location = C->GetActorLocation();
	G->ViewRotation = C->GetControlRotation();
	G->Health = C->Survival->Health;
	G->Hunger = C->Survival->Hunger;
	G->Thirst = C->Survival->Thirst;
	G->Stamina = C->Survival->Stamina;
	G->Warmth = C->Survival->Warmth;
	G->Equipped = (uint8)C->Equipped;
	for (const FItemStack& S : C->Inventory->List()) { G->ItemIds.Add((uint8)S.Id); G->ItemCounts.Add(S.Count); }
	for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
	{
		if (It->IsPreview()) continue;
		FSavedPiece P;
		P.Piece = (uint8)It->Piece;
		P.Transform = It->GetActorTransform();
		P.bLit = It->IsLit();
		P.bEverLit = It->WasEverLit();
		G->Pieces.Add(P);
	}
	G->TakenPickups = TakenPickups;
	const bool bOk = UGameplayStatics::SaveGameToSlot(G, UAdriftSaveGame::Slot, 0);
	ShowNote(!bOk ? TEXT("저장에 실패했다") : bAuto ? TEXT("자동 저장됨") : TEXT("게임을 저장했다   (F9 불러오기)"));
	RefreshSaveInfo();
	return bOk;
}

void AAdriftGameMode::RequestLoad()
{
	if (!bHasSave) { ShowNote(TEXT("저장된 게임이 없다")); return; }
	if (Phase == EAdriftPhase::Title) { StartFromSave(); return; }
	// 진행 중인 세계를 버리고 레벨을 새로 연 뒤 저장 내용을 입힌다
	UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()), true, TEXT("load"));
}

void AAdriftGameMode::RequestNewGame()
{
	if (!bMenuPaused && Phase != EAdriftPhase::Dead) return;
	UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()));
}

void AAdriftGameMode::StartFromSave()
{
	Cutscene->StopOrbit();
	if (Env) Env->bRunning = true;
	BeginPlaying();
	if (!ApplySave()) ShowNote(TEXT("저장 파일을 읽지 못했다"));
}

bool AAdriftGameMode::ApplySave()
{
	UAdriftSaveGame* G = Cast<UAdriftSaveGame>(UGameplayStatics::LoadGameFromSlot(UAdriftSaveGame::Slot, 0));
	AAdriftCharacter* C = Player();
	if (!G || !C) return false;
	UWorld* W = GetWorld();

	bSawCave = G->bSawCave;
	SetStage(G->Stage);
	if (Env) { Env->Day = G->Day; Env->SetHours(G->Hours); }

	C->SetActorLocation(G->Location, false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* PC = Cast<APlayerController>(C->GetController())) PC->SetControlRotation(G->ViewRotation);
	USurvivalComponent* S = C->Survival;
	S->Health = G->Health; S->Hunger = G->Hunger; S->Thirst = G->Thirst; S->Stamina = G->Stamina; S->Warmth = G->Warmth;
	TArray<FItemStack> Items;
	for (int32 i = 0; i < G->ItemIds.Num() && i < G->ItemCounts.Num(); ++i)
	{
		FItemStack St; St.Id = (EItemId)G->ItemIds[i]; St.Count = G->ItemCounts[i];
		Items.Add(St);
	}
	C->Inventory->Restore(Items);
	const EItemId Eq = (EItemId)G->Equipped;
	C->Equip(Eq != EItemId::None && C->Inventory->Count(Eq) > 0 ? Eq : EItemId::None);

	// 건축물 다시 세우기
	for (TActorIterator<ABuildPiece> It(W); It; ++It) if (!It->IsPreview()) It->Destroy();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FSavedPiece& P : G->Pieces)
	{
		if (P.Piece >= (uint8)EBuildPiece::Count) continue;
		if (ABuildPiece* B = W->SpawnActor<ABuildPiece>(ABuildPiece::StaticClass(), P.Transform, SP))
		{
			B->Build((EBuildPiece)P.Piece, false);
			B->RestoreLit(P.bLit, P.bEverLit);
		}
	}

	// 이미 주운 물건 치우기 (섬은 같은 시드로 똑같이 생성된다)
	TakenPickups = G->TakenPickups;
	for (TActorIterator<APickupItem> It(W); It; ++It)
	{
		for (const FVector& T : TakenPickups)
		{
			if (FVector::DistSquared(It->Home, T) < FMath::Square(40.f)) { It->Destroy(); break; }
		}
	}

	C->Say(FString::Printf(TEXT("%d일째. 다시 정신을 차렸다."), G->Day), 3.5f);
	ShowNote(TEXT("저장한 곳에서 이어서 시작"));
	return true;
}

bool AAdriftGameMode::GetCaveMarker(FVector& OutLoc) const
{
	if (!Island || bSawCave || !UAdriftSettings::Get()->CaveMesh.ToSoftObjectPath().IsValid()) return false;
	OutLoc = Island->GetCaveTransform().TransformPosition(FVector(-600.f, 0.f, 250.f)); // 입구 바로 앞
	return true;
}
