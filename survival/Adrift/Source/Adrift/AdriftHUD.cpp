#include "AdriftHUD.h"
#include "Creature.h"
#include "AdriftCharacter.h"
#include "AdriftCutscene.h"
#include "AdriftEnvironment.h"
#include "AdriftGameMode.h"
#include "BuildComponent.h"
#include "InventoryComponent.h"
#include "SurvivalComponent.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Engine/Font.h"

namespace
{
	const FLinearColor Ink(0.93f, 0.91f, 0.86f);
	const FLinearColor Gold(0.79f, 0.66f, 0.41f);
	const FLinearColor Dim(0.93f, 0.91f, 0.86f, 0.55f);
	const FLinearColor Red(0.88f, 0.31f, 0.24f);
	const FLinearColor Panel(0.f, 0.f, 0.f, 0.55f);
}

// ------------------------------------------------------------------ 그리기 도구

FSlateFontInfo AAdriftHUD::MakeFont(float Size, FName Style) const
{
	AAdriftHUD* Self = const_cast<AAdriftHUD*>(this);
	if (!UiFont)
	{
		UFont* F = NewObject<UFont>(Self);
		F->FontCacheType = EFontCacheType::Runtime;
		F->CompositeFont = *FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10).CompositeFont;
		Self->UiFont = F;
	}
	return FSlateFontInfo(UiFont, FMath::Max(6.f, FMath::RoundToFloat(Size * S)), Style);
}

void AAdriftHUD::Text(const FString& Str, float X, float Y, float Size, const FLinearColor& Color, bool bCenter, bool bShadow, const FName Style)
{
	if (Str.IsEmpty() || !Canvas) return;
	// 엔진 기본 폰트(Roboto + DroidSansFallback) → 한글 표시 가능
	const FSlateFontInfo Font = MakeFont(Size, Style);
	TArray<FString> Lines;
	Str.ParseIntoArray(Lines, TEXT("\n"), false);
	float LineY = Y;
	for (const FString& L : Lines)
	{
		FCanvasTextItem Item(FVector2D(X, LineY), FText::FromString(L), Font, Color);
		Item.bCentreX = bCenter;
		if (bShadow) Item.EnableShadow(FLinearColor(0, 0, 0, 0.8f * Color.A), FVector2D(1.5f, 1.5f));
		Canvas->DrawItem(Item);
		LineY += Size * S * 1.55f;
	}
}

float AAdriftHUD::TextWidth(const FString& Str, float Size, const FName Style) const
{
	if (!FSlateApplication::IsInitialized()) return Str.Len() * Size * S * 0.6f;
	const FSlateFontInfo Font = MakeFont(Size, Style);
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font).X;
}

void AAdriftHUD::Rect(float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (Color.A <= 0.001f) return;
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

// ------------------------------------------------------------------ 메인

void AAdriftHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	S = Canvas->ClipY / 1080.f;

	AAdriftGameMode* GM = GetWorld()->GetAuthGameMode<AAdriftGameMode>();
	AAdriftCharacter* C = Cast<AAdriftCharacter>(GetOwningPawn());
	if (!GM) return;

	switch (GM->GetPhase())
	{
	case EAdriftPhase::Title:    DrawTitle(GM); break;
	case EAdriftPhase::Cutscene: DrawCutscene(GM); break;
	case EAdriftPhase::Playing:
	case EAdriftPhase::Sleeping: if (C) DrawPlaying(GM, C); break;
	case EAdriftPhase::Dead:     DrawDeath(GM); break;
	}

	if (GM->GetPhase() == EAdriftPhase::Sleeping) Rect(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, GM->GetSleepFade()));

	if (GM->IsMenuPaused())
	{
		Rect(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, 0.7f));
		Text(TEXT("일 시 정 지"), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.42f, 40, Ink, true);
		Text(TEXT("Esc / P — 계속하기     F5 — 저장     F9 — 불러오기     N — 처음부터"), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.42f + 80 * S, 18, Dim, true);
		Text(TEXT("WASD 이동 · Shift 달리기 · Space 점프 · E 상호작용 · 좌클릭 채집/공격\n1 손 · 2 도끼 · 3 곡괭이 · 4 무기(다시 누르면 교체) · 5 횃불 · 6 삽 · 7 활\nF 먹기/치료 · Tab 제작(숫자키 바로 제작) · F5 저장 · F9 불러오기 · H 단축키 안내 · 밤에는 불 곁에 머물 것 · B 건축(R 회전 · X 철거 · 휠 선택)"),
			Canvas->ClipX * 0.5f, Canvas->ClipY * 0.42f + 140 * S, 15, Dim, true);
	}

	// 저장 / 불러오기 알림
	const double Age = GetWorld()->GetRealTimeSeconds() - GM->GetNoteTime();
	if (Age < 3.0 && !GM->GetNote().IsEmpty())
	{
		const float A = FMath::Clamp((float)(3.0 - Age) / 0.6f, 0.f, 1.f);
		const float TW = TextWidth(GM->GetNote(), 16);
		Rect(Canvas->ClipX * 0.5f - TW * 0.5f - 18 * S, 40 * S, TW + 36 * S, 38 * S, FLinearColor(0, 0, 0, 0.6f * A));
		Text(GM->GetNote(), Canvas->ClipX * 0.5f, 47 * S, 16, FLinearColor(Gold.R, Gold.G, Gold.B, A), true);
	}
}

