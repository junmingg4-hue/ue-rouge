#include "RougeUIWidget.h"

#include "RougeGameMode.h"
#include "RougeCore.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

namespace
{
	// ---- 占位界面的配色与字号（全部只影响观感，不含任何规则数值） ----
	const FLinearColor ColTitle(1.f, 0.93f, 0.55f, 1.f);
	const FLinearColor ColText(0.96f, 0.96f, 0.96f, 1.f);
	const FLinearColor ColDim(0.72f, 0.77f, 0.84f, 1.f);
	const FLinearColor ColOk(0.50f, 0.95f, 0.55f, 1.f);
	const FLinearColor ColWarn(1.f, 0.80f, 0.35f, 1.f);
	const FLinearColor ColBad(1.f, 0.48f, 0.42f, 1.f);

	const FLinearColor BtnBlue(0.14f, 0.34f, 0.66f, 1.f);
	const FLinearColor BtnGreen(0.12f, 0.46f, 0.22f, 1.f);
	const FLinearColor BtnGold(0.55f, 0.40f, 0.08f, 1.f);
	const FLinearColor BtnRed(0.58f, 0.16f, 0.14f, 1.f);
	const FLinearColor BtnGray(0.24f, 0.26f, 0.30f, 1.f);
}

// =====================================================================
// 初始化与静态界面骨架
// =====================================================================

void URougeUIWidget::InitForGameMode(ARougeGameMode* InGameMode)
{
	GameMode = InGameMode;
	bLibraryVisible = false;
	CachedHint.Reset();
	BuildStaticUI();
}

UTextBlock* URougeUIWidget::MakeText(const FString& Str, int32 FontSize, const FLinearColor& Color, bool bBold, bool bCenter)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(Str));
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (bCenter)
	{
		Text->SetJustification(ETextJustify::Center);
	}
	return Text;
}

UButton* URougeUIWidget::MakeButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(BgColor);

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);
	Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UTextBlock* Text = MakeText(Label, FontSize, bEnabled ? FLinearColor::White : FLinearColor(0.72f, 0.72f, 0.72f, 1.f), true, true);
	if (USizeBoxSlot* BoxSlot = Cast<USizeBoxSlot>(Box->SetContent(Text)))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
		BoxSlot->SetPadding(FMargin(8.f, 2.f));
	}
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Button->SetContent(Box)))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		ButtonSlot->SetPadding(FMargin(4.f, 3.f));
	}
	Button->SetIsEnabled(bEnabled);
	return Button;
}

UBorder* URougeUIWidget::MakeTextPanel(const FString& InitialText, int32 FontSize, const FLinearColor& Color, bool bBold, const FLinearColor& BgColor)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Border->SetBrushColor(BgColor);
	Border->SetPadding(FMargin(24.f, 10.f));
	Border->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Border->SetContent(MakeText(InitialText, FontSize, Color, bBold, true));
	return Border;
}

template <typename TWidget>
TWidget* URougeUIWidget::AddModalWidget(TWidget* Widget, float PaddingTop)
{
	if (UVerticalBoxSlot* PanelSlot = ModalContent->AddChildToVerticalBox(Widget))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
		PanelSlot->SetPadding(FMargin(0.f, PaddingTop, 0.f, 0.f));
	}
	return Widget;
}

UTextBlock* URougeUIWidget::AddModalText(const FString& Str, int32 FontSize, const FLinearColor& Color, float PaddingTop, bool bBold, bool bCenter)
{
	return AddModalWidget(MakeText(Str, FontSize, Color, bBold, bCenter), PaddingTop);
}

UButton* URougeUIWidget::AddModalButton(const FString& Label, int32 FontSize, float Width, float Height, bool bEnabled, const FLinearColor& BgColor, float PaddingTop)
{
	return AddModalWidget(MakeButton(Label, FontSize, Width, Height, bEnabled, BgColor), PaddingTop);
}

void URougeUIWidget::BuildStaticUI()
{
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	// ---- 左上角常显 HUD ----
	HudBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	HudBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.52f));
	HudBorder->SetPadding(FMargin(18.f, 12.f));
	HudBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UVerticalBox* HudBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	HudBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	HudLine1 = MakeText(TEXT(""), 26, ColText, true);
	HudLine2 = MakeText(TEXT(""), 24, ColTitle, true);
	HudLine3 = MakeText(TEXT(""), 22, ColDim, true);
	HudLine4 = MakeText(TEXT(""), 20, ColDim, true);
	HudStatus = MakeText(TEXT(""), 24, ColOk, true);
	auto AddHudLine = [HudBox](UTextBlock* Line, float TopPad)
	{
		if (UVerticalBoxSlot* S = HudBox->AddChildToVerticalBox(Line))
		{
			S->SetHorizontalAlignment(HAlign_Left);
			S->SetPadding(FMargin(0.f, TopPad, 0.f, 0.f));
		}
	};
	AddHudLine(HudLine1, 0.f);
	AddHudLine(HudLine2, 6.f);
	AddHudLine(HudLine3, 6.f);
	AddHudLine(HudLine4, 6.f);
	AddHudLine(HudStatus, 6.f);
	HudBorder->SetContent(HudBox);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HudBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.f, 0.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
		PanelSlot->SetPosition(FVector2D(20.f, 16.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(0);
	}

	// ---- M3：风险警告时的屏幕边缘色块（四条窄带，占位反馈，不做正式特效） ----
	auto AddRiskEdge = [this](const FAnchors& Anchors, const FMargin& Offsets) -> UBorder*
	{
		UBorder* Edge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Edge->SetBrushColor(FLinearColor(0.85f, 0.08f, 0.06f, 0.55f));
		Edge->SetVisibility(ESlateVisibility::Collapsed);
		Edge->SetPadding(FMargin(0.f));
		if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Edge))
		{
			S->SetAnchors(Anchors);
			S->SetOffsets(Offsets);
			S->SetZOrder(8);
		}
		return Edge;
	};
	RiskEdgeTop = AddRiskEdge(FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 0.f, 0.f, 16.f));
	RiskEdgeBottom = AddRiskEdge(FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0.f, -16.f, 0.f, 0.f));
	RiskEdgeLeft = AddRiskEdge(FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(0.f, 0.f, 16.f, 0.f));
	RiskEdgeRight = AddRiskEdge(FAnchors(1.f, 0.f, 1.f, 1.f), FMargin(-16.f, 0.f, 0.f, 0.f));

	// ---- 顶部提示条（波次开始 / 商店解锁 / 调试反馈） ----
	HintBorder = MakeTextPanel(TEXT(""), 34, ColTitle, true, FLinearColor(0.f, 0.f, 0.f, 0.68f));
	HintBorder->SetPadding(FMargin(30.f, 10.f));
	HintText = Cast<UTextBlock>(HintBorder->GetContent());
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HintBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.f));
		PanelSlot->SetPosition(FVector2D(0.f, 196.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(6);
	}
	HintBorder->SetVisibility(ESlateVisibility::Collapsed);

	Reticle = MakeText(TEXT("+"), 30, ColText, true);
	WeaponText = MakeText(TEXT(""), 24, ColText, true);
	for (UTextBlock* Label : {Reticle.Get(), WeaponText.Get()})
	{
		Label->SetShadowOffset(FVector2D(1,1));
		Label->SetShadowColorAndOpacity(FLinearColor::Black);
		auto* PanelSlot = RootCanvas->AddChildToCanvas(Label);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetAnchors(FAnchors(.5f, Label == Reticle ? .5f : 1.f));
		PanelSlot->SetAlignment(FVector2D(.5,.5));
		PanelSlot->SetPosition(FVector2D(0, Label == Reticle ? 0 : -88));
	}
	// ---- 底部操作说明 ----
	UBorder* HelpBorder = MakeTextPanel(
		TEXT("WASD 移动 ｜ 鼠标转向 ｜ 空格跳跃 ｜ 1 手枪  2 小刀 ｜ 左键攻击 ｜ R 换弹 ｜ Tab 技能库"),
		20, ColDim, false, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	HelpBorder->SetPadding(FMargin(20.f, 7.f));
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(HelpBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(0.f, -14.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(2);
	}

	// ---- 右上角技能库列表（Tab 开关） ----
	LibraryBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	LibraryBorder->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.05f, 0.90f));
	LibraryBorder->SetPadding(FMargin(18.f, 14.f));
	LibraryBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UVerticalBox* LibBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* S = LibBox->AddChildToVerticalBox(MakeText(TEXT("技能库（按 Tab 关闭）"), 28, ColTitle, true)))
	{
		S->SetHorizontalAlignment(HAlign_Left);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}
	USizeBox* ScrollSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ScrollSize->SetWidthOverride(520.f);
	ScrollSize->SetHeightOverride(500.f);
	LibraryScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ScrollSize->SetContent(LibraryScroll);
	if (UVerticalBoxSlot* S = LibBox->AddChildToVerticalBox(ScrollSize))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}
	LibraryBorder->SetContent(LibBox);
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(LibraryBorder))
	{
		PanelSlot->SetAnchors(FAnchors(1.f, 0.f));
		PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
		PanelSlot->SetPosition(FVector2D(-20.f, 16.f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(4);
	}
	LibraryBorder->SetVisibility(ESlateVisibility::Collapsed);

	// ---- 全屏弹窗层（遮罩 + 居中内容） ----
	ModalRoot = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.74f));
	if (UOverlaySlot* S = ModalRoot->AddChildToOverlay(Dim))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
	ModalContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UOverlaySlot* S = ModalRoot->AddChildToOverlay(ModalContent))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(24.f));
	}
	if (UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(ModalRoot))
	{
		PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 0.f));
		PanelSlot->SetOffsets(FMargin(0.f));
		PanelSlot->SetZOrder(20);
	}
	ModalRoot->SetVisibility(ESlateVisibility::Collapsed);
}

