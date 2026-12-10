#include "ResourceNode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "AdriftCharacter.h"
#include "AdriftSettings.h"
#include "InventoryComponent.h"

AResourceNode::AResourceNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 흔들릴 때만 틱

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionProfileName(TEXT("BlockAll"));

	Crown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crown"));
	Crown->SetupAttachment(Body);
	Crown->SetCollisionProfileName(TEXT("NoCollision"));
	Crown->SetVisibility(false);
}

void AResourceNode::Setup(EResourceKind InKind, float InScale, FRandomStream& Rng)
{
	Kind = InKind;
	ScaleFactor = InScale;
	const UAdriftSettings* S = UAdriftSettings::Get();
	UStaticMesh* Real = nullptr;

	switch (Kind)
	{
	case EResourceKind::Palm:
		Real = UAdriftSettings::PickMesh(S->PalmMeshes, Rng);
		MaxHealth = 90.f * InScale;
		break;
	case EResourceKind::Tree:
		Real = UAdriftSettings::PickMesh(S->TreeMeshes, Rng);
		MaxHealth = 140.f * InScale;
		break;
	case EResourceKind::Rock:
		Real = UAdriftSettings::PickMesh(S->RockMeshes, Rng);
		MaxHealth = 160.f * InScale;
		break;
	case EResourceKind::Bush:
		Real = UAdriftSettings::PickMesh(S->BushMeshes, Rng);
		MaxHealth = 20.f;
		break;
	case EResourceKind::OreCopper:
	case EResourceKind::OreIron:
	case EResourceKind::OreCoal:
		Real = UAdriftSettings::PickMesh(S->RockMeshes, Rng);
		MaxHealth = 200.f * InScale;
		RespawnSeconds = 1500.f;
		break;
	}
	Health = MaxHealth;

	if (Real)
	{
		// 실사 에셋 사용 (Fab/Megascans)
		Body->SetStaticMesh(Real);
		Body->SetRelativeScale3D(FVector(InScale));
		Crown->SetVisibility(false);
		if (IsOre())
		{
			const TCHAR* Key = Kind == EResourceKind::OreCopper ? TEXT("Ore_Copper") : Kind == EResourceKind::OreIron ? TEXT("Ore_Iron") : TEXT("Ore_Coal");
			const FLinearColor Tint = Kind == EResourceKind::OreCopper ? FLinearColor(0.25f, 0.42f, 0.36f) : Kind == EResourceKind::OreIron ? FLinearColor(0.45f, 0.22f, 0.12f) : FLinearColor(0.05f, 0.05f, 0.05f);
			UMaterialInterface* M = UAdriftSettings::PartMat(Key);
			Body->SetMaterial(0, M ? M : AdriftAssets::Tinted(this, Tint));
		}
	}
	else
	{
		// 에셋이 없을 때의 대체 모양 (기본 도형)
		switch (Kind)
		{
		case EResourceKind::Palm:
		case EResourceKind::Tree:
		{
			const bool bPalm = Kind == EResourceKind::Palm;
			const float H = (bPalm ? 8.f : 7.f) * InScale; // m
			const float R = (bPalm ? 0.32f : 0.55f) * InScale;
			Body->SetStaticMesh(AdriftAssets::Cylinder());
			Body->SetRelativeScale3D(FVector(R, R, H));
			Body->SetRelativeLocation(FVector(0, 0, H * 50.f));
			if (bPalm) Body->SetRelativeRotation(FRotator(Rng.FRandRange(-8.f, 8.f), 0, Rng.FRandRange(-8.f, 8.f)));
			Body->SetMaterial(0, AdriftAssets::Tinted(this, bPalm ? FLinearColor(0.32f, 0.25f, 0.17f) : FLinearColor(0.2f, 0.14f, 0.09f)));
			// 수관: 부모(줄기) 스케일의 역수를 곱해 원하는 크기로
			const float C = (bPalm ? 4.5f : 6.f) * InScale;
			Crown->SetStaticMesh(bPalm ? AdriftAssets::Cone() : AdriftAssets::Sphere());
			Crown->SetRelativeScale3D(FVector(C / R, C / R, (bPalm ? 1.2f : 4.5f) * InScale / H));
			Crown->SetRelativeLocation(FVector(0, 0, 50.f));
			Crown->SetRelativeRotation(bPalm ? FRotator(180.f, 0, 0) : FRotator::ZeroRotator);
			Crown->SetMaterial(0, AdriftAssets::Tinted(this, bPalm ? FLinearColor(0.12f, 0.3f, 0.06f) : FLinearColor(0.06f, 0.2f, 0.04f)));
			Crown->SetVisibility(true);
			break;
		}
		case EResourceKind::OreCopper:
		case EResourceKind::OreIron:
		case EResourceKind::OreCoal:
		case EResourceKind::Rock:
			Body->SetStaticMesh(AdriftAssets::Sphere());
			Body->SetRelativeScale3D(FVector(1.6f, 1.3f, 0.9f) * InScale);
			Body->SetRelativeRotation(FRotator(Rng.FRandRange(-15.f, 15.f), Rng.FRandRange(0.f, 360.f), 0));
			Body->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.28f, 0.27f, 0.25f)));
			break;
		case EResourceKind::Bush:
			Body->SetStaticMesh(AdriftAssets::Sphere());
			Body->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.7f) * InScale);
			Body->SetRelativeLocation(FVector(0, 0, 20.f));
			Body->SetMaterial(0, AdriftAssets::Tinted(this, FLinearColor(0.1f, 0.22f, 0.05f)));
			Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap); // 덤불은 지나갈 수 있음
			break;
		}
	}
	if (Kind == EResourceKind::Bush) Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap); // 덤불은 지나갈 수 있음
	BodyRest = Body->GetRelativeTransform();
}

