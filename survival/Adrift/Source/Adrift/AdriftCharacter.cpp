#include "AdriftCharacter.h"
#include "IslandGenerator.h"
#include "ArrowProjectile.h"
#include "Creature.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "AdriftGameMode.h"
#include "AdriftInteractable.h"
#include "AdriftSettings.h"
#include "BuildComponent.h"
#include "BuildPiece.h"
#include "InventoryComponent.h"
#include "ResourceNode.h"
#include "SurvivalComponent.h"

AAdriftCharacter::AAdriftCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	BaseEyeHeight = 70.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.f);
	// 영화 같은 화면: 약간의 비네팅·필름 그레인
	Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
	Camera->PostProcessSettings.VignetteIntensity = 0.45f;
	Camera->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	Camera->PostProcessSettings.FilmGrainIntensity = 0.12f;

	HandRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HandRoot"));
	HandRoot->SetupAttachment(Camera);
	HandRoot->SetRelativeLocation(FVector(45.f, 22.f, -28.f));

	ToolHandle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToolHandle"));
	ToolHandle->SetupAttachment(HandRoot);
	ToolHandle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ToolHandle->SetCastShadow(false);
	ToolHandle->SetRelativeRotation(FRotator(-20.f, 0.f, 10.f));

	ToolHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToolHead"));
	ToolHead->SetupAttachment(ToolHandle);
	ToolHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ToolHead->SetCastShadow(false);

	TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
	TorchLight->SetupAttachment(HandRoot);
	TorchLight->SetRelativeLocation(FVector(35.f, -10.f, 75.f)); // 불꽃보다 앞·위 (화면이 하얗게 타지 않게)
	TorchLight->SetLightColor(FLinearColor(1.f, 0.6f, 0.28f));
	TorchLight->SetIntensityUnits(ELightUnits::Candelas);
	TorchLight->SetIntensity(160.f);
	TorchLight->SetAttenuationRadius(1600.f);
	TorchLight->SetVisibility(false);

	Survival = CreateDefaultSubobject<USurvivalComponent>(TEXT("Survival"));
	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
	Builder = CreateDefaultSubobject<UBuildComponent>(TEXT("Builder"));

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 320.f;
	M->JumpZVelocity = 420.f;
	M->AirControl = 0.15f;
	M->BrakingDecelerationWalking = 1600.f;
	M->GroundFriction = 8.f;
	M->MaxFlySpeed = 170.f;
	M->BrakingDecelerationFlying = 400.f;
	M->SetWalkableFloorAngle(48.f);
	M->MaxStepHeight = 40.f;
	bUseControllerRotationYaw = true;
}

void AAdriftCharacter::BeginPlay()
{
	Super::BeginPlay();
	RefreshToolVisual();
	Survival->OnThought.AddWeakLambda(this, [this](const FString& T) { Say(T); });
	Survival->OnDeath.AddWeakLambda(this, [this](const FString& Cause)
	{
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnPlayerDied(Cause);
	});
	Inventory->OnItemAdded.AddWeakLambda(this, [this](EItemId Id, int32 N)
	{
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnItemGained(Id);
	});
	Inventory->OnCrafted.AddWeakLambda(this, [this](EItemId Id)
	{
		if (AdriftDB::Item(Id).bTool) Equip(Id);
		if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->OnItemGained(Id);
	});
}

// ------------------------------------------------------------------ 입력

UInputAction* AAdriftCharacter::MakeAction(const TCHAR* Name, int32 ValueType)
{
	UInputAction* A = NewObject<UInputAction>(this, Name);
	A->ValueType = ValueType == 2 ? EInputActionValueType::Axis2D : ValueType == 1 ? EInputActionValueType::Axis1D : EInputActionValueType::Boolean;
	return A;
}

void AAdriftCharacter::MapKey(UInputAction* Action, const FKey& Key, bool bNegate, bool bSwizzle)
{
	FEnhancedActionKeyMapping& Map = Mapping->MapKey(Action, Key);
	if (bSwizzle)
	{
		UInputModifierSwizzleAxis* Sw = NewObject<UInputModifierSwizzleAxis>(Mapping);
		Sw->Order = EInputAxisSwizzle::YXZ;
		Map.Modifiers.Add(Sw);
	}
	if (bNegate)
	{
		Map.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
	}
}