// =====================================================================
// 刷新入口
// =====================================================================

void URougeUIWidget::RefreshUI()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM || !RootCanvas || !ModalRoot || !ModalContent)
	{
		return;
	}

	const ERougeOverlay Ov = GM->GetOverlay();
	ModalContent->ClearChildren();
	if (Ov == ERougeOverlay::None)
	{
		ModalRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		ModalRoot->SetVisibility(ESlateVisibility::Visible);
		switch (Ov)
		{
		case ERougeOverlay::StarterChooser: BuildStarterModal(); break;
		case ERougeOverlay::Draft: BuildDraftModal(); break;
		case ERougeOverlay::Shop: BuildShopModal(); break;
		case ERougeOverlay::AffixReroll: BuildAffixRerollModal(); break;
		case ERougeOverlay::Death: BuildDeathModal(); break;
		default: break;
		}
	}

	RefreshLibraryPanel();
	UpdateHudTexts();
}

void URougeUIWidget::ToggleLibraryPanel()
{
	bLibraryVisible = !bLibraryVisible;
	RefreshLibraryPanel();
	UpdateHudTexts();
}

FString URougeUIWidget::GetCategoryName(EShopCategory Category)
{
	switch (Category)
	{
	case EShopCategory::RiskMitigation: return TEXT("风险缓解品");
	case EShopCategory::RefreshTicket: return TEXT("技能刷新券");
	case EShopCategory::PassiveSlot: return TEXT("被动技能槽扩展");
	case EShopCategory::AffixReroll: return TEXT("武器词条重塑");
	case EShopCategory::StatBoost: return TEXT("基础数值提升");
	case EShopCategory::RefreshBoost: return TEXT("刷新倾向增幅器");
	case EShopCategory::Revive: return TEXT("重生补给");
	default: return TEXT("未知类别");
	}
}

// =====================================================================
// HUD 与技能库列表
// =====================================================================