FText AResourceNode::DescribeFor(EItemId Tool) const
{
	const FItemDef& D = AdriftDB::Item(Tool);
	const bool bAxe = D.Kind == EToolKind::Axe || Tool == EItemId::Machete;
	const bool bPick = D.Kind == EToolKind::Pick;
	switch (Kind)
	{
	case EResourceKind::Palm: return FText::FromString(bAxe ? TEXT("야자수 베기") : TEXT("야자수 (도끼가 필요하다)"));
	case EResourceKind::Tree: return FText::FromString(bAxe ? TEXT("나무 베기") : TEXT("나무 (도끼가 필요하다)"));
	case EResourceKind::Rock: return FText::FromString(bPick ? TEXT("바위 캐기") : TEXT("바위 두드리기"));
	case EResourceKind::Bush: return FText::FromString(TEXT("덤불 뜯기"));
	case EResourceKind::OreCopper: return FText::FromString(bPick ? TEXT("구리 광맥 캐기") : TEXT("구리 광맥 (곡괭이가 필요하다)"));
	case EResourceKind::OreCoal: return FText::FromString(bPick ? TEXT("석탄층 캐기") : TEXT("석탄층 (곡괭이가 필요하다)"));
	case EResourceKind::OreIron: return FText::FromString(bPick && D.Tier >= 2 ? TEXT("철 광맥 캐기") : TEXT("철 광맥 (구리 곡괭이 이상 필요)"));
	}
	return FText::GetEmpty();
}

bool AResourceNode::Hit(AAdriftCharacter* By, EItemId Tool, const FVector& HitPoint)
{
	if (bDepleted || !By) return false;

	const FItemDef& D = AdriftDB::Item(Tool);
	float Damage = 0.f;
	switch (Kind)
	{
	case EResourceKind::Palm:
	case EResourceKind::Tree:
		Damage = D.Kind == EToolKind::Axe ? D.Gather : Tool == EItemId::Machete ? 18.f : D.Kind == EToolKind::Pick ? D.Gather * 0.35f : 0.f;
		if (Damage <= 0.f) { By->Say(TEXT("맨손으로는 무리다. 날이 선 무언가가 필요하다.")); return false; }
		break;
	case EResourceKind::Rock:
		Damage = D.Kind == EToolKind::Pick ? D.Gather : D.Kind == EToolKind::Axe ? D.Gather * 0.3f : 4.f;
		break;
	case EResourceKind::Bush:
		Damage = Tool == EItemId::Machete || Tool == EItemId::FlintKnife ? 20.f : 10.f;
		break;
	case EResourceKind::OreCopper:
	case EResourceKind::OreCoal:
	case EResourceKind::OreIron:
	{
		const int32 Need = Kind == EResourceKind::OreIron ? 2 : 1;
		if (D.Kind != EToolKind::Pick) { By->Say(TEXT("광맥이다. 곡괭이가 있어야 캘 수 있다.")); return false; }
		if (D.Tier < Need) { By->Say(TEXT("돌곡괭이로는 흠집도 안 난다. 구리로 더 단단한 곡괭이를 만들어야 한다.")); return false; }
		Damage = D.Gather;
		break;
	}
	}

	Health -= Damage;
	ShakeTime = 0.35f;
	SetActorTickEnabled(true);
	GiveYield(By, false);
	By->PlayFeedback(Kind == EResourceKind::Rock || IsOre() ? EFeedback::Mine : EFeedback::Chop, HitPoint);

	if (Health <= 0.f) Deplete(By, HitPoint);
	return true;
}

