// 1인칭 생존자: 이동 · 달리기 · 수영 · 채집 · 도구 · 제작 · 건축 · 상호작용
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "AdriftTypes.h"
#include "AdriftCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class USurvivalComponent;
class UInventoryComponent;
class UBuildComponent;
class UInputAction;
class UInputMappingContext;

UENUM()
enum class EFeedback : uint8
{
	Pickup, Chop, Mine, Build, Swing, Eat, Craft
};

UCLASS()
class ADRIFT_API AAdriftCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAdriftCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> HandRoot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHandle;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHead;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> TorchLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USurvivalComponent> Survival;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UInventoryComponent> Inventory;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBuildComponent> Builder;

	// ---- HUD 가 읽는 상태 ----
	EItemId Equipped = EItemId::None;
	bool bCraftMenu = false;
	/** 화면 왼쪽 단축키 안내 (H / F1로 켜고 끔) */
	bool bShowKeys = true;
	int32 CraftIndex = 0;
	FString FocusPrompt;
	FString ThoughtText;
	float ThoughtTimeLeft = 0.f;
	TArray<TPair<FString, float>> Toasts;
	bool bSwimming = false;
	bool bNearFire = false;
	bool bNearBench = false;
	bool bNearFurnace = false;
	/** 조준 중인 생물 (HUD 체력 표시) */
	TWeakObjectPtr<class ACreature> AimCreature;
	float HurtFlash = 0.f;
	/** 생물에게 공격당함 (HUD 붉은 번쩍임 · 첫 대사) */
	void OnHurtBy(class ACreature* By);

	/** 독백 (화면 아래 자막) */
	void Say(const FString& Text, float Seconds = 4.5f);
	/** 획득 알림 (화면 오른쪽) */
	void Toast(const FString& Text);
	void PlayFeedback(EFeedback Kind, const FVector& At = FVector::ZeroVector);
	void SetControlsEnabled(bool bEnabled);
	bool AreControlsEnabled() const { return bControlsEnabled; }
	void Equip(EItemId Item);

	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Landed(const FHitResult& Hit) override;

private:
	// 입력 (에셋 없이 코드에서 생성)
	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> IA_Move;
	UPROPERTY() TObjectPtr<UInputAction> IA_Look;
	UPROPERTY() TObjectPtr<UInputAction> IA_Jump;
	UPROPERTY() TObjectPtr<UInputAction> IA_Sprint;
	UPROPERTY() TObjectPtr<UInputAction> IA_Interact;
	UPROPERTY() TObjectPtr<UInputAction> IA_Primary;
	UPROPERTY() TObjectPtr<UInputAction> IA_Secondary;
	UPROPERTY() TObjectPtr<UInputAction> IA_Build;
	UPROPERTY() TObjectPtr<UInputAction> IA_Rotate;
	UPROPERTY() TObjectPtr<UInputAction> IA_Demolish;
	UPROPERTY() TObjectPtr<UInputAction> IA_Craft;
	UPROPERTY() TObjectPtr<UInputAction> IA_Wheel;
	UPROPERTY() TObjectPtr<UInputAction> IA_Use;
	UPROPERTY() TObjectPtr<UInputAction> IA_Skip;
	UPROPERTY() TObjectPtr<UInputAction> IA_Pause;
	UPROPERTY() TObjectPtr<UInputAction> IA_Save;
	UPROPERTY() TObjectPtr<UInputAction> IA_Load;
	UPROPERTY() TObjectPtr<UInputAction> IA_NewGame;
	UPROPERTY() TObjectPtr<UInputAction> IA_Continue;
	UPROPERTY() TObjectPtr<UInputAction> IA_Help;
	UPROPERTY() TArray<TObjectPtr<UInputAction>> IA_Slots;

	void CreateInput();
	UInputAction* MakeAction(const TCHAR* Name, int32 ValueType /*0 bool,1 axis1d,2 axis2d*/);
	void MapKey(UInputAction* Action, const FKey& Key, bool bNegate = false, bool bSwizzle = false);

	void OnMove(const FInputActionValue& V);
	void OnMoveStop(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	void OnJump(const FInputActionValue& V);
	void OnSprint(const FInputActionValue& V);
	void OnSprintStop(const FInputActionValue& V);
	void OnInteract(const FInputActionValue& V);
	void OnPrimary(const FInputActionValue& V);
	void OnSecondary(const FInputActionValue& V);
	void OnBuild(const FInputActionValue& V);
	void OnRotate(const FInputActionValue& V);
	void OnDemolish(const FInputActionValue& V);
	void OnCraft(const FInputActionValue& V);
	void OnWheel(const FInputActionValue& V);
	void OnUse(const FInputActionValue& V);
	void OnSkip(const FInputActionValue& V);
	void OnPause(const FInputActionValue& V);
	void OnSlot(int32 Index);
	void CraftSelected();

	void Swing();
	void ApplySwingHit();
	void UpdateWater(float DeltaSeconds);
	void UpdateFocus();
	void UpdateEnvironment();
	void UpdateToolPose(float DeltaSeconds);
	void RefreshToolVisual();
	void FireArrow();
	void Dig(const FHitResult& Hit);
	TSet<uint8> HurtSaid;
	int32 MeleeCycle = 0;

	bool bControlsEnabled = true;
	bool bSprintHeld = false;
	float ForwardInput = 0.f;
	float SwingCooldown = 0.f;
	float SwingAnim = 0.f;
	float BobTime = 0.f;
	float StepAccum = 0.f;
	float EnvTimer = 0.f;
	TWeakObjectPtr<AActor> FocusActor;
	FTimerHandle SwingHitTimer;
};