void AAdriftCharacter::CreateInput()
{
	if (Mapping) return;
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Adrift"));

	IA_Move = MakeAction(TEXT("IA_Move"), 2);
	MapKey(IA_Move, EKeys::W, false, true);
	MapKey(IA_Move, EKeys::S, true, true);
	MapKey(IA_Move, EKeys::D);
	MapKey(IA_Move, EKeys::A, true);

	IA_Look = MakeAction(TEXT("IA_Look"), 2);
	{
		FEnhancedActionKeyMapping& Map = Mapping->MapKey(IA_Look, EKeys::Mouse2D);
		UInputModifierNegate* N = NewObject<UInputModifierNegate>(Mapping);
		N->bX = false; N->bY = true; N->bZ = false;
		Map.Modifiers.Add(N);
	}

	IA_Jump = MakeAction(TEXT("IA_Jump"), 0);          MapKey(IA_Jump, EKeys::SpaceBar);
	IA_Sprint = MakeAction(TEXT("IA_Sprint"), 0);      MapKey(IA_Sprint, EKeys::LeftShift);
	IA_Interact = MakeAction(TEXT("IA_Interact"), 0);  MapKey(IA_Interact, EKeys::E);
	IA_Primary = MakeAction(TEXT("IA_Primary"), 0);    MapKey(IA_Primary, EKeys::LeftMouseButton);
	IA_Secondary = MakeAction(TEXT("IA_Secondary"), 0); MapKey(IA_Secondary, EKeys::RightMouseButton);
	IA_Build = MakeAction(TEXT("IA_Build"), 0);        MapKey(IA_Build, EKeys::B);
	IA_Rotate = MakeAction(TEXT("IA_Rotate"), 0);      MapKey(IA_Rotate, EKeys::R);
	IA_Demolish = MakeAction(TEXT("IA_Demolish"), 0);  MapKey(IA_Demolish, EKeys::X);
	IA_Craft = MakeAction(TEXT("IA_Craft"), 0);        MapKey(IA_Craft, EKeys::Tab); MapKey(IA_Craft, EKeys::C);
	IA_Wheel = MakeAction(TEXT("IA_Wheel"), 1);        MapKey(IA_Wheel, EKeys::MouseWheelAxis);
	IA_Use = MakeAction(TEXT("IA_Use"), 0);            MapKey(IA_Use, EKeys::F);
	IA_Skip = MakeAction(TEXT("IA_Skip"), 0);          MapKey(IA_Skip, EKeys::Enter);
	IA_Pause = MakeAction(TEXT("IA_Pause"), 0);        MapKey(IA_Pause, EKeys::P); MapKey(IA_Pause, EKeys::Escape);
	IA_Pause->bTriggerWhenPaused = true; // 일시정지 중에도 해제 가능
	IA_Save = MakeAction(TEXT("IA_Save"), 0);          MapKey(IA_Save, EKeys::F5);
	IA_Load = MakeAction(TEXT("IA_Load"), 0);          MapKey(IA_Load, EKeys::F9);
	IA_Continue = MakeAction(TEXT("IA_Continue"), 0);  MapKey(IA_Continue, EKeys::L); // 타이틀 · 사망 화면 전용
	IA_NewGame = MakeAction(TEXT("IA_NewGame"), 0);    MapKey(IA_NewGame, EKeys::N);
	IA_Help = MakeAction(TEXT("IA_Help"), 0);          MapKey(IA_Help, EKeys::H); MapKey(IA_Help, EKeys::F1);
	IA_Save->bTriggerWhenPaused = IA_Load->bTriggerWhenPaused = IA_NewGame->bTriggerWhenPaused = true;

	const FKey SlotKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 i = 0; i < UE_ARRAY_COUNT(SlotKeys); ++i)
	{
		UInputAction* A = MakeAction(*FString::Printf(TEXT("IA_Slot%d"), i + 1), 0);
		MapKey(A, SlotKeys[i]);
		IA_Slots.Add(A);
	}
}

void AAdriftCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	CreateInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->ClearAllMappings();
			Sub->AddMappingContext(Mapping, 0);
		}
	}

	UEnhancedInputComponent* In = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	In->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AAdriftCharacter::OnMove);
	In->BindAction(IA_Move, ETriggerEvent::Completed, this, &AAdriftCharacter::OnMoveStop);
	In->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AAdriftCharacter::OnLook);
	In->BindAction(IA_Jump, ETriggerEvent::Started, this, &AAdriftCharacter::OnJump);
	In->BindAction(IA_Sprint, ETriggerEvent::Started, this, &AAdriftCharacter::OnSprint);
	In->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &AAdriftCharacter::OnSprintStop);
	In->BindAction(IA_Interact, ETriggerEvent::Started, this, &AAdriftCharacter::OnInteract);
	In->BindAction(IA_Primary, ETriggerEvent::Started, this, &AAdriftCharacter::OnPrimary);
	In->BindAction(IA_Secondary, ETriggerEvent::Started, this, &AAdriftCharacter::OnSecondary);
	In->BindAction(IA_Build, ETriggerEvent::Started, this, &AAdriftCharacter::OnBuild);
	In->BindAction(IA_Rotate, ETriggerEvent::Started, this, &AAdriftCharacter::OnRotate);
	In->BindAction(IA_Demolish, ETriggerEvent::Started, this, &AAdriftCharacter::OnDemolish);
	In->BindAction(IA_Craft, ETriggerEvent::Started, this, &AAdriftCharacter::OnCraft);
	In->BindAction(IA_Wheel, ETriggerEvent::Triggered, this, &AAdriftCharacter::OnWheel);
	In->BindAction(IA_Use, ETriggerEvent::Started, this, &AAdriftCharacter::OnUse);
	In->BindAction(IA_Skip, ETriggerEvent::Started, this, &AAdriftCharacter::OnSkip);
	In->BindAction(IA_Pause, ETriggerEvent::Started, this, &AAdriftCharacter::OnPause);
	In->BindActionValueLambda(IA_Save, ETriggerEvent::Started, [this](const FInputActionValue&) { if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->SaveProgress(); });
	In->BindActionValueLambda(IA_Load, ETriggerEvent::Started, [this](const FInputActionValue&) { if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->RequestLoad(); });
	In->BindActionValueLambda(IA_Continue, ETriggerEvent::Started, [this](const FInputActionValue&)
	{
		AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>();
		if (GM && (GM->GetPhase() == EAdriftPhase::Title || GM->GetPhase() == EAdriftPhase::Dead)) GM->RequestLoad();
	});
	In->BindActionValueLambda(IA_Help, ETriggerEvent::Started, [this](const FInputActionValue&) { bShowKeys = !bShowKeys; });
	In->BindActionValueLambda(IA_NewGame, ETriggerEvent::Started, [this](const FInputActionValue&) { if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->RequestNewGame(); });
	for (int32 i = 0; i < IA_Slots.Num(); ++i)
	{
		In->BindActionValueLambda(IA_Slots[i], ETriggerEvent::Started, [this, i](const FInputActionValue&) { OnSlot(i); });
	}
}