void URougeUIWidget::UpdateHudTexts()
{
	ARougeGameMode* GM = GameMode.Get();
	if (!GM || !HudLine1)
	{
		return;
	}
	const FRougeRun& Run = GM->GetRun();
	const FRougeCore& Core = GM->GetCore();
	const ERougePhase Phase = GM->GetPhase();
	const ERougeOverlay Ov = GM->GetOverlay();
	const auto AimVisibility = Ov == ERougeOverlay::None ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	Reticle->SetVisibility(AimVisibility);
	WeaponText->SetVisibility(AimVisibility);
	Reticle->SetText(FText::FromString(GM->HitTarget() ? TEXT("×") : TEXT("+")));
	const float Bloom = GM->GetAction() == ECombatAction::Shot ? 1.f - GM->ActionProgress() : 0.f;
	Reticle->SetRenderScale(FVector2D(1.f + .42f * Bloom + (GM->KilledTarget() ? .55f : 0.f)));
	Reticle->SetColorAndOpacity(FSlateColor(GM->KilledTarget() ? FLinearColor(1,.17,.03) : GM->HitTarget() ? ColOk : ColText));
	FString WeaponLabel = GM->HasKnife() ? FString(GM->HasWindSkill() ? TEXT("太刀") : TEXT("小刀")) :
		FString::Printf(TEXT("手枪  %d / %d"), GM->GetAmmo(), Core.Tuning.MagazineSize);
	switch (GM->GetAction())
	{
	case ECombatAction::Swap: WeaponLabel += TEXT("   切换中"); break;
	case ECombatAction::Reload: WeaponLabel += TEXT("   换弹中"); break;
	case ECombatAction::Swing: WeaponLabel += TEXT("   挥砍"); break;
	case ECombatAction::Recover:
	case ECombatAction::Shot: WeaponLabel += TEXT("   恢复中"); break;
	default: WeaponLabel += !GM->HasKnife() && !GM->GetAmmo() ? TEXT("   R 换弹") : TEXT("   就绪"); break;
	}
	if (GM->KilledTarget()) WeaponLabel += TEXT("   击杀");
	if (GM->TookDamage()) WeaponLabel += TEXT("   受伤");
	WeaponText->SetColorAndOpacity(FSlateColor(GM->TookDamage() ? FLinearColor(1,.12,.08) : ColText));
	WeaponText->SetText(FText::FromString(WeaponLabel));

	if (!Core.bValid)
	{
		HudLine1->SetText(FText::FromString(TEXT("配置表加载失败：请查看 Output Log")));
		HudLine2->SetText(FText::FromString(TEXT("需要 /Game/Data 下的 8 张正式表与 DT_GreyboxTuning")));
		HudLine3->SetText(FText::FromString(TEXT("")));
		if (HudLine4) { HudLine4->SetText(FText::FromString(TEXT(""))); }
		HudStatus->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		const FName FloorId = Run.GetFloorId();
		FString WaveInfo;
		switch (Phase)
		{
		case ERougePhase::NotStarted:
			WaveInfo = TEXT("等待开局六选一");
			break;
		case ERougePhase::Combat:
			WaveInfo = FString::Printf(TEXT("剩余敌人 %d（已刷出 %d/%d）"),
				GM->GetAliveEnemyCount(), GM->GetWaveEnemiesSpawned(), GM->GetWaveEnemiesToSpawn());
			break;
		case ERougePhase::LiftArrival:
			WaveInfo = TEXT("已到站");
			break;
		case ERougePhase::Intermission:
			WaveInfo = TEXT("整备中");
			break;
		case ERougePhase::ShopUnlocked:
			WaveInfo = TEXT("波次全部清空");
			break;
		case ERougePhase::GameOver:
			WaveInfo = TEXT("已阵亡");
			break;
		}
		HudLine1->SetText(FText::FromString(FString::Printf(TEXT("%s（%s） ｜ 第 %d/%d 波 ｜ %s"),
			*Core.GetFloorDisplayName(FloorId), *FloorId.ToString(), Run.WaveIndex, Run.GetWaveCount(), *WaveInfo)));
		HudLine2->SetText(FText::FromString(FString::Printf(TEXT("生命 %d/%d ｜ 金币 %d ｜ 等级 Lv%d ｜ 经验 %d/%d"),
			Run.PlayerHP, Run.GetPlayerMaxHP(), Run.Gold, Run.Level, Run.XP, Run.GetXPToNextLevel())
			+ (Run.bRevivesEnabled ? FString::Printf(TEXT(" ｜ 重生 %d"), Run.RevivesRemaining) : FString())));
		HudLine3->SetText(FText::FromString(FString::Printf(TEXT("技能库占格 %d/%d（硬上限 %d） ｜ 主动 %d/%d（硬上限 %d） ｜ 主导流派：%s"),
			Run.GetSlotsUsed(), Run.LibraryCap, Core.Growth.LibraryCapHard,
			Run.GetActiveCount(), Run.ActiveCap, Core.Growth.ActiveCapHard,
			*Core.GetArchetypeDisplayName(Run.GetDominantArchetype()))));

		// M3：通用独立计数、保底计数（调试用）、当前伤害、风险刻度
		FString RiskText;
		const FRiskLineRow* Risk = Run.GetActiveRiskLine();
		if (Risk)
		{
			RiskText = FString::Printf(TEXT(" ｜ 风险 %.0f/%.0f（警告 %.0f｜致命 %.0f）"),
				Run.RiskValue, Risk->MaxValue, Risk->WarningThreshold, Risk->FatalThreshold);
		}
		HudLine4->SetText(FText::FromString(FString::Printf(
			TEXT("通用计数 %d ｜ 保底 %d/%d ｜ 当前伤害 %d ｜ 被动 %d/%d%s"),
			Run.GetGenericCount(), Run.PityCounter, Core.Growth.PityInterval, GM->HasKnife() ? GM->GetWindKnifeDamage() : Run.GetPistolDamage(),
			Run.GetPassiveCount(), Run.PassiveCap, *RiskText)));
		FString ModuleStatus = GM->GetFoundryStatus();
		const FString WindStatus = GM->GetWindStatus();
		if (!WindStatus.IsEmpty())
		{
			ModuleStatus += ModuleStatus.IsEmpty() ? WindStatus : FString(TEXT("  ｜  ")) + WindStatus;
		}
		const FString ThunderStatus = GM->GetThunderStatus();
		if (!ThunderStatus.IsEmpty())
		{
			ModuleStatus += ModuleStatus.IsEmpty() ? ThunderStatus : FString(TEXT("  ｜  ")) + ThunderStatus;
		}
		if (!ModuleStatus.IsEmpty()) HudLine4->SetText(FText::FromString(ModuleStatus));

		FString Status;
		FLinearColor StatusColor = ColOk;
		if (Phase == ERougePhase::ShopUnlocked && Ov == ERougeOverlay::None)
		{
			Status = GM->HasLift() ? TEXT("清场完成  ｜  蓝色商店可补给，绿色电梯可出发") : TEXT("到蓝色商店区按 E 进店");
		}
		else if (Phase == ERougePhase::Intermission)
		{
			Status = FString::Printf(TEXT("下一波 %.1f 秒后开始…"), FMath::Max(0.f, GM->GetIntermissionRemaining()));
			StatusColor = ColWarn;
		}
		else if (Phase == ERougePhase::Combat && Run.PendingLevelUps > 0 && Ov == ERougeOverlay::Draft)
		{
			Status = FString::Printf(TEXT("还有 %d 次升级待处理"), Run.PendingLevelUps);
			StatusColor = ColWarn;
		}
		HudStatus->SetColorAndOpacity(FSlateColor(StatusColor));
		HudStatus->SetText(FText::FromString(Status));
		HudStatus->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	// 顶部提示条：只在没有弹窗时显示（弹窗打开时让位给弹窗标题，避免与 HUD / 弹窗内容重叠）
	const FString Hint = GM->GetHintMessage();
	if (Hint != CachedHint)
	{
		CachedHint = Hint;
		HintText->SetText(FText::FromString(Hint));
	}
	const bool bShowHint = Ov == ERougeOverlay::None && !Hint.IsEmpty();
	HintBorder->SetVisibility(bShowHint ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	// 技能库列表：展开且没有弹窗时显示
	if (LibraryBorder)
	{
		const bool bShow = bLibraryVisible && Ov == ERougeOverlay::None;
		LibraryBorder->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	// M3：风险达到警告线时显示屏幕边缘红色窄带（占位反馈，弹窗打开时让位给弹窗）
	const bool bShowRiskEdge = Ov == ERougeOverlay::None && GM->GetRun().IsRiskWarning();
	auto SetEdge = [bShowRiskEdge](UBorder* B)
	{
		if (B)
		{
			B->SetVisibility(bShowRiskEdge ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	};
	SetEdge(RiskEdgeTop);
	SetEdge(RiskEdgeBottom);
	SetEdge(RiskEdgeLeft);
	SetEdge(RiskEdgeRight);
}

void URougeUIWidget::RefreshLibraryPanel()
{
	if (!LibraryScroll)
	{
		return;
	}
	LibraryScroll->ClearChildren();
	ARougeGameMode* GM = GameMode.Get();
	if (!GM)
	{
		return;
	}
	const FRougeRun& Run = GM->GetRun();
	const FRougeCore& Core = GM->GetCore();

	auto AddLine = [this](const FString& S, int32 Size, const FLinearColor& C, bool bBold)
	{
		UTextBlock* Line = MakeText(S, Size, C, bBold);
		if (UScrollBoxSlot* PanelSlot = Cast<UScrollBoxSlot>(LibraryScroll->AddChild(Line)))
		{
			PanelSlot->SetHorizontalAlignment(HAlign_Left);
			PanelSlot->SetPadding(FMargin(0.f, 3.f));
		}
	};

	AddLine(FString::Printf(TEXT("占格 %d/%d（硬上限 %d）"), Run.GetSlotsUsed(), Run.LibraryCap, Core.Growth.LibraryCapHard), 22, ColText, true);
	AddLine(FString::Printf(TEXT("主动 %d/%d（硬上限 %d）"), Run.GetActiveCount(), Run.ActiveCap, Core.Growth.ActiveCapHard), 22, ColText, true);
	AddLine(FString::Printf(TEXT("主导流派：%s"), *Core.GetArchetypeDisplayName(Run.GetDominantArchetype())), 22, ColTitle, true);
	AddLine(FString::Printf(TEXT("保底计数：%d/%d ｜ 待处理升级：%d ｜ 增幅器：%d"),
		Run.PityCounter, Core.Growth.PityInterval, Run.PendingLevelUps, Run.PendingRefreshBoosts), 20, ColDim, false);
	AddLine(FString::Printf(TEXT("通用独立计数：%d ｜ 被动 %d/%d ｜ 手枪伤害 %d"),
		Run.GetGenericCount(), Run.GetPassiveCount(), Run.PassiveCap, Run.GetPistolDamage()), 20, ColDim, false);
	if (const FRiskLineRow* Risk = Run.GetActiveRiskLine())
	{
		AddLine(FString::Printf(TEXT("风险线：%s ｜ 风险 %.0f/%.0f（警告 %.0f，致命 %.0f）"),
			*Risk->DisplayName.ToString(), Run.RiskValue, Risk->MaxValue,
			Risk->WarningThreshold, Risk->FatalThreshold), 20, ColWarn, false);
	}
	AddLine(FString::Printf(TEXT("手枪词条：%s"), *Run.GetAffixSummary(EWeaponTarget::Pistol)), 19, ColDim, false);
	AddLine(FString::Printf(TEXT("小刀词条：%s"), *Run.GetAffixSummary(EWeaponTarget::Knife)), 19, ColDim, false);
	AddLine(TEXT("—— 已学技能 ——"), 20, ColDim, false);
	for (const FRougeOwnedSkill& Owned : Run.Library)
	{
		const FSkillRow* Row = Core.FindSkill(Owned.SkillId);
		const FString ArchName = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
		AddLine(FString::Printf(TEXT("· %s  Lv%d（占 %d 格）"), *Core.GetSkillDisplayName(Owned.SkillId), Owned.Level, 1), 24, ColText, true);
		AddLine(FString::Printf(TEXT("    %s · %s"), Run.IsSkillActiveType(Owned.SkillId) ? TEXT("主动") : TEXT("被动"), *ArchName), 19, ColDim, false);
	}
	if (Run.Library.Num() == 0)
	{
		AddLine(TEXT("（空）"), 22, ColDim, false);
	}
}

// =====================================================================
// 弹窗：开局六选一
// =====================================================================

void URougeUIWidget::BuildStarterModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

	AddModalText(TEXT("开局六选一"), 50, ColTitle, 0.f, true);
	if (!Core.bValid)
	{
		AddModalText(TEXT("配置表加载失败：请查看 Output Log"), 30, ColBad, 24.f, true);
		return;
	}
	AddModalText(TEXT("选择 1 个启动技能作为本局初始技能：1 级进库、占 1 格。不可刷新、不可跳过。\n选中后立即开始第 1 波。"), 24, ColText, 12.f, false);

	const TArray<FName> Cands = Run.GetStarterCandidates();
	for (int32 i = 0; i < Cands.Num() && i < 6; ++i)
	{
		const FName SkillId = Cands[i];
		const FSkillRow* Row = Core.FindSkill(SkillId);
		const FString ArchName = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
		const FString TypeName = (Row && Row->SkillType == ESkillType::Active) ? TEXT("主动") : TEXT("被动");
		const FString Label = FString::Printf(TEXT("%d 号 ｜ %s ｜ %s ｜ %s · 1 级"),
			i + 1, *Core.GetSkillDisplayName(SkillId), *ArchName, *TypeName);
		UButton* Btn = AddModalButton(Label, 27, 860.f, 68.f, true, BtnBlue, i == 0 ? 18.f : 8.f);
		switch (i)
		{
		case 0: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter0); break;
		case 1: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter1); break;
		case 2: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter2); break;
		case 3: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter3); break;
		case 4: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter4); break;
		case 5: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnStarter5); break;
		default: break;
		}
	}
	if (Cands.Num() == 0)
	{
		AddModalText(TEXT("没有找到任何启动技能（请检查 DT_Skill 的 IsStarter 列）"), 28, ColBad, 24.f, true);
	}
	AddModalText(TEXT("启动技能只用于开局六选一，不会进入普通三选一池。"), 20, ColDim, 18.f, false);
}