void AAdriftHUD::DrawTitle(AAdriftGameMode* GM)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	// 왼쪽을 어둡게 (글자 가독성)
	for (int32 i = 0; i < 24; ++i) Rect(W * 0.03f * i, 0, W * 0.03f + 1, H, FLinearColor(0, 0, 0, 0.7f * FMath::Max(0.f, 1.f - i / 22.f)));
	const float X = W * 0.09f, Y = H * 0.3f;
	Text(TEXT("표 류"), X, Y, 96, Ink, false, true, TEXT("Light"));
	Text(TEXT("A  D  R  I  F  T"), X + 6 * S, Y + 150 * S, 15, Gold);
	Text(TEXT("살아남는 것은 시작일 뿐이다."), X, Y + 210 * S, 19, Dim, false, true, TEXT("Italic"));
	const float Blink = 0.55f + 0.45f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 2.2f);
	Text(TEXT("Enter — 새 게임"), X, Y + 320 * S, 22, FLinearColor(Ink.R, Ink.G, Ink.B, Blink));
	if (GM->HasSave())
	{
		Text(TEXT("L — 이어하기"), X, Y + 365 * S, 22, Ink);
		Text(GM->GetSaveSummary(), X + 4 * S, Y + 400 * S, 13, Dim);
	}
	Text(TEXT("이 게임은 고립, 부상, 죽음에 대한 묘사를 포함합니다."), X, H * 0.9f, 12, FLinearColor(1, 1, 1, 0.35f));
}

void AAdriftHUD::DrawCutscene(AAdriftGameMode* GM)
{
	AAdriftCutscene* Cut = GM->GetCutscene();
	if (!Cut) return;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	Rect(0, 0, W, H, FLinearColor(0, 0, 0, Cut->Fade));
	if (Cut->FlashWhite > 0.f) Rect(0, 0, W, H, FLinearColor(1, 1, 1, Cut->FlashWhite));
	const float Bar = H * 0.11f * Cut->Letterbox;
	Rect(0, 0, W, Bar, FLinearColor::Black);
	Rect(0, H - Bar, W, Bar, FLinearColor::Black);

	if (!Cut->Caption.IsEmpty()) Text(Cut->Caption, W * 0.5f, H * 0.43f, 18, Ink, true);
	if (Cut->bTitleCard)
	{
		Text(TEXT("표 류"), W * 0.5f, H * 0.38f, 96, Ink, true, true, TEXT("Light"));
		Text(TEXT("A  D  R  I  F  T"), W * 0.5f, H * 0.38f + 150 * S, 15, Gold, true);
	}
	if (!Cut->SubText.IsEmpty())
	{
		const FString Line = Cut->SubSpeaker.IsEmpty() ? Cut->SubText : FString::Printf(TEXT("[%s]  %s"), *Cut->SubSpeaker, *Cut->SubText);
		Text(Line, W * 0.5f, H * 0.80f, 24, Ink, true);
	}
	if (Cut->SkipHintTime > 0.f) Text(TEXT("Enter 를 한 번 더 누르면 건너뜁니다"), W - 30 * S - TextWidth(TEXT("Enter 를 한 번 더 누르면 건너뜁니다"), 13), H - 40 * S, 13, Dim);
}