void AAdriftCharacter::SetControlsEnabled(bool bEnabled)
{
	bControlsEnabled = bEnabled;
	if (!bEnabled)
	{
		ForwardInput = 0.f;
		bSprintHeld = false;
		if (Builder->IsActive()) Builder->Toggle();
		bCraftMenu = false;
	}
}

void AAdriftCharacter::OnMove(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	const FVector2D In = V.Get<FVector2D>();
	ForwardInput = In.Y;
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), In.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), In.X);
}

void AAdriftCharacter::OnMoveStop(const FInputActionValue& V) { ForwardInput = 0.f; }

void AAdriftCharacter::OnLook(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	const FVector2D In = V.Get<FVector2D>();
	AddControllerYawInput(In.X * 0.5f);
	AddControllerPitchInput(In.Y * 0.5f);
}

void AAdriftCharacter::OnJump(const FInputActionValue& V)
{
	if (!bControlsEnabled || bSwimming) return;
	if (GetCharacterMovement()->IsMovingOnGround() && Survival->TrySpendStamina(7.f)) Jump();
}

void AAdriftCharacter::OnSprint(const FInputActionValue& V) { bSprintHeld = true; }
void AAdriftCharacter::OnSprintStop(const FInputActionValue& V) { bSprintHeld = false; }

void AAdriftCharacter::OnInteract(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	AActor* A = FocusActor.Get();
	if (IAdriftInteractable* I = Cast<IAdriftInteractable>(A))
	{
		if (I->CanInteract(this)) { I->Interact(this); return; }
	}
	// 물가: 바닷물 마시기 (갈증 악화)
	if (bSwimming || (GetActorLocation().Z - 88.f) < AAdriftGameMode::SeaLevelZ + 40.f)
	{
		Survival->Consume(0.f, -8.f, -2.f);
		Say(TEXT("짜다. 마실수록 목이 더 타들어간다. 바보 같은 짓이다."));
	}
}

void AAdriftCharacter::OnPrimary(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	if (bCraftMenu) { CraftSelected(); return; }
	if (Builder->IsActive())
	{
		if (!Builder->TryPlace() && !Builder->GetReason().IsEmpty()) Say(Builder->GetReason(), 2.f);
		return;
	}
	Swing();
}

void AAdriftCharacter::CraftSelected()
{
	const TArray<FRecipe>& R = AdriftDB::Recipes();
	if (!R.IsValidIndex(CraftIndex)) return;
	if (Inventory->Craft(R[CraftIndex], bNearFire, bNearBench, bNearFurnace))
	{
		PlayFeedback(EFeedback::Craft);
		Toast(FString::Printf(TEXT("제작: %s"), *AdriftDB::Item(R[CraftIndex].Output).Name.ToString()));
	}
	else
	{
		Say(R[CraftIndex].bNeedsFire && !bNearFire ? TEXT("불 가까이에서 해야 한다.")
			: R[CraftIndex].bNeedsBench && !bNearBench ? TEXT("작업대가 있어야 다듬을 수 있다.")
			: R[CraftIndex].bNeedsFurnace && !bNearFurnace ? TEXT("광석을 녹이려면 용광로가 있어야 한다.") : TEXT("재료가 부족하다."), 2.5f);
	}
}

void AAdriftCharacter::OnSecondary(const FInputActionValue& V)
{
	if (Builder->IsActive()) Builder->Toggle();
	else if (bCraftMenu) bCraftMenu = false;
}

void AAdriftCharacter::OnBuild(const FInputActionValue& V)
{
	if (!bControlsEnabled || bSwimming) return;
	bCraftMenu = false;
	Builder->Toggle();
}

void AAdriftCharacter::OnRotate(const FInputActionValue& V) { if (Builder->IsActive()) Builder->RotatePiece(); }
void AAdriftCharacter::OnDemolish(const FInputActionValue& V) { if (bControlsEnabled && Builder->IsActive()) Builder->TryDemolish(); }

void AAdriftCharacter::OnCraft(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	if (Builder->IsActive()) Builder->Toggle();
	bCraftMenu = !bCraftMenu;
}

void AAdriftCharacter::OnWheel(const FInputActionValue& V)
{
	const int32 Dir = V.Get<float>() > 0.f ? -1 : 1;
	if (bCraftMenu)
	{
		const int32 N = AdriftDB::Recipes().Num();
		CraftIndex = (CraftIndex + Dir + N) % N;
	}
	else if (Builder->IsActive())
	{
		Builder->Cycle(Dir);
	}
	else
	{
		// 도구 순환
		static const EItemId Order[] = { EItemId::None, EItemId::StoneAxe, EItemId::StonePick, EItemId::Spear, EItemId::Torch };
		int32 Cur = 0;
		for (int32 i = 0; i < 5; ++i) if (Order[i] == Equipped) Cur = i;
		for (int32 k = 1; k <= 5; ++k)
		{
			const EItemId Next = Order[(Cur + Dir * k + 50) % 5];
			if (Next == EItemId::None || Inventory->Count(Next) > 0) { Equip(Next); break; }
		}
	}
}