// =====================================================================
// 弹窗：升级三选一（含替换选丢弃）
// =====================================================================

void URougeUIWidget::BuildDraftModal()
{
	ARougeGameMode* GM = GameMode.Get();
	if (GM->IsReplacePickPending())
	{
		BuildDraftReplaceModal();
		return;
	}

	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const FRougeDraft& Draft = Run.Draft;

	AddModalText(TEXT("升级！三选一"), 46, ColTitle, 0.f, true);

	const TCHAR* StateName = TEXT("未满");
	if (Draft.State == ESkillLibraryState::NearFull) { StateName = TEXT("接近满"); }
	else if (Draft.State == ESkillLibraryState::Full) { StateName = TEXT("已满"); }
	AddModalText(FString::Printf(TEXT("技能库：%s ｜ 占格 %d/%d（硬上限 %d） ｜ 主动 %d/%d ｜ 本次剩余刷新 %d 次"),
		StateName, Run.GetSlotsUsed(), Run.LibraryCap, Core.Growth.LibraryCapHard,
		Run.GetActiveCount(), Run.ActiveCap, Draft.RefreshesLeft), 23, ColText, 10.f, false);
	if (Draft.State == ESkillLibraryState::Full)
	{
		AddModalText(TEXT("技能库已满：选择「替换」时需再指定丢弃一个已有技能（旧技能完全移除、不返还；新技能 1 级进库）。"), 21, ColWarn, 6.f, false);
	}

	const int32 NumCands = Draft.Candidates.Num();
	for (int32 i = 0; i < NumCands && i < 3; ++i)
	{
		const FRougeDraftCandidate& Cand = Draft.Candidates[i];
		const FSkillRow* Row = Core.FindSkill(Cand.SkillId);
		const FString Name = Core.GetSkillDisplayName(Cand.SkillId);
		const FString ArchName = Row ? Core.GetArchetypeDisplayName(Row->ArchetypeId) : FString();
		const FString TypeName = (Row && Row->SkillType == ESkillType::Active) ? TEXT("主动") : TEXT("被动");

		FString Line1;
		FString Line2;
		FLinearColor Bg = BtnBlue;
		if (Cand.Category == ERougeDraftCategory::GoldFallback)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 金币 +%d"), i + 1, Cand.ToLevel);
			Line2 = TEXT("没有可用技能时提供补给");
			Bg = BtnGold;
		}
		else if (Cand.Category == ERougeDraftCategory::NewUnlock)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 新技能「%s」"), i + 1, *Name);
			Line2 = FString::Printf(TEXT("%s · %s · 1 级进库（占 1 格）"), *ArchName, *TypeName);
			Bg = BtnBlue;
		}
		else if (Cand.Category == ERougeDraftCategory::Upgrade)
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 升级「%s」Lv%d → Lv%d"), i + 1, *Name, Cand.FromLevel, Cand.ToLevel);
			Line2 = FString::Printf(TEXT("%s · %s · 仍占 1 格"), *ArchName, *TypeName);
			Bg = BtnGreen;
		}
		else
		{
			Line1 = FString::Printf(TEXT("%d 号位 ｜ 替换解锁「%s」"), i + 1, *Name);
			Line2 = FString::Printf(TEXT("%s · %s · 1 级进库（点击后选择要丢弃的技能）"), *ArchName, *TypeName);
			Bg = BtnGold;
		}
		if (Row && !Row->Description.IsEmpty())
		{
			Line2 += FString::Printf(TEXT("\n%s"), *Row->Description);
		}

		UButton* Btn = AddModalButton(Line1 + TEXT("\n") + Line2, 25, 940.f, 108.f, true, Bg, i == 0 ? 20.f : 10.f);
		switch (i)
		{
		case 0: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft0); break;
		case 1: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft1); break;
		case 2: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDraft2); break;
		default: break;
		}
	}

	if (NumCands == 0)
	{
		AddModalText(TEXT("当前没有任何可选的候选（技能全部满级，或已达占格硬上限）。"), 28, ColBad, 26.f, true);
		UButton* SkipBtn = AddModalButton(TEXT("跳过本次升级"), 28, 360.f, 64.f, true, BtnBlue, 20.f);
		SkipBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnSkipClicked);
	}

	// 刷新（每次升级免费次数读 DT_GrowthParams.FreeRefreshCount；用完后按钮不可用）
	const bool bCanRefresh = Draft.RefreshesLeft > 0;
	const FString RefreshLabel = bCanRefresh
		? FString::Printf(TEXT("刷新候选（剩余 %d 次）"), Draft.RefreshesLeft)
		: FString(TEXT("刷新（次数已用完）"));
	UButton* RefreshBtn = AddModalButton(RefreshLabel, 26, 420.f, 60.f, bCanRefresh, bCanRefresh ? BtnBlue : BtnGray, 22.f);
	RefreshBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnRefreshClicked);

	AddModalText(TEXT("1 主导 · 2 随机 · 3 优先混搭"), 20, ColDim, 18.f, false);
	AddModalText(TEXT("刷新不会重置保底计数；选中后立即生效并恢复战斗。"), 20, ColDim, 4.f, false);
	if (Draft.bPityActive)
	{
		AddModalText(FString::Printf(TEXT("★ 本次为保底三选一：1 号位必为「%s」流派专属技能（仍受池/上限/满库规则约束）"),
			*Core.GetArchetypeDisplayName(Run.GetPityArchetype())), 22, ColWarn, 8.f, true);
	}
	if (Draft.SlotWeightDominantBonus > 0.f)
	{
		AddModalText(FString::Printf(TEXT("★ 倾向增幅器已生效：本次刷新主导权重相对 +%.0f%%，用后消耗"),
			Draft.SlotWeightDominantBonus * 100.f), 22, ColWarn, 4.f, true);
	}
}