void AAdriftHUD::DrawPlaying(AAdriftGameMode* GM, AAdriftCharacter* C)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	USurvivalComponent* Sv = C->Survival;

	// 동굴 길잡이: 입구에 처음 도착할 때까지 방향과 거리 표시
	FVector Cave;
	if (GM->GetCaveMarker(Cave) && !C->bCraftMenu)
	{
		FVector Eye; FRotator ViewRot;
		C->GetActorEyesViewPoint(Eye, ViewRot);
		const FVector To = Cave - Eye;
		const float Dist = To.Size2D() / 100.f;
		const FVector Local = ViewRot.UnrotateVector(To);   // X 앞, Y 오른쪽, Z 위
		float MX, MY;
		if (Local.X > 50.f)
		{
			const FVector P = Canvas->Project(Cave);
			MX = P.X; MY = P.Y;
		}
		else
		{
			// 뒤쪽: 화면 아래 가장자리, 좌우 방향만
			MX = W * 0.5f + FMath::Sign(Local.Y + 0.01f) * W * 0.42f;
			MY = H * 0.8f;
		}
		MX = FMath::Clamp(MX, 70 * S, W - 70 * S);
		MY = FMath::Clamp(MY, 90 * S, H - 120 * S);
		const FLinearColor MC(Gold.R, Gold.G, Gold.B, 0.9f);
		Rect(MX - 6 * S, MY - 6 * S, 12 * S, 12 * S, FLinearColor(0, 0, 0, 0.5f));
		Rect(MX - 4 * S, MY - 4 * S, 8 * S, 8 * S, MC);
		const FString L = Local.X > 50.f ? FString::Printf(TEXT("동굴  %dm"), FMath::RoundToInt(Dist))
			: FString::Printf(TEXT("%s 동굴  %dm"), Local.Y > 0.f ? TEXT("뒤쪽 오른편") : TEXT("뒤쪽 왼편"), FMath::RoundToInt(Dist));
		Text(L, MX, MY + 12 * S, 14, MC, true);
	}

	// 체력이 낮으면 붉은 기운이 맥박처럼
	if (Sv->Health < 30.f)
	{
		const float P = 0.15f + 0.12f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f);
		Rect(0, 0, W, H, FLinearColor(0.35f, 0.f, 0.f, P * (1.f - Sv->Health / 30.f)));
	}

	// 목표
	Text(TEXT("목표"), 32 * S, 28 * S, 12, Gold, false, true, TEXT("Bold"));
	Text(GM->GetObjective(), 80 * S, 26 * S, 16, Ink);

	// 시계
	if (AAdriftEnvironment* Env = GM->GetEnvironment())
	{
		const FString Day = FString::Printf(TEXT("%d일차"), Env->Day);
		const FString Clock = Env->ClockString();
		Text(Day, W - 32 * S - TextWidth(Day, 13), 26 * S, 13, Dim);
		Text(Clock, W - 32 * S - TextWidth(Clock, 24, TEXT("Light")), 46 * S, 24, Ink, false, true, TEXT("Light"));
	}

	// 조준점 + 상호작용 안내
	if (!C->Builder->IsActive()) Rect(W * 0.5f - 2 * S, H * 0.5f - 2 * S, 4 * S, 4 * S, FLinearColor(1, 1, 1, 0.65f));
	if (ACreature* Cr = C->AimCreature.Get())
	{
		const float BW = 180 * S, BY = H * 0.5f - 70 * S;
		Text(Cr->DisplayName(), W * 0.5f, BY - 22 * S, 14, Cr->GetKind() == ECreatureKind::Hollow ? Red : Ink, true);
		Rect(W * 0.5f - BW * 0.5f, BY, BW, 6 * S, FLinearColor(0, 0, 0, 0.55f));
		Rect(W * 0.5f - BW * 0.5f, BY, BW * Cr->HealthFrac(), 6 * S, FLinearColor(0.75f, 0.12f, 0.08f, 0.9f));
	}
	if (C->HurtFlash > 0.f)
	{
		// 맞은 순간 화면 가장자리가 붉게
		const float A = C->HurtFlash * 0.45f;
		const float E = 120 * S;
		for (int32 k = 0; k < 6; ++k)
		{
			const float F = A * (1.f - k / 6.f);
			const float O = k * E / 6.f;
			Rect(0, O, W, E / 6.f, FLinearColor(0.6f, 0, 0, F));
			Rect(0, H - O - E / 6.f, W, E / 6.f, FLinearColor(0.6f, 0, 0, F));
			Rect(O, 0, E / 6.f, H, FLinearColor(0.6f, 0, 0, F));
			Rect(W - O - E / 6.f, 0, E / 6.f, H, FLinearColor(0.6f, 0, 0, F));
		}
	}
	if (!C->FocusPrompt.IsEmpty())
	{
		const float TW = TextWidth(C->FocusPrompt, 16);
		Rect(W * 0.5f - TW * 0.5f - 14 * S, H * 0.5f + 34 * S, TW + 28 * S, 34 * S, Panel);
		Rect(W * 0.5f - TW * 0.5f - 14 * S, H * 0.5f + 34 * S, 3 * S, 34 * S, Gold);
		Text(C->FocusPrompt, W * 0.5f, H * 0.5f + 40 * S, 16, Ink, true);
	}

	// 독백
	if (C->ThoughtTimeLeft > 0.f)
	{
		const float A = FMath::Clamp(C->ThoughtTimeLeft / 0.8f, 0.f, 1.f);
		Text(C->ThoughtText, W * 0.5f, H * 0.84f, 20, FLinearColor(Ink.R, Ink.G, Ink.B, A), true, true, TEXT("Italic"));
	}

	// 획득 알림
	float TY = H * 0.36f;
	for (const TPair<FString, float>& T : C->Toasts)
	{
		const float A = FMath::Clamp(T.Value, 0.f, 1.f);
		Text(T.Key, W - 40 * S - TextWidth(T.Key, 15), TY, 15, FLinearColor(Ink.R, Ink.G, Ink.B, A));
		TY += 26 * S;
	}

	// 단축키 안내 (H / F1)
	if (!C->bCraftMenu && !C->Builder->IsActive())
	{
		if (C->bShowKeys)
		{
			static const TCHAR* Keys[][2] = {
				{ TEXT("WASD"), TEXT("이동  (Shift 달리기 · Space 점프)") },
				{ TEXT("좌클릭"), TEXT("채집 · 공격 · 활 쏘기 · 삽질") },
				{ TEXT("E"), TEXT("줍기 · 상호작용 · 사체 해체") },
				{ TEXT("F"), TEXT("먹기 · 마시기 · 치료") },
				{ TEXT("1"), TEXT("맨손") },
				{ TEXT("2 / 3"), TEXT("도끼 / 곡괭이") },
				{ TEXT("4"), TEXT("근접 무기 (다시 누르면 교체)") },
				{ TEXT("5 / 6 / 7"), TEXT("횃불 / 삽 / 활") },
				{ TEXT("Tab · C"), TEXT("제작 (숫자키로 바로 제작)") },
				{ TEXT("B"), TEXT("건축 (R 회전 · X 철거 · 휠 선택)") },
				{ TEXT("F5 / F9"), TEXT("저장 / 불러오기") },
				{ TEXT("Esc · P"), TEXT("일시정지") },
				{ TEXT("H · F1"), TEXT("이 안내 숨기기") },
			};
			const int32 N = UE_ARRAY_COUNT(Keys);
			const float RowH = 21 * S, PX = 24 * S, PY = H * 0.30f, PW = 300 * S;
			Rect(PX, PY, PW, N * RowH + 40 * S, FLinearColor(0, 0, 0, 0.42f));
			Rect(PX, PY, 3 * S, N * RowH + 40 * S, Gold);
			Text(TEXT("단축키"), PX + 14 * S, PY + 8 * S, 12, Gold, false, true, TEXT("Bold"));
			for (int32 i = 0; i < N; ++i)
			{
				const float RY = PY + 32 * S + i * RowH;
				Text(Keys[i][0], PX + 14 * S, RY, 12, Gold, false, true, TEXT("Bold"));
				Text(Keys[i][1], PX + 92 * S, RY, 12, Ink, false, true);
			}
		}
		else
		{
			Text(TEXT("H — 단축키 보기"), 24 * S, H * 0.30f, 12, Dim, false, true);
		}
	}

	DrawBars(C);
	DrawHotbar(C);
	if (C->bCraftMenu) DrawCraftPanel(C);
	if (C->Builder->IsActive()) DrawBuildPanel(C);
}