void AAdriftCharacter::OnSlot(int32 Index)
{
	if (!bControlsEnabled) return;
	// 제작창이 열려 있으면 숫자 = 그 번호의 제작법을 바로 제작
	if (bCraftMenu)
	{
		const int32 I = (CraftIndex / 9) * 9 + Index;
		if (AdriftDB::Recipes().IsValidIndex(I)) { CraftIndex = I; CraftSelected(); }
		return;
	}
	if (Builder->IsActive()) { Builder->Select((EBuildPiece)FMath::Min(Index, (int32)EBuildPiece::Count - 1)); return; }
	auto Has = [this](EItemId Id) { return Inventory->Count(Id); };
	EItemId Want = EItemId::None;
	const TCHAR* Missing = nullptr;
	switch (Index)
	{
	case 0: Equip(EItemId::None); return;
	case 1: Want = AdriftDB::BestTool(EToolKind::Axe, Has); Missing = TEXT("도끼가 없다."); break;
	case 2: Want = AdriftDB::BestTool(EToolKind::Pick, Has); Missing = TEXT("곡괭이가 없다."); break;
	case 3:
	{
		// 근접 무기: 누를 때마다 가진 무기를 돌아가며
		TArray<EItemId> Own;
		for (EItemId W : AdriftDB::MeleeWeapons()) if (Has(W) > 0) Own.Add(W);
		if (Own.Num() == 0) { Say(TEXT("무기가 없다. 창이나 곤봉이라도 만들자."), 2.f); return; }
		const int32 Cur = Own.Find(Equipped);
		Want = Cur == INDEX_NONE ? Own.Last() : Own[(Cur + 1) % Own.Num()];
		break;
	}
	case 4: Want = Has(EItemId::Torch) > 0 ? EItemId::Torch : EItemId::None; Missing = TEXT("횃불이 없다."); break;
	case 5: Want = AdriftDB::BestTool(EToolKind::Shovel, Has); Missing = TEXT("삽이 없다."); break;
	case 6:
	{
		// 활 ↔ 석궁: 둘 다 있으면 누를 때마다 바꾼다
		const bool bB = Has(EItemId::Bow) > 0, bX = Has(EItemId::Crossbow) > 0;
		Want = (bB && bX) ? (Equipped == EItemId::Crossbow ? EItemId::Bow : EItemId::Crossbow) : bX ? EItemId::Crossbow : bB ? EItemId::Bow : EItemId::None;
		Missing = TEXT("활이 없다.");
		break;
	}
	default: return;
	}
	if (Want != EItemId::None)
	{
		Equip(Want);
		if (Index >= 1 && Index != 4) Toast(AdriftDB::Item(Want).Name.ToString());
		if (AdriftDB::Item(Want).Kind == EToolKind::Bow && Has(EItemId::Arrow) <= 0) Say(TEXT("화살이 없다. 작업대에서 만들자."), 2.f);
	}
	else if (Missing) Say(Missing, 2.f);
}

void AAdriftCharacter::OnUse(const FInputActionValue& V)
{
	if (!bControlsEnabled) return;
	// 상황에 맞는 소모품 사용: 다쳤으면 붕대, 목마르면 물, 아니면 코코넛
	EItemId Pick = EItemId::None;
	if (Survival->Health < 45.f && Inventory->Count(EItemId::MedKit) > 0) Pick = EItemId::MedKit;
	else if (Survival->Health < 70.f && Inventory->Count(EItemId::Bandage) > 0) Pick = EItemId::Bandage;
	else if ((Survival->Hunger < 70.f || Survival->Thirst < 70.f) && Inventory->Count(EItemId::MeatStew) > 0) Pick = EItemId::MeatStew;
	else if (Survival->Thirst < 80.f && Inventory->Count(EItemId::Waterskin) > 0) Pick = EItemId::Waterskin;
	else if (Survival->Hunger < 85.f && Inventory->Count(EItemId::CookedMeat) > 0) Pick = EItemId::CookedMeat;
	else if (Survival->Hunger < 85.f && Inventory->Count(EItemId::Jerky) > 0) Pick = EItemId::Jerky;
	else if (Inventory->Count(EItemId::Coconut) > 0) Pick = EItemId::Coconut;
	else if (Inventory->Count(EItemId::RawMeat) > 0) Pick = EItemId::RawMeat;
	if (Pick == EItemId::None) { Say(TEXT("먹을 것도, 마실 것도 없다."), 2.f); return; }
	const FItemDef& D = AdriftDB::Item(Pick);
	Inventory->Remove(Pick, 1);
	Survival->Consume(D.Food, D.Water, D.Heal);
	PlayFeedback(EFeedback::Eat);
	Say(Pick == EItemId::Coconut ? TEXT("돌에 내리쳐 깨뜨렸다. 미지근한 즙이 목을 적신다.")
		: Pick == EItemId::Waterskin ? TEXT("끓여 식힌 물. 이 섬에서 가장 귀한 것.")
		: TEXT("상처를 단단히 동여맸다."), 3.f);
}

void AAdriftCharacter::OnSkip(const FInputActionValue& V)
{
	if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->RequestSkipCutscene();
}

void AAdriftCharacter::OnPause(const FInputActionValue& V)
{
	if (AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>()) GM->TogglePause();
}

// ------------------------------------------------------------------ 도구