void URougeUIWidget::BuildDraftReplaceModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const FName NewSkillId = GM->GetPendingReplaceSkillId();
	const FSkillRow* NewRow = Core.FindSkill(NewSkillId);
	const FString NewName = Core.GetSkillDisplayName(NewSkillId);
	const FString NewArch = NewRow ? Core.GetArchetypeDisplayName(NewRow->ArchetypeId) : FString();
	const FString NewType = (NewRow && NewRow->SkillType == ESkillType::Active) ? TEXT("主动") : TEXT("被动");

	AddModalText(TEXT("选择要丢弃的技能"), 46, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("新技能「%s」（%s · %s）将以 1 级进库、占 1 格。\n被丢弃的技能将完全移除，不返还等级与占格；替换后的占格与主动数不得超过上限。"),
		*NewName, *NewArch, *NewType), 24, ColText, 12.f, false);

	const TArray<FName> Options = Run.GetValidDiscardOptions(NewSkillId);
	for (int32 i = 0; i < Options.Num() && i < 12; ++i)
	{
		const FName OldId = Options[i];
		const FSkillRow* OldRow = Core.FindSkill(OldId);
		const int32 OldLevel = Run.GetSkillLevel(OldId);
		const FString OldArch = OldRow ? Core.GetArchetypeDisplayName(OldRow->ArchetypeId) : FString();
		const FString OldType = Run.IsSkillActiveType(OldId) ? TEXT("主动") : TEXT("被动");
		const FString Label = FString::Printf(TEXT("丢弃「%s」Lv%d（占 %d 格 · %s · %s）"),
			*Core.GetSkillDisplayName(OldId), OldLevel, 1, *OldType, *OldArch);
		UButton* Btn = AddModalButton(Label, 25, 900.f, 62.f, true, BtnRed, i == 0 ? 20.f : 8.f);
		switch (i)
		{
		case 0: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard0); break;
		case 1: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard1); break;
		case 2: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard2); break;
		case 3: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard3); break;
		case 4: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard4); break;
		case 5: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard5); break;
		case 6: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard6); break;
		case 7: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard7); break;
		case 8: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard8); break;
		case 9: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard9); break;
		case 10: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard10); break;
		case 11: Btn->OnClicked.AddDynamic(this, &URougeUIWidget::OnDiscard11); break;
		default: break;
		}
	}
	if (Options.Num() == 0)
	{
		AddModalText(TEXT("没有可以丢弃的技能（不存在合法替换方案）。"), 26, ColBad, 22.f, true);
	}

	UButton* CancelBtn = AddModalButton(TEXT("返回（放弃这次替换）"), 26, 420.f, 58.f, true, BtnGray, 22.f);
	CancelBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnCancelReplaceClicked);
}