void AAdriftHUD::DrawBars(AAdriftCharacter* C)
{
	USurvivalComponent* Sv = C->Survival;
	struct FBar { const TCHAR* Name; float V; FLinearColor Col; };
	const FBar Bars[] = {
		{ TEXT("체력"), Sv->Health, FLinearColor(0.72f, 0.27f, 0.23f) },
		{ TEXT("허기"), Sv->Hunger, Ink },
		{ TEXT("갈증"), Sv->Thirst, Ink },
		{ TEXT("기력"), Sv->Stamina, Ink },
		{ TEXT("체온"), Sv->Warmth, FLinearColor(0.85f, 0.62f, 0.35f) },
	};
	const float X = 32 * S, BarW = 190 * S;
	float Y = Canvas->ClipY - 36 * S - 5 * 24 * S;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f);
	for (const FBar& B : Bars)
	{
		const bool bLow = B.V < 20.f;
		Text(B.Name, X, Y - 7 * S, 11, bLow ? Red : Dim);
		Rect(X + 46 * S, Y, BarW, 3 * S, FLinearColor(1, 1, 1, 0.12f));
		FLinearColor Fill = bLow ? Red : B.Col;
		if (bLow) Fill.A = 0.4f + 0.6f * Pulse;
		Rect(X + 46 * S, Y, BarW * FMath::Clamp(B.V / 100.f, 0.f, 1.f), 3 * S, Fill);
		Y += 24 * S;
	}
}