void AResourceNode::GiveYield(AAdriftCharacter* By, bool bFinal)
{
	UInventoryComponent* Inv = By->Inventory;
	FRandomStream R(FMath::Rand());
	auto Give = [&](EItemId Id, int32 N)
	{
		if (N <= 0) return;
		const int32 Added = Inv->Add(Id, N);
		if (Added > 0) By->Toast(FString::Printf(TEXT("+%d %s"), Added, *AdriftDB::Item(Id).Name.ToString()));
	};

	switch (Kind)
	{
	case EResourceKind::Palm:
		Give(EItemId::Wood, bFinal ? FMath::RoundToInt(4 * ScaleFactor) : 1);
		if (bFinal) { Give(EItemId::PalmLeaf, 3 + R.RandRange(0, 3)); Give(EItemId::Coconut, R.RandRange(0, 2)); }
		break;
	case EResourceKind::Tree:
		Give(EItemId::Wood, bFinal ? FMath::RoundToInt(6 * ScaleFactor) : 1);
		if (bFinal) Give(EItemId::Fiber, R.RandRange(1, 3));
		break;
	case EResourceKind::Rock:
		Give(EItemId::Stone, bFinal ? 4 : 1);
		if (R.FRand() < (bFinal ? 0.8f : bFlintRich ? 0.5f : 0.12f)) Give(EItemId::Flint, 1);
		break;
	case EResourceKind::Bush:
		Give(EItemId::Fiber, 1 + R.RandRange(0, 1));
		if (bFinal) Give(EItemId::PalmLeaf, R.RandRange(0, 1));
		break;
	case EResourceKind::OreCopper:
		if (bFinal) { Give(EItemId::CopperOre, 3); Give(EItemId::Stone, 2); }
		else if (R.FRand() < 0.4f) Give(EItemId::CopperOre, 1);
		break;
	case EResourceKind::OreIron:
		if (bFinal) { Give(EItemId::IronOre, 3); Give(EItemId::Stone, 2); }
		else if (R.FRand() < 0.35f) Give(EItemId::IronOre, 1);
		break;
	case EResourceKind::OreCoal:
		if (bFinal) Give(EItemId::Coal, 3);
		else if (R.FRand() < 0.5f) Give(EItemId::Coal, 1);
		break;
	}
}

void AResourceNode::Deplete(AAdriftCharacter* By, const FVector& HitPoint)
{
	bDepleted = true;
	GiveYield(By, true);

	if (Kind == EResourceKind::Palm || Kind == EResourceKind::Tree)
	{
		// 나무는 베면 바로 사라진다 (물리로 쓰러뜨리면 튕기며 회전해서 제거)
		By->Say(Kind == EResourceKind::Palm ? TEXT("넘어간다...!") : TEXT("쿵. 땅이 울린다."));
	}
	{
		Body->SetVisibility(false, true);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AResourceNode::Respawn, RespawnSeconds, false);
}

void AResourceNode::Respawn()
{
	bDepleted = false;
	Health = MaxHealth;
	Body->SetSimulatePhysics(false);
	Body->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	Body->SetRelativeTransform(BodyRest);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	if (Kind == EResourceKind::Bush) Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Body->SetVisibility(true, false);
	Crown->SetVisibility(Crown->GetStaticMesh() != nullptr, false);
}

void AResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ShakeTime > 0.f && !Body->IsSimulatingPhysics())
	{
		ShakeTime -= DeltaSeconds;
		const float A = FMath::Max(ShakeTime, 0.f) * (Kind == EResourceKind::Rock || IsOre() ? 1.f : 6.f);
		FTransform T = BodyRest;
		T.ConcatenateRotation(FRotator(FMath::Sin(ShakeTime * 60.f) * A, 0, FMath::Cos(ShakeTime * 50.f) * A).Quaternion());
		Body->SetRelativeTransform(T);
	}
	if (ShakeTime <= 0.f)
	{
		if (!Body->IsSimulatingPhysics() && !bDepleted) Body->SetRelativeTransform(BodyRest);
		SetActorTickEnabled(false);
	}
}