// =====================================================================
// 弹窗：层末商店
// =====================================================================

void URougeUIWidget::BuildShopModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

	AddModalText(FString::Printf(TEXT("补给商店 · %s"), *Core.GetFloorDisplayName(Run.GetFloorId())), 42, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("持有金币：%d ｜ 本店上架 %d 件（同件不重复） ｜ 可锁定 %d 件（下次进店保留，未锁定的离店作废）"),
		Run.Gold, Run.ShopStock.Num(), Core.Tuning.ShopLockCount), 23, ColText, 10.f, false);
	AddModalText(TEXT("每次购买后该商品价格按表上涨；购买次数达到限购后售罄。"), 20, ColDim, 4.f, false);

	const float StatPct = Core.Tuning.StatBoostPistolDamagePct * 100.f;
	const int32 NumStock = FMath::Min(Run.ShopStock.Num(), 8);
	for (int32 i = 0; i < NumStock; ++i)
	{
		const FName ItemId = Run.ShopStock[i];
		const FShopItemRow* Row = Core.ShopItems.Find(ItemId);
		if (!Row)
		{
			continue;
		}
		const FString Name = Core.GetShopItemDisplayName(ItemId);
		const FString CatName = GetCategoryName(Row->Category);
		const int32 Price = Run.GetItemPrice(ItemId);
		const int32 Count = Run.GetItemPurchaseCount(ItemId);
		const int32 Limit = Run.GetItemPurchaseLimit(ItemId);
		const bool bSoldOut = Run.IsItemSoldOut(ItemId);
		const bool bLocked = Run.IsItemLocked(ItemId);
		const bool bEnabledCat = FRougeRun::IsCategoryEnabled(Row->Category);

		FString LimitText;
		if (Row->Category == EShopCategory::Revive)
		{
			LimitText = FString::Printf(TEXT("当前持有 %d/%d"), Run.RevivesRemaining, FRougeRun::MaxRevives);
		}
		else
		{
			LimitText = Limit > 0 ? FString::Printf(TEXT("限购 %d/%d"), Count, Limit)
				: FString::Printf(TEXT("已购 %d 次 · 不限购"), Count);
		}
		FString Line1 = FString::Printf(TEXT("【%d】%s ｜ %d 金币 ｜ %s%s"),
			i + 1, *Name, Price, *LimitText, bLocked ? TEXT(" ｜ 已锁定") : TEXT(""));

		FString Reason;
		const bool bCanBuy = Run.CanBuyItem(ItemId, &Reason);
		FString Line2;
		FLinearColor Line2Color = ColOk;
		if (!bEnabledCat)
		{
			Line2 = FString::Printf(TEXT("类别：%s ｜ 该类别未开放"), *CatName);
			Line2Color = ColWarn;
		}
		else if (bSoldOut)
		{
			Line2 = FString::Printf(TEXT("类别：%s ｜ 已售罄"), *CatName);
			Line2Color = ColBad;
		}
		else if (!bCanBuy)
		{
			Line2 = FString::Printf(TEXT("类别：%s ｜ %s"), *CatName, *Reason);
			Line2Color = ColBad;
		}
		else
		{
			switch (Row->Category)
			{
			case EShopCategory::RiskMitigation:
			{
				float Mitigation = Core.Tuning.RiskMitigationAmount;
				if (Run.ActiveRiskLineId == FName(TEXT("RISK_03"))) Mitigation = Core.Tuning.FoundryShopCooling;
				else if (Run.ActiveRiskLineId == FName(TEXT("RISK_02"))) Mitigation = Core.Tuning.ThunderShopVent;
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：风险值 -%.0f（占位，缓解致命线）"), *CatName, Mitigation);
				break;
			}
			case EShopCategory::RefreshTicket:
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：下一次升级三选一额外 +1 次刷新（可累加）"), *CatName);
				break;
			case EShopCategory::PassiveSlot:
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：被动容量 +%d（每局限购 1 次；不绕过满库替换、不破硬上限）"),
					*CatName, Core.Tuning.PassiveSlotIncrement);
				break;
			case EShopCategory::AffixReroll:
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：选一条词条重塑、锁定另一条；价格按表递增"), *CatName);
				break;
			case EShopCategory::StatBoost:
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：手枪伤害 +%.0f%%（占位，可多次叠加）"), *CatName, StatPct);
				break;
			case EShopCategory::RefreshBoost:
				Line2 = FString::Printf(TEXT("类别：%s ｜ 效果：下一次刷新主导权重相对 +%.0f%%，只作用一次"),
					*CatName, Core.Growth.RefreshDominantBonus * 100.f);
				break;
			case EShopCategory::Revive:
				Line2 = TEXT("补充 1 次重生机会，死亡后从本层电梯重新开始");
				break;
			default:
				Line2 = FString::Printf(TEXT("类别：%s"), *CatName);
				break;
			}
		}

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		USizeBox* InfoSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		InfoSize->SetWidthOverride(900.f);
		UVerticalBox* InfoBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = InfoBox->AddChildToVerticalBox(MakeText(Line1, 24, ColText, true)))
		{
			S->SetHorizontalAlignment(HAlign_Left);
		}
		if (UVerticalBoxSlot* S = InfoBox->AddChildToVerticalBox(MakeText(Line2, 20, Line2Color, false)))
		{
			S->SetHorizontalAlignment(HAlign_Left);
			S->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
		InfoSize->SetContent(InfoBox);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(InfoSize))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}

		const FString BuyLabel = bCanBuy ? FString::Printf(TEXT("购买 %d 金币"), Price) : FString(TEXT("不可购买"));
		UButton* BuyBtn = MakeButton(BuyLabel, 22, 210.f, 58.f, bCanBuy, bCanBuy ? BtnGreen : BtnGray);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(BuyBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}
		switch (i)
		{
		case 0: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy0); break;
		case 1: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy1); break;
		case 2: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy2); break;
		case 3: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy3); break;
		case 4: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy4); break;
		case 5: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy5); break;
		case 6: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy6); break;
		case 7: BuyBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopBuy7); break;
		default: break;
		}

		const FString LockLabel = bLocked ? FString(TEXT("已锁定·解锁")) : FString(TEXT("锁定"));
		UButton* LockBtn = MakeButton(LockLabel, 22, 170.f, 58.f, !bSoldOut, bLocked ? BtnGold : BtnBlue);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(LockBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock0); break;
		case 1: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock1); break;
		case 2: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock2); break;
		case 3: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock3); break;
		case 4: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock4); break;
		case 5: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock5); break;
		case 6: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock6); break;
		case 7: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLock7); break;
		default: break;
		}

		AddModalWidget(RowBox, 7.f);
	}

	if (!GM->GetShopMessage().IsEmpty())
	{
		AddModalText(GM->GetShopMessage(), 25, ColWarn, 14.f, true);
	}

	// 底部按钮区
	UHorizontalBox* BtnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BtnRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	if (Run.bAscendConfirmPending)
	{
		const int32 NextIdx = Run.FloorIndex + 1;
		const FString NextText = Core.FloorOrder.IsValidIndex(NextIdx)
			? FString::Printf(TEXT("%s（%s）"), *Core.GetFloorDisplayName(Core.GetFloorIdByIndex(NextIdx)), *Core.GetFloorIdByIndex(NextIdx).ToString())
			: FString(TEXT("（无，已是最后一层）"));
		AddModalText(FString::Printf(TEXT("二次确认：现在从 %s 上楼，进入 %s？\n新层从第 1 波重新开始；本店未锁定商品与锁定状态将清空。"),
			*Core.GetFloorDisplayName(Run.GetFloorId()), *NextText), 26, ColWarn, 16.f, true);

		UButton* ConfirmBtn = MakeButton(TEXT("确认上楼"), 28, 320.f, 64.f, true, BtnGreen);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(ConfirmBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		ConfirmBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendConfirmClicked);

		UButton* CancelBtn = MakeButton(TEXT("取消"), 28, 220.f, 64.f, true, BtnGray);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(CancelBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		CancelBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendCancelClicked);
		AddModalWidget(BtnRow, 12.f);
	}
	else
	{
		UButton* LeaveBtn = MakeButton(TEXT("离开商店"), 27, 260.f, 62.f, true, BtnGray);
		if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(LeaveBtn))
		{
			S->SetPadding(FMargin(10.f, 0.f));
		}
		LeaveBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnShopLeaveClicked);

		if (!GM->HasLift())
		{
			UButton* AscendBtn = MakeButton(TEXT("确认上楼"), 27, 280.f, 62.f, true, BtnGold);
			if (UHorizontalBoxSlot* S = BtnRow->AddChildToHorizontalBox(AscendBtn))
			{
				S->SetPadding(FMargin(10.f, 0.f));
			}
			AscendBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAscendRequestClicked);
		}
		AddModalWidget(BtnRow, 18.f);

		AddModalText(FString::Printf(TEXT("词条概率（占位概率表）：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%%；风险线激活时缓解品稳定上架。"),
			Core.Tuning.AffixCommonChance * 100.f, Core.Tuning.AffixRareChance * 100.f,
			Core.Tuning.AffixEpicChance * 100.f), 19, ColDim, 14.f, false);
	}
}