void AAdriftHUD::DrawHotbar(AAdriftCharacter* C)
{
	auto Has = [C](EItemId Id) { return C->Inventory->Count(Id); };
	EItemId Melee = EItemId::None;
	for (EItemId Wp : AdriftDB::MeleeWeapons()) if (Has(Wp) > 0) Melee = Wp;
	if (AdriftDB::Item(C->Equipped).Kind == EToolKind::Melee && C->Equipped != EItemId::None) Melee = C->Equipped;
	const EItemId Slots[] = {
		EItemId::None,
		AdriftDB::BestTool(EToolKind::Axe, Has),
		AdriftDB::BestTool(EToolKind::Pick, Has),
		Melee,
		Has(EItemId::Torch) > 0 ? EItemId::Torch : EItemId::None,
		AdriftDB::BestTool(EToolKind::Shovel, Has),
		C->Equipped == EItemId::Crossbow ? EItemId::Crossbow : Has(EItemId::Bow) > 0 ? EItemId::Bow : Has(EItemId::Crossbow) > 0 ? EItemId::Crossbow : EItemId::None };
	static const TCHAR* Empty[] = { TEXT("손"), TEXT("도끼"), TEXT("곡괭이"), TEXT("무기"), TEXT("횃불"), TEXT("삽"), TEXT("활") };
	const int32 N = UE_ARRAY_COUNT(Slots);
	const float Size = 58 * S, Gap = 7 * S;
	const float Total = N * Size + (N - 1) * Gap;
	float X = Canvas->ClipX * 0.5f - Total * 0.5f;
	const float Y = Canvas->ClipY - Size - 28 * S;
	for (int32 i = 0; i < N; ++i)
	{
		const EItemId Id = Slots[i];
		const bool bHave = i == 0 || Id != EItemId::None;
		const bool bSel = bHave && C->Equipped == Id;
		Rect(X, Y, Size, Size, FLinearColor(0, 0, 0, bSel ? 0.65f : 0.38f));
		if (bSel) { Rect(X, Y + Size - 3 * S, Size, 3 * S, Gold); }
		Text(FString::FromInt(i + 1), X + 5 * S, Y + 3 * S, 10, Dim, false, false);
		Text(bHave ? AdriftDB::Item(Id).Short : FString(Empty[i]), X + Size * 0.5f, Y + Size * 0.36f, 12, bHave ? Ink : FLinearColor(1, 1, 1, 0.2f), true);
		if (Id == EItemId::Bow || Id == EItemId::Crossbow) Text(FString::FromInt(Has(EItemId::Arrow)), X + Size - 8 * S, Y + Size - 18 * S, 10, Dim, false, false);
		X += Size + Gap;
	}
	{
		float ArmorF;
		const EItemId Armor = AdriftDB::BestArmor(Has, ArmorF);
		if (Armor != EItemId::None) Text(AdriftDB::Item(Armor).Short + TEXT(" 착용"), Canvas->ClipX * 0.5f, Y - 22 * S, 12, Dim, true);
	}

	// 소지품 (오른쪽 아래)
	TArray<FItemStack> Items = C->Inventory->List();
	float IY = Canvas->ClipY - 36 * S - Items.Num() * 22 * S;
	for (const FItemStack& It : Items)
	{
		const FString L = FString::Printf(TEXT("%s  %d"), *AdriftDB::Item(It.Id).Name.ToString(), It.Count);
		Text(L, Canvas->ClipX - 32 * S - TextWidth(L, 14), IY, 14, Dim);
		IY += 22 * S;
	}
}