void AAdriftCharacter::Equip(EItemId Item)
{
	Equipped = Item;
	RefreshToolVisual();
}

void AAdriftCharacter::RefreshToolVisual()
{
	const bool bHas = Equipped != EItemId::None;
	ToolHandle->SetVisibility(bHas, true);
	TorchLight->SetVisibility(Equipped == EItemId::Torch);
	if (!bHas) return;

	// 생성기가 만든 도구 메시 (손잡이 아래 끝이 원점, +Z 방향으로 뻗음)
	// 전용 모델이 아직 없는 무기는 닮은 모델을 빌려 쓴다
	EItemId Look = Equipped;
	switch (Equipped)
	{
	case EItemId::CopperSpear: Look = EItemId::IronSpear; break;
	case EItemId::CopperSword: case EItemId::IronSword: Look = EItemId::Machete; break;
	case EItemId::WarHammer: Look = EItemId::IronPick; break;
	case EItemId::Crossbow: Look = EItemId::Bow; break;
	case EItemId::IronShovel: Look = EItemId::Shovel; break;
	case EItemId::StoneKnife: Look = EItemId::FlintKnife; break;
	default: break;
	}
	const FString Key = TEXT("Tool_") + StaticEnum<EItemId>()->GetNameStringByValue((int64)Look);
	if (UStaticMesh* Real = UAdriftSettings::Part(*Key))
	{
		ToolHandle->SetStaticMesh(Real);
		ToolHandle->EmptyOverrideMaterials();
		ToolHandle->SetRelativeScale3D(FVector(1.f));
		ToolHandle->SetRelativeLocation(FVector(0.f, 0.f, -18.f));
		ToolHead->SetStaticMesh(nullptr);
		return;
	}
	ToolHandle->SetRelativeLocation(FVector::ZeroVector);
	ToolHandle->SetStaticMesh(AdriftAssets::Cylinder());
	ToolHandle->SetRelativeScale3D(FVector(0.035f, 0.035f, 0.55f));
	ToolHandle->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.28f, 0.18f, 0.09f)));
	// 머리 부분은 손잡이 스케일의 역수를 곱해 실제 크기로
	const FVector Inv(1.f / 0.035f, 1.f / 0.035f, 1.f / 0.55f);
	switch (Equipped)
	{
	case EItemId::StoneAxe:
	case EItemId::CopperAxe:
	case EItemId::IronAxe:
	case EItemId::Machete:
	case EItemId::CopperSword:
	case EItemId::IronSword:
	case EItemId::IronShovel:
	case EItemId::Shovel:
		ToolHead->SetStaticMesh(AdriftAssets::Cube());
		ToolHead->SetRelativeScale3D(FVector(0.16f, 0.05f, 0.1f) * Inv);
		ToolHead->SetRelativeLocation(FVector(140.f, 0.f, 45.f)); // 손잡이 로컬 공간(스케일 적용 전) 기준
		ToolHead->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.2f, 0.2f, 0.2f)));
		break;
	case EItemId::StonePick:
	case EItemId::CopperPick:
	case EItemId::IronPick:
	case EItemId::Club:
	case EItemId::WarHammer:
	case EItemId::Crossbow:
	case EItemId::Bow:
		ToolHead->SetStaticMesh(AdriftAssets::Cube());
		ToolHead->SetRelativeScale3D(FVector(0.3f, 0.04f, 0.05f) * Inv);
		ToolHead->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
		ToolHead->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.25f, 0.24f, 0.22f)));
		break;
	case EItemId::Spear:
	case EItemId::IronSpear:
	case EItemId::BoneSpear:
	case EItemId::CopperSpear:
	case EItemId::StoneKnife:
	case EItemId::FlintKnife:
		ToolHead->SetStaticMesh(AdriftAssets::Cone());
		ToolHead->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.14f) * Inv);
		ToolHead->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
		ToolHead->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.05f, 0.05f, 0.06f)));
		break;
	case EItemId::Torch:
		ToolHead->SetStaticMesh(AdriftAssets::Sphere());
		ToolHead->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.1f) * Inv);
		ToolHead->SetRelativeLocation(FVector(0.f, 0.f, 48.f));
		ToolHead->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.06f, 0.035f, 0.02f))); // 그을린 횃불 머리
		break;
	default:
		ToolHead->SetStaticMesh(nullptr);
		break;
	}
}

void AAdriftCharacter::Swing()
{
	if (SwingCooldown > 0.f || bSwimming) return;
	if (!Survival->TrySpendStamina(5.f)) { Say(TEXT("숨이 차서 팔이 올라가지 않는다."), 2.f); return; }
	SwingCooldown = AdriftDB::Item(Equipped).Cooldown;
	if (AdriftDB::Item(Equipped).Kind == EToolKind::Bow) { FireArrow(); return; }
	SwingAnim = 1.f;
	PlayFeedback(EFeedback::Swing);
	GetWorldTimerManager().SetTimer(SwingHitTimer, this, &AAdriftCharacter::ApplySwingHit, 0.22f, false);
}