// =====================================================================
// 弹窗：M3 武器词条重塑（选一条重塑 / 锁定另一条）
// =====================================================================

void URougeUIWidget::BuildAffixRerollModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();
	const EWeaponTarget W = GM->GetPendingAffixWeapon();
	const FString WeaponName = W == EWeaponTarget::Knife ? TEXT("小刀") : TEXT("初始手枪");
	const TArray<FRougeAffix>& Arr = Run.GetAffixes(W);

	AddModalText(TEXT("武器词条重塑"), 46, ColTitle, 0.f, true);
	AddModalText(FString::Printf(TEXT("武器：%s ｜ 点「重塑这条」，另一条会自动锁定；被锁定的词条要先解锁才能再重塑。"),
		*WeaponName), 24, ColText, 12.f, false);
	AddModalText(FString::Printf(TEXT("占位概率：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%% ｜ 效果：普通 %.0f%% / 稀有 %.0f%% / 史诗 %.0f%%"),
		Core.Tuning.AffixCommonChance * 100.f, Core.Tuning.AffixRareChance * 100.f, Core.Tuning.AffixEpicChance * 100.f,
		Core.Tuning.AffixCommonStatPct * 100.f, Core.Tuning.AffixRareStatPct * 100.f,
		Core.Tuning.AffixEpicStatPct * 100.f), 20, ColDim, 8.f, false);

	const int32 Num = FMath::Min(Arr.Num(), 4);
	for (int32 i = 0; i < Num; ++i)
	{
		const FRougeAffix& A = Arr[i];
		const FString Info = FString::Printf(TEXT("第 %d 条 ｜ %s词条 ｜ 伤害 +%.0f%% ｜ %s"),
			i + 1, *FRougeCore::GetAffixRarityName(A.Rarity), A.StatPct * 100.f,
			A.bLocked ? TEXT("已锁定") : TEXT("未锁定"));

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		USizeBox* InfoSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		InfoSize->SetWidthOverride(560.f);
		InfoSize->SetContent(MakeText(Info, 23, A.bLocked ? ColWarn : ColText, true));
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(InfoSize))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}

		UButton* RerollBtn = MakeButton(TEXT("重塑这条"), 22, 200.f, 58.f, !A.bLocked, A.bLocked ? BtnGray : BtnGreen);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(RerollBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix0); break;
		case 1: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix1); break;
		case 2: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix2); break;
		case 3: RerollBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffix3); break;
		default: break;
		}

		const FString LockLabel = A.bLocked ? TEXT("解锁") : TEXT("锁定");
		UButton* LockBtn = MakeButton(LockLabel, 22, 150.f, 58.f, true, A.bLocked ? BtnGold : BtnBlue);
		if (UHorizontalBoxSlot* S = RowBox->AddChildToHorizontalBox(LockBtn))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		switch (i)
		{
		case 0: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock0); break;
		case 1: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock1); break;
		case 2: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock2); break;
		case 3: LockBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixLock3); break;
		default: break;
		}
		AddModalWidget(RowBox, 12.f);
	}

	if (!GM->GetAffixMessage().IsEmpty())
	{
		AddModalText(GM->GetAffixMessage(), 25, ColWarn, 16.f, true);
	}
	UButton* BackBtn = AddModalButton(TEXT("返回商店"), 27, 320.f, 62.f, true, BtnGray, 20.f);
	BackBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnAffixBackClicked);
}

// =====================================================================
// 弹窗：阵亡结算
// =====================================================================

void URougeUIWidget::BuildDeathModal()
{
	ARougeGameMode* GM = GameMode.Get();
	const FRougeCore& Core = GM->GetCore();
	const FRougeRun& Run = GM->GetRun();

	const bool bRiskDeath = GM->IsRiskFatalDeath();
	AddModalText(bRiskDeath ? TEXT("风险失控") : TEXT("你已阵亡"), 56, ColBad, 0.f, true);
	if (bRiskDeath)
	{
		AddModalText(TEXT("风险值达到致命阈值，本局失败（商店的风险缓解品可降低风险值）。"), 24, ColWarn, 10.f, false);
	}
	AddModalText(FString::Printf(TEXT("%s（%s） ｜ 第 %d/%d 波 ｜ 剩余生命 %d/%d"),
		*Core.GetFloorDisplayName(Run.GetFloorId()), *Run.GetFloorId().ToString(),
		Run.WaveIndex, Run.GetWaveCount(), Run.PlayerHP, Run.GetPlayerMaxHP()), 26, ColText, 16.f, false);
	AddModalText(FString::Printf(TEXT("击杀 %d 只敌人 ｜ 等级 Lv%d ｜ 金币 %d ｜ 技能库 %d/%d 格 ｜ 主动 %d/%d"),
		GM->GetKillsThisRun(), Run.Level, Run.Gold, Run.GetSlotsUsed(), Run.LibraryCap, Run.GetActiveCount(), Run.ActiveCap), 26, ColText, 10.f, false);

	UButton* RestartBtn = AddModalButton(TEXT("重新开始"), 30, 380.f, 70.f, true, BtnBlue, 26.f);
	RestartBtn->OnClicked.AddDynamic(this, &URougeUIWidget::OnRestartClicked);
	AddModalText(TEXT("重新开始会重新载入关卡，回到开局六选一（本局技能库、金币、商品购买次数全部清空）。"), 20, ColDim, 16.f, false);
}