void AAdriftHUD::DrawCraftPanel(AAdriftCharacter* C)
{
	const TArray<FRecipe>& R = AdriftDB::Recipes();
	const int32 PerPage = 9;
	const int32 Pages = (R.Num() + PerPage - 1) / PerPage;
	const int32 Page = FMath::Clamp(C->CraftIndex / PerPage, 0, Pages - 1);
	const int32 First = Page * PerPage, Last = FMath::Min(First + PerPage, R.Num());
	static const TCHAR* PageNames[] = { TEXT("맨손"), TEXT("불 · 작업대"), TEXT("요리 · 가죽 · 뼈"), TEXT("용광로 · 금속 도구"), TEXT("금속 무기 · 갑옷") };
	const float X = 60 * S, Y = Canvas->ClipY * 0.16f, PW = 560 * S, RowH = 52 * S;
	Rect(X, Y, PW, 96 * S + (Last - First) * RowH, FLinearColor(0.02f, 0.02f, 0.02f, 0.8f));
	Text(TEXT("제 작"), X + 22 * S, Y + 16 * S, 20, Ink, false, true, TEXT("Bold"));
	const FString PageTxt = FString::Printf(TEXT("%d / %d쪽  %s"), Page + 1, Pages, Page < (int32)UE_ARRAY_COUNT(PageNames) ? PageNames[Page] : TEXT(""));
	Text(PageTxt, X + 110 * S, Y + 22 * S, 13, Gold);
	FString Where;
	if (C->bNearFurnace) Where += TEXT("용광로 ");
	if (C->bNearBench) Where += TEXT("작업대 ");
	if (C->bNearFire && !C->bNearFurnace) Where += TEXT("모닥불 ");
	Where = Where.IsEmpty() ? FString(TEXT("가까운 작업 장소 없음")) : Where + TEXT("곁");
	Text(Where, X + PW - 22 * S - TextWidth(Where, 12), Y + 22 * S, 12, Where.EndsWith(TEXT("곁")) ? Gold : Dim);
	for (int32 i = First; i < Last; ++i)
	{
		const float RY = Y + 58 * S + (i - First) * RowH;
		const bool bSel = i == C->CraftIndex;
		const bool bCan = C->Inventory->CanCraft(R[i], C->bNearFire, C->bNearBench, C->bNearFurnace);
		if (bSel) { Rect(X + 8 * S, RY, PW - 16 * S, RowH - 6 * S, FLinearColor(1, 1, 1, 0.08f)); Rect(X + 8 * S, RY, 3 * S, RowH - 6 * S, Gold); }
		Text(FString::FromInt(i - First + 1), X + 22 * S, RY + 4 * S, 17, bSel ? Gold : Dim, false, false, TEXT("Bold"));
		FString Name = AdriftDB::Item(R[i].Output).Name.ToString();
		if (R[i].OutputCount > 1) Name += FString::Printf(TEXT(" ×%d"), R[i].OutputCount);
		const int32 Have = C->Inventory->Count(R[i].Output);
		if (Have > 0) Name += FString::Printf(TEXT("   (보유 %d)"), Have);
		Text(Name, X + 52 * S, RY + 3 * S, 17, bCan ? Ink : FLinearColor(1, 1, 1, 0.4f));
		FString Cost = AdriftDB::CostToString(R[i].Inputs);
		if (R[i].bNeedsFire) Cost += TEXT("  · 불");
		if (R[i].bNeedsBench) Cost += TEXT("  · 작업대");
		if (R[i].bNeedsFurnace) Cost += TEXT("  · 용광로");
		Text(Cost, X + 52 * S, RY + 26 * S, 12, bCan ? Gold : Red);
	}
	Text(TEXT("숫자키 = 바로 제작   ·   마우스 휠 = 선택 / 다음 쪽   ·   Tab 닫기"), X + 22 * S, Y + 66 * S + (Last - First) * RowH, 12, Dim);
}