void AAdriftCharacter::ApplySwingHit()
{
	FVector Eye; FRotator Rot;
	GetActorEyesViewPoint(Eye, Rot);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Swing), false, this);
	const FItemDef& D = AdriftDB::Item(Equipped);
	if (GetWorld()->SweepSingleByChannel(Hit, Eye, Eye + Rot.Vector() * D.Reach, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(14.f), Q))
	{
		if (ACreature* Cr = Cast<ACreature>(Hit.GetActor()))
		{
			if (!Cr->IsDead())
			{
				Cr->TakeHit(D.Damage * FMath::FRandRange(0.9f, 1.1f), this, Hit.ImpactPoint);
				PlayFeedback(EFeedback::Chop, Hit.ImpactPoint);
			}
		}
		else if (AResourceNode* R = Cast<AResourceNode>(Hit.GetActor()))
		{
			R->Hit(this, Equipped, Hit.ImpactPoint);
		}
		else if (D.Kind == EToolKind::Shovel && Hit.ImpactNormal.Z > 0.55f)
		{
			Dig(Hit);
		}
	}
}

void AAdriftCharacter::UpdateToolPose(float DeltaSeconds)
{
	SwingCooldown = FMath::Max(0.f, SwingCooldown - DeltaSeconds);
	HurtFlash = FMath::Max(0.f, HurtFlash - DeltaSeconds * 1.8f);
	SwingAnim = FMath::Max(0.f, SwingAnim - DeltaSeconds * 2.6f);
	// 내려치기: 빠르게 내려갔다가 천천히 복귀
	const float T = 1.f - SwingAnim;
	const float Arc = SwingAnim > 0.f ? FMath::Sin(FMath::Min(T * 2.2f, 1.f) * PI) * (T < 0.45f ? 1.f : 0.6f) : 0.f;
	const FVector2D Vel(GetVelocity().X, GetVelocity().Y);
	const float BobX = FMath::Sin(BobTime) * 1.2f * FMath::Min(Vel.Size() / 320.f, 1.5f);
	const float BobZ = FMath::Abs(FMath::Cos(BobTime)) * 1.0f * FMath::Min(Vel.Size() / 320.f, 1.5f);
	HandRoot->SetRelativeLocation(FVector(45.f + Arc * 10.f, 22.f - Arc * 6.f + BobX, -28.f - Arc * 8.f + BobZ));
	HandRoot->SetRelativeRotation(FRotator(-Arc * 75.f, -Arc * 15.f, 0.f));

	if (Equipped == EItemId::Torch)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		TorchLight->SetIntensity(160.f * (0.85f + 0.1f * FMath::Sin(Time * 14.f) + 0.05f * FMath::Sin(Time * 31.f)));
	}
}

// ------------------------------------------------------------------ 갱신

void AAdriftCharacter::GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	OutLocation = Camera->GetComponentLocation();
	OutRotation = GetControlRotation();
}

void AAdriftCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Survival->bDead) return;

	UpdateWater(DeltaSeconds);

	UCharacterMovementComponent* M = GetCharacterMovement();
	const bool bGround = M->IsMovingOnGround();
	const float Speed2D = FVector2D(GetVelocity().X, GetVelocity().Y).Size();
	const bool bSprint = bControlsEnabled && bSprintHeld && ForwardInput > 0.1f && bGround && !bSwimming && Survival->Stamina > 2.f;

	float Walk = bSprint ? 620.f : 320.f;
	if (Survival->Hunger <= 0.f || Survival->Thirst <= 0.f) Walk *= 0.75f;
	if (Survival->Health < 25.f) Walk *= 0.8f;
	if (Builder->IsActive()) Walk = FMath::Min(Walk, 320.f);
	M->MaxWalkSpeed = Walk;

	Survival->bSprinting = bSprint && Speed2D > 200.f;
	Survival->bSwimming = bSwimming;
	Survival->bMoving = Speed2D > 30.f;

	// 헤드밥 + 발소리 타이밍
	if ((bGround || bSwimming) && Speed2D > 30.f)
	{
		BobTime += DeltaSeconds * (bSwimming ? 3.f : bSprint ? 11.f : 8.f);
		StepAccum += Speed2D * DeltaSeconds;
		const float Stride = bSwimming ? 180.f : bSprint ? 160.f : 105.f;
		if (StepAccum > Stride) StepAccum = 0.f;
	}
	const float BobAmt = bSwimming ? 4.f : bSprint ? 3.f : 1.6f;
	const float WaveZ = bSwimming ? FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3f) * 6.f : 0.f;
	Camera->SetRelativeLocation(FVector(0.f, FMath::Cos(BobTime) * BobAmt * 0.5f, 70.f + FMath::Sin(BobTime * 2.f) * BobAmt * (Speed2D > 30.f ? 1.f : 0.f) + WaveZ));

	UpdateToolPose(DeltaSeconds);
	UpdateFocus();

	EnvTimer -= DeltaSeconds;
	if (EnvTimer <= 0.f) { EnvTimer = 0.5f; UpdateEnvironment(); }

	if (ThoughtTimeLeft > 0.f) ThoughtTimeLeft -= DeltaSeconds;
	for (int32 i = Toasts.Num() - 1; i >= 0; --i)
	{
		Toasts[i].Value -= DeltaSeconds;
		if (Toasts[i].Value <= 0.f) Toasts.RemoveAt(i);
	}
}