// =====================================================================
// 按钮回调：统一转发给 ARougeGameMode::UI_*（状态校验在 GameMode 内再做一次，防连点）
// =====================================================================

#define ROUGE_UI_FORWARD(Name, Method) \
	void URougeUIWidget::Name() { if (ARougeGameMode* GM = GameMode.Get()) { GM->Method(); } }

#define ROUGE_UI_FORWARD_IDX(Name, Method, Index) \
	void URougeUIWidget::Name() { if (ARougeGameMode* GM = GameMode.Get()) { GM->Method(Index); } }

ROUGE_UI_FORWARD_IDX(OnStarter0, UI_SelectStarter, 0)
ROUGE_UI_FORWARD_IDX(OnStarter1, UI_SelectStarter, 1)
ROUGE_UI_FORWARD_IDX(OnStarter2, UI_SelectStarter, 2)
ROUGE_UI_FORWARD_IDX(OnStarter3, UI_SelectStarter, 3)
ROUGE_UI_FORWARD_IDX(OnStarter4, UI_SelectStarter, 4)
ROUGE_UI_FORWARD_IDX(OnStarter5, UI_SelectStarter, 5)

ROUGE_UI_FORWARD_IDX(OnDraft0, UI_DraftPick, 0)
ROUGE_UI_FORWARD_IDX(OnDraft1, UI_DraftPick, 1)
ROUGE_UI_FORWARD_IDX(OnDraft2, UI_DraftPick, 2)

ROUGE_UI_FORWARD_IDX(OnDiscard0, UI_DraftPickDiscard, 0)
ROUGE_UI_FORWARD_IDX(OnDiscard1, UI_DraftPickDiscard, 1)
ROUGE_UI_FORWARD_IDX(OnDiscard2, UI_DraftPickDiscard, 2)
ROUGE_UI_FORWARD_IDX(OnDiscard3, UI_DraftPickDiscard, 3)
ROUGE_UI_FORWARD_IDX(OnDiscard4, UI_DraftPickDiscard, 4)
ROUGE_UI_FORWARD_IDX(OnDiscard5, UI_DraftPickDiscard, 5)
ROUGE_UI_FORWARD_IDX(OnDiscard6, UI_DraftPickDiscard, 6)
ROUGE_UI_FORWARD_IDX(OnDiscard7, UI_DraftPickDiscard, 7)
ROUGE_UI_FORWARD_IDX(OnDiscard8, UI_DraftPickDiscard, 8)
ROUGE_UI_FORWARD_IDX(OnDiscard9, UI_DraftPickDiscard, 9)
ROUGE_UI_FORWARD_IDX(OnDiscard10, UI_DraftPickDiscard, 10)
ROUGE_UI_FORWARD_IDX(OnDiscard11, UI_DraftPickDiscard, 11)

ROUGE_UI_FORWARD(OnRefreshClicked, UI_DraftRefresh)
ROUGE_UI_FORWARD(OnSkipClicked, UI_DraftSkip)
ROUGE_UI_FORWARD(OnCancelReplaceClicked, UI_DraftCancelReplace)

ROUGE_UI_FORWARD_IDX(OnShopBuy0, UI_ShopBuy, 0)
ROUGE_UI_FORWARD_IDX(OnShopBuy1, UI_ShopBuy, 1)
ROUGE_UI_FORWARD_IDX(OnShopBuy2, UI_ShopBuy, 2)
ROUGE_UI_FORWARD_IDX(OnShopBuy3, UI_ShopBuy, 3)
ROUGE_UI_FORWARD_IDX(OnShopBuy4, UI_ShopBuy, 4)
ROUGE_UI_FORWARD_IDX(OnShopBuy5, UI_ShopBuy, 5)
ROUGE_UI_FORWARD_IDX(OnShopBuy6, UI_ShopBuy, 6)
ROUGE_UI_FORWARD_IDX(OnShopBuy7, UI_ShopBuy, 7)

ROUGE_UI_FORWARD_IDX(OnShopLock0, UI_ShopToggleLock, 0)
ROUGE_UI_FORWARD_IDX(OnShopLock1, UI_ShopToggleLock, 1)
ROUGE_UI_FORWARD_IDX(OnShopLock2, UI_ShopToggleLock, 2)
ROUGE_UI_FORWARD_IDX(OnShopLock3, UI_ShopToggleLock, 3)
ROUGE_UI_FORWARD_IDX(OnShopLock4, UI_ShopToggleLock, 4)
ROUGE_UI_FORWARD_IDX(OnShopLock5, UI_ShopToggleLock, 5)
ROUGE_UI_FORWARD_IDX(OnShopLock6, UI_ShopToggleLock, 6)
ROUGE_UI_FORWARD_IDX(OnShopLock7, UI_ShopToggleLock, 7)

ROUGE_UI_FORWARD(OnShopLeaveClicked, UI_ShopLeave)
ROUGE_UI_FORWARD(OnAscendRequestClicked, UI_ShopRequestAscend)
ROUGE_UI_FORWARD(OnAscendConfirmClicked, UI_ShopConfirmAscend)
ROUGE_UI_FORWARD(OnAscendCancelClicked, UI_ShopCancelAscend)
ROUGE_UI_FORWARD(OnRestartClicked, UI_RestartRun)

// M3：武器词条重塑子界面
ROUGE_UI_FORWARD_IDX(OnAffix0, UI_AffixRerollPick, 0)
ROUGE_UI_FORWARD_IDX(OnAffix1, UI_AffixRerollPick, 1)
ROUGE_UI_FORWARD_IDX(OnAffix2, UI_AffixRerollPick, 2)
ROUGE_UI_FORWARD_IDX(OnAffix3, UI_AffixRerollPick, 3)

ROUGE_UI_FORWARD_IDX(OnAffixLock0, UI_AffixRerollToggleLock, 0)
ROUGE_UI_FORWARD_IDX(OnAffixLock1, UI_AffixRerollToggleLock, 1)
ROUGE_UI_FORWARD_IDX(OnAffixLock2, UI_AffixRerollToggleLock, 2)
ROUGE_UI_FORWARD_IDX(OnAffixLock3, UI_AffixRerollToggleLock, 3)

ROUGE_UI_FORWARD(OnAffixBackClicked, UI_AffixRerollBack)

#undef ROUGE_UI_FORWARD
#undef ROUGE_UI_FORWARD_IDX