void AAdriftHUD::DrawBuildPanel(AAdriftCharacter* C)
{
	UBuildComponent* B = C->Builder;
	const float W = Canvas->ClipX;
	const float Y = 90 * S;
	// 선택 항목 앞뒤 두 개씩만 (건축물이 많아 한 줄에 다 들어가지 않음)
	FString Row;
	const int32 Num = (int32)EBuildPiece::Count, Sel = (int32)B->GetSelected();
	for (int32 k = -2; k <= 2; ++k)
	{
		const int32 i = (Sel + k + Num) % Num;
		const FString N = AdriftDB::Build((EBuildPiece)i).Name.ToString();
		Row += k == 0 ? FString::Printf(TEXT("[ %s ]   "), *N) : FString::Printf(TEXT("%s   "), *N);
	}
	Row = FString::Printf(TEXT("<  %s>   (%d/%d)"), *Row, Sel + 1, Num);
	Rect(W * 0.5f - TextWidth(Row, 15) * 0.5f - 20 * S, Y - 10 * S, TextWidth(Row, 15) + 40 * S, 96 * S, Panel);
	Text(Row, W * 0.5f, Y, 15, Ink, true);
	const FBuildDef& D = AdriftDB::Build(B->GetSelected());
	const bool bHas = C->Inventory->HasAll(D.Cost);
	Text(FString::Printf(TEXT("필요: %s"), *AdriftDB::CostToString(D.Cost)), W * 0.5f, Y + 28 * S, 13, bHas ? Gold : Red, true);
	const FString Status = B->IsPlacementValid() ? TEXT("좌클릭 설치 · R 회전 · X 철거 · 우클릭/B 종료") : B->GetReason();
	Text(Status, W * 0.5f, Y + 52 * S, 13, B->IsPlacementValid() ? Dim : Red, true);
}

void AAdriftHUD::DrawDeath(AAdriftGameMode* GM)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	Rect(0, 0, W, H, FLinearColor(0, 0, 0, 0.92f));
	Text(TEXT("당신은 섬에서 생을 마감했습니다."), W * 0.5f, H * 0.4f, 30, Ink, true, true, TEXT("Light"));
	Text(GM->GetDeathText(), W * 0.5f, H * 0.4f + 70 * S, 16, Dim, true);
	Text(GM->HasSave() ? TEXT("Enter — 처음부터     L — 마지막 저장에서 다시") : TEXT("Enter — 처음부터"), W * 0.5f, H * 0.4f + 150 * S, 18, Ink, true);
}