void AAdriftCharacter::UpdateWater(float DeltaSeconds)
{
	const float Sea = AAdriftGameMode::SeaLevelZ;
	const FVector P = GetActorLocation();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(WaterDepth), false, this);
	float GroundZ = P.Z - 1000.f;
	if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 50.f), P - FVector(0, 0, 3000.f), ECC_WorldStatic, Q)) GroundZ = H.ImpactPoint.Z;
	const float Depth = Sea - GroundZ;

	UCharacterMovementComponent* M = GetCharacterMovement();
	if (!bSwimming && Depth > 145.f && P.Z - 88.f < Sea + 10.f)
	{
		bSwimming = true;
		M->SetMovementMode(MOVE_Flying);
		if (Builder->IsActive()) Builder->Toggle();
	}
	else if (bSwimming && Depth < 125.f)
	{
		bSwimming = false;
		M->SetMovementMode(MOVE_Walking);
	}

	if (bSwimming)
	{
		// 수면에 떠 있도록 높이를 부드럽게 맞춘다 (눈이 수면 위 약 25cm)
		const float TargetZ = Sea + 88.f - 70.f + 25.f;
		FVector NewP = P;
		NewP.Z = FMath::FInterpTo(P.Z, TargetZ, DeltaSeconds, 3.f);
		SetActorLocation(NewP, true);
		M->Velocity.Z = 0.f;
	}
}

void AAdriftCharacter::UpdateFocus()
{
	FocusActor = nullptr;
	FocusPrompt.Reset();
	AimCreature = nullptr;
	if (!bControlsEnabled || Builder->IsActive() || bCraftMenu) return;

	FVector Eye; FRotator Rot;
	GetActorEyesViewPoint(Eye, Rot);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Focus), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Rot.Vector() * 320.f, ECC_Visibility, Q)) return;

	AActor* A = Hit.GetActor();
	if (ACreature* Cr = Cast<ACreature>(A)) { if (!Cr->IsDead()) { AimCreature = Cr; return; } }
	if (IAdriftInteractable* I = Cast<IAdriftInteractable>(A))
	{
		if (I->CanInteract(this))
		{
			FocusActor = A;
			FocusPrompt = I->GetInteractPrompt(this).ToString() + TEXT("   [E]");
			return;
		}
	}
	if (AResourceNode* R = Cast<AResourceNode>(A))
	{
		if (!R->IsDepleted() && Hit.Distance < 260.f)
		{
			FocusActor = A;
			FocusPrompt = R->DescribeFor(Equipped).ToString() + TEXT("   [좌클릭]");
		}
	}
}

void AAdriftCharacter::UpdateEnvironment()
{
	// 근처에 켜진 모닥불?
	bNearFire = false;
	bNearBench = false;
	bNearFurnace = false;
	const FVector P = GetActorLocation();
	for (TActorIterator<ABuildPiece> It(GetWorld()); It; ++It)
	{
		if (It->IsPreview()) continue;
		const float D2 = FVector::DistSquared(It->GetActorLocation(), P);
		if (It->Piece == EBuildPiece::Campfire && It->IsLit() && D2 < FMath::Square(450.f)) bNearFire = true;
		if (It->Piece == EBuildPiece::Workbench && D2 < FMath::Square(350.f)) bNearBench = true;
		if (It->Piece == EBuildPiece::Furnace && D2 < FMath::Square(400.f)) { bNearFurnace = true; bNearFire = true; }
	}
	// 머리 위에 지붕?
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Shelter), false, this);
	const bool bRoof = GetWorld()->LineTraceSingleByChannel(H, P, P + FVector(0, 0, 600.f), ECC_Visibility, Q) && Cast<ABuildPiece>(H.GetActor());

	Survival->bNearFire = bNearFire;
	Survival->bSheltered = bRoof;
	if (const AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>())
	{
		Survival->DayFactor = GM->GetDayFactor();
		Survival->SunHeight = GM->GetSunHeight();
	}
}

void AAdriftCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float Impact = -GetVelocity().Z;
	if (Impact > 1100.f)
	{
		const float Dmg = (Impact - 1100.f) * 0.06f;
		Survival->ApplyDamage(Dmg, TEXT("추락"));
		if (Dmg > 8.f) Say(TEXT("발목이... 젠장."), 2.5f);
	}
}

// ------------------------------------------------------------------ 피드백

void AAdriftCharacter::Say(const FString& Text, float Seconds)
{
	ThoughtText = Text;
	ThoughtTimeLeft = Seconds;
}

void AAdriftCharacter::Toast(const FString& Text)
{
	Toasts.Insert(TPair<FString, float>(Text, 3.f), 0);
	if (Toasts.Num() > 6) Toasts.SetNum(6);
}

void AAdriftCharacter::PlayFeedback(EFeedback Kind, const FVector& At)
{
	const UAdriftSettings* S = UAdriftSettings::Get();
	USoundBase* Snd = nullptr;
	switch (Kind)
	{
	case EFeedback::Chop:  Snd = S->ChopSound.LoadSynchronous(); break;
	case EFeedback::Mine:  Snd = S->MineSound.LoadSynchronous(); break;
	case EFeedback::Build: Snd = S->BuildSound.LoadSynchronous(); break;
	default: break;
	}
	if (Snd) UGameplayStatics::PlaySoundAtLocation(this, Snd, At.IsZero() ? GetActorLocation() : At);

	// 타격감: 시점이 살짝 튄다
	if (Kind == EFeedback::Chop || Kind == EFeedback::Mine)
	{
		AddControllerPitchInput(-0.6f);
	}
}

// ------------------------------------------------------------------ 활 · 삽 · 피격

void AAdriftCharacter::FireArrow()
{
	if (Inventory->Count(EItemId::Arrow) <= 0) { Say(TEXT("화살이 없다."), 1.5f); return; }
	Inventory->Remove(EItemId::Arrow, 1);
	SwingAnim = 0.5f;
	PlayFeedback(EFeedback::Swing);
	FVector Eye; FRotator Rot;
	GetActorEyesViewPoint(Eye, Rot);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.Owner = this;
	if (AArrowProjectile* A = GetWorld()->SpawnActor<AArrowProjectile>(AArrowProjectile::StaticClass(), FTransform(Rot, Eye + Rot.Vector() * 60.f), SP))
	{
		A->Launch(Rot.Vector() * (Equipped == EItemId::Crossbow ? 7000.f : 5200.f), AdriftDB::Item(Equipped).Damage, this);
	}
}

void AAdriftCharacter::Dig(const FHitResult& Hit)
{
	if (!Survival->TrySpendStamina(4.f)) return;
	// 가까운 구덩이는 더 깊이 판다
	ADigSite* Site = nullptr;
	int32 Count = 0;
	ADigSite* Oldest = nullptr;
	for (TActorIterator<ADigSite> It(GetWorld()); It; ++It)
	{
		++Count;
		if (!Oldest) Oldest = *It;
		if (FVector::DistSquared(It->GetActorLocation(), Hit.ImpactPoint) < FMath::Square(110.f)) Site = *It;
	}
	if (Site && Site->Depth >= 3) { Say(TEXT("이 이상 파면 무너진다. 다른 곳을 파자."), 2.f); return; }
	if (!Site)
	{
		if (Count >= 60 && Oldest) Oldest->Destroy();
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Site = GetWorld()->SpawnActor<ADigSite>(ADigSite::StaticClass(), FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), Hit.ImpactPoint + FVector(0, 0, 1.f)), SP);
		if (!Site) return;
	}
	Site->Deepen();
	PlayFeedback(EFeedback::Mine, Hit.ImpactPoint);

	// 무엇이 나오나: 높이(해변 · 숲 · 산)와 깊이에 따라
	const float Hm = Hit.ImpactPoint.Z * 0.01f;
	const int32 Depth = Site->Depth;
	auto Give = [this](EItemId Id, int32 N)
	{
		const int32 Got = Inventory->Add(Id, N);
		if (Got > 0) Toast(FString::Printf(TEXT("+%d %s"), Got, *AdriftDB::Item(Id).Name.ToString()));
	};
	const float R = FMath::FRand();
	bool bAny = false;
	auto Maybe = [&](float Chance, EItemId Id, int32 N) { if (FMath::FRand() < Chance) { Give(Id, N); bAny = true; } };
	if (Hm < 2.5f)
	{
		Maybe(0.55f, EItemId::Stone, 1);
		Maybe(0.15f, EItemId::Flint, 1);
		Maybe(Depth >= 2 ? 0.25f : 0.05f, EItemId::Clay, 1);
	}
	else if (Hm < 20.f)
	{
		Maybe(0.75f, EItemId::Clay, 1 + (Depth >= 2 ? 1 : 0));
		Maybe(0.25f, EItemId::Fiber, 1);
		Maybe(Depth >= 2 ? 0.3f : 0.08f, EItemId::Coal, 1);
		Maybe(Depth >= 3 ? 0.18f : 0.f, EItemId::CopperOre, 1);
	}
	else
	{
		Maybe(0.7f, EItemId::Stone, 2);
		Maybe(Depth >= 2 ? 0.35f : 0.12f, EItemId::Coal, 1);
		Maybe(Depth >= 2 ? 0.32f : 0.08f, EItemId::CopperOre, 1);
		Maybe(Depth >= 3 ? 0.25f : 0.f, EItemId::IronOre, 1);
	}
	// 아주 드물게: 먼저 온 사람이 묻어 둔 것
	if (Depth == 3 && R < 0.04f)
	{
		Give(EItemId::IronIngot, 2); Give(EItemId::Arrow, 6);
		Say(TEXT("삽 끝에 무언가 걸린다. 녹슨 탄약 상자... 안에 쇳덩이와 화살이 있다. 누가 묻어 둔 거지?"), 5.f);
		bAny = true;
	}
	if (!bAny) Say(Depth >= 3 ? TEXT("흙뿐이다.") : TEXT("흙뿐이다. 더 깊이 파 보자."), 1.5f);
}

void AAdriftCharacter::OnHurtBy(ACreature* By)
{
	HurtFlash = 1.f;
	AddControllerPitchInput(1.2f);
	if (!By) return;
	const uint8 K = (uint8)By->GetKind();
	if (HurtSaid.Contains(K)) return;
	HurtSaid.Add(K);
	switch (By->GetKind())
	{
	case ECreatureKind::Boar: Say(TEXT("윽! 멧돼지다. 정면으로 받히면 끝장이다. 창으로 거리를 두자."), 4.f); break;
	case ECreatureKind::Crab: Say(TEXT("집게가 손가락만 하다. 맨발로 다니면 안 되겠다."), 3.f); break;
	case ECreatureKind::Hollow: Say(TEXT("놈이 문다! 불... 불 곁으로 가야 한다!"), 4.f); break;
	case ECreatureKind::Goat: Say(TEXT("염소 뿔에 받혔다. 순한 줄만 알았는데."), 3.f); break;
	case ECreatureKind::Snake: Say(TEXT("뱀이다! 물렸다... 독이 있을지도 모른다."), 4.f); break;
	case ECreatureKind::Lizard: Say(TEXT("도마뱀이 이렇게 크다니. 턱 힘이 엄청나다."), 4.f); break;
	case ECreatureKind::Dog: Say(TEXT("들개 떼다! 등을 보이면 안 된다."), 4.f); break;
	}
}
