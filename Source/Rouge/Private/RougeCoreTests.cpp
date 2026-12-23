// 《余烬回路》M2 规则核心自动化测试（不依赖世界/界面，只用 8 张正式表 + 灰盒调参表）
// 运行方式：编辑器内 工具 → 会话前端 → 自动化测试，或 ue-mcp editor.run_automation_tests(filter:"Rouge")
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RougeCore.h"
#include "RougeCombat.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"

namespace
{
	const EAutomationTestFlags GRougeTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	bool NearF(float A, float B, float Tol = 0.002f)
	{
		return FMath::Abs(A - B) <= Tol;
	}

	FRougeRun MakeRun(const FRougeCore& Core, int32 Seed)
	{
		FRougeRun Run;
		Run.Init(&Core, Seed);
		const TArray<FName> Cands = Run.GetStarterCandidates();
		if (Cands.Num() > 0)
		{
			Run.SelectStarter(Cands[0]);
		}
		return Run;
	}

	/** 在指定流派里找一个普通池技能（bWantActive 指定主动/被动） */
	FName FindNormalPoolSkill(const FRougeCore& Core, FName ArchId, bool bWantActive, const TArray<FName>& Exclude)
	{
		for (const FName& Id : Core.SkillOrder)
		{
			if (Exclude.Contains(Id))
			{
				continue;
			}
			const FSkillRow* Row = Core.FindSkill(Id);
			if (!Row || !Row->InNormalPool || Row->ArchetypeId != ArchId)
			{
				continue;
			}
			if ((Row->SkillType == ESkillType::Active) == bWantActive)
			{
				return Id;
			}
		}
		return NAME_None;
	}

	/** 在任意流派里找一个普通池被动技能 */
	FName FindAnyPassiveNormalPoolSkill(const FRougeCore& Core, const TArray<FName>& Exclude)
	{
		for (const FName& Id : Core.SkillOrder)
		{
			if (Exclude.Contains(Id))
			{
				continue;
			}
			const FSkillRow* Row = Core.FindSkill(Id);
			if (Row && Row->InNormalPool && Row->SkillType == ESkillType::Passive)
			{
				return Id;
			}
		}
		return NAME_None;
	}
}

// =====================================================================
// 1. 配置加载：8 张正式表 + 调参表都能从 /Game/Data 与 /Game/Greybox/Data 读到
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeCoreLoadTest, "Rouge.Core.LoadTables", GRougeTestFlags)
bool FRougeCoreLoadTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	for (const FString& Err : Core.LoadErrors)
	{
		AddError(FString::Printf(TEXT("配置加载错误：%s"), *Err));
	}
	TestTrue(TEXT("配置全部加载成功"), Core.bValid);
	TestEqual(TEXT("流派表行数"), Core.Archetypes.Num(), 7);
	TestEqual(TEXT("非通用流派数"), Core.ArchetypeOrder.Num() - (Core.IsGenericArchetype(FName(TEXT("ARCH_GENERIC"))) ? 1 : 0), 6);
	TestEqual(TEXT("技能表行数"), Core.Skills.Num(), 43);
	TestEqual(TEXT("楼层表行数"), Core.Floors.Num(), 5);
	TestEqual(TEXT("波次表行数"), Core.Waves.Num(), 13);
	TestEqual(TEXT("商店表行数"), Core.ShopItems.Num(), 9);
	TestEqual(TEXT("三态权重行数"), Core.DraftStates.Num(), 3);

	// 成长参数必须来自表（对照 M0 占位数据）
	TestEqual(TEXT("技能库默认上限"), Core.Growth.LibraryCapDefault, 8);
	TestEqual(TEXT("主动默认上限"), Core.Growth.ActiveCapDefault, 3);
	TestEqual(TEXT("技能库硬上限"), Core.Growth.LibraryCapHard, 11);
	TestEqual(TEXT("主动硬上限"), Core.Growth.ActiveCapHard, 4);
	TestTrue(TEXT("主导基础权重"), NearF(Core.Growth.BaseWeightDominant, 0.50f));
	TestTrue(TEXT("通用基础权重"), NearF(Core.Growth.BaseWeightGeneric, 0.25f));
	TestTrue(TEXT("其他基础权重"), NearF(Core.Growth.BaseWeightOther, 0.25f));
	TestTrue(TEXT("主导封顶"), NearF(Core.Growth.DominantWeightCap, 0.70f));
	TestEqual(TEXT("保底间隔"), Core.Growth.PityInterval, 3);
	TestEqual(TEXT("免费刷新次数"), Core.Growth.FreeRefreshCount, 1);

	// 调参表 M2 字段（占位数值）
	TestTrue(TEXT("手枪伤害占位值 > 0"), Core.Tuning.PistolDamage > 0.f);
	TestTrue(TEXT("玩家生命占位值 > 0"), Core.Tuning.PlayerMaxHP > 0.f);
	TestTrue(TEXT("商店上架件数 >= 1"), Core.Tuning.ShopStockCount >= 1);

	// 楼层 1 第 1 波数量读表
	const FFloorRow* F1 = Core.FindFloor(FName(TEXT("F01")));
	TestTrue(TEXT("F01 存在"), F1 != nullptr);
	if (F1)
	{
		TestEqual(TEXT("F01 波数"), F1->WaveCount, 3);
		TestEqual(TEXT("F01 基础金币"), F1->GoldBase, 50);
		const FWaveRow* W1 = Core.FindWave(FName(TEXT("F01")), 1);
		TestTrue(TEXT("F01 第 1 波存在"), W1 != nullptr);
		if (W1)
		{
			TestEqual(TEXT("F01 第 1 波敌人数量"), W1->EnemyCount, 8);
		}
	}
	return true;
}

// =====================================================================
// 2. 开局六选一
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeStarterTest, "Rouge.Rules.StarterSixChoices", GRougeTestFlags)
bool FRougeStarterTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run;
	Run.Init(&Core, 12345);
	const TArray<FName> Cands = Run.GetStarterCandidates();
	TestEqual(TEXT("六选一候选数量"), Cands.Num(), 6);

	TSet<FName> ArchSet;
	for (const FName& SkillId : Cands)
	{
		const FSkillRow* Row = Core.FindSkill(SkillId);
		TestTrue(TEXT("候选技能存在"), Row != nullptr);
		if (Row)
		{
			TestTrue(TEXT("候选是启动技能"), Row->IsStarter);
			TestFalse(TEXT("启动技能不进普通池"), Row->InNormalPool);
			TestFalse(TEXT("启动技能不属于通用流派"), Core.IsGenericArchetype(Row->ArchetypeId));
			ArchSet.Add(Row->ArchetypeId);
		}
	}
	TestEqual(TEXT("六个候选分属六个流派"), ArchSet.Num(), 6);

	// 未选择前不可开三选一
	TestFalse(TEXT("没有待处理升级时不能开三选一"), Run.OpenDraft());

	// 选中第 1 个：1 级进库、占 1 格
	FString Err;
	TestTrue(TEXT("选择第 1 个启动技能成功"), Run.SelectStarter(Cands[0], &Err));
	TestEqual(TEXT("初始技能库条目数"), Run.Library.Num(), 1);
	TestEqual(TEXT("初始等级"), Run.Level, 1);
	TestEqual(TEXT("占格为 1"), Run.GetSlotsUsed(), 1);
	TestEqual(TEXT("主动数为 1"), Run.GetActiveCount(), 1);
	const FSkillRow* FirstRow = Core.FindSkill(Cands[0]);
	TestTrue(TEXT("初始流派记为所选技能流派"), FirstRow && Run.StarterArchetype == FirstRow->ArchetypeId);
	TestTrue(TEXT("初始主导流派为所选流派"), FirstRow && Run.GetDominantArchetype() == FirstRow->ArchetypeId);

	// 不能重复选择 / 不能选第二个
	TestFalse(TEXT("不能再次选择启动技能"), Run.SelectStarter(Cands[1], &Err));
	TestFalse(TEXT("不能选择非启动技能"), Run.SelectStarter(FName(TEXT("SKILL_01_01")), &Err));

	// 初始资源
	TestEqual(TEXT("初始金币 0"), Run.Gold, 0);
	TestEqual(TEXT("初始经验 0"), Run.XP, 0);
	TestEqual(TEXT("初始生命为上限"), Run.PlayerHP, Run.GetPlayerMaxHP());
	return true;
}

// =====================================================================
// 3. 2/3 号位流派桶权重：归一化 + 主导封顶 70% + 缺失桶置 0
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeSlotWeightsTest, "Rouge.Rules.SlotWeights", GRougeTestFlags)
bool FRougeSlotWeightsTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }
	FRougeRun Run;
	Run.Init(&Core, 1);

	// 三桶都有：0.50 / 0.25 / 0.25，合计 1，主导 0.50 未超 0.70 不封顶
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(true, true, true, 0.f);
		TestTrue(TEXT("三桶-主导=0.50"), NearF(W.Dominant, 0.50f));
		TestTrue(TEXT("三桶-通用=0.25"), NearF(W.Generic, 0.25f));
		TestTrue(TEXT("三桶-其他=0.25"), NearF(W.Other, 0.25f));
		TestTrue(TEXT("三桶-合计=1"), NearF(W.Sum(), 1.f));
	}
	// 没有通用桶：0.50 / 0.25 归一化 → 0.6667 / 0.3333，未超 0.70 不封顶
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(true, false, true, 0.f);
		TestTrue(TEXT("主导+其他-主导=2/3"), NearF(W.Dominant, 2.f / 3.f));
		TestTrue(TEXT("主导+其他-其他=1/3"), NearF(W.Other, 1.f / 3.f));
		TestTrue(TEXT("主导+其他-通用=0"), NearF(W.Generic, 0.f));
		TestTrue(TEXT("主导+其他-合计=1"), NearF(W.Sum(), 1.f));
	}
	// 没有其他桶：同上
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(true, true, false, 0.f);
		TestTrue(TEXT("主导+通用-主导=2/3"), NearF(W.Dominant, 2.f / 3.f));
		TestTrue(TEXT("主导+通用-通用=1/3"), NearF(W.Generic, 1.f / 3.f));
		TestTrue(TEXT("主导+通用-其他=0"), NearF(W.Other, 0.f));
	}
	// 只剩主导桶：封顶不生效（没有其他桶可分），主导=1
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(true, false, false, 0.f);
		TestTrue(TEXT("仅主导-主导=1"), NearF(W.Dominant, 1.f));
		TestTrue(TEXT("仅主导-合计=1"), NearF(W.Sum(), 1.f));
	}
	// 没有主导桶：通用 0.25 / 其他 0.25 归一化 → 0.5 / 0.5
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(false, true, true, 0.f);
		TestTrue(TEXT("无主导-通用=0.5"), NearF(W.Generic, 0.5f));
		TestTrue(TEXT("无主导-其他=0.5"), NearF(W.Other, 0.5f));
		TestTrue(TEXT("无主导-主导=0"), NearF(W.Dominant, 0.f));
	}
	// 只有通用桶
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(false, true, false, 0.f);
		TestTrue(TEXT("仅通用=1"), NearF(W.Generic, 1.f));
	}
	// 只有其他桶
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(false, false, true, 0.f);
		TestTrue(TEXT("仅其他=1"), NearF(W.Other, 1.f));
	}
	// 主导相对增幅拉高后：归一化超过 70% → 封顶 0.70，其余 0.30 按原比例（通用:其他=1:1）分摊
	// 0.50×(1+2.0)=1.50；1.50/2.00=0.75 > 0.70
	{
		const FRougeSlotWeights W = Run.ComputeSlotWeights(true, true, true, 2.0f);
		TestTrue(TEXT("封顶-主导=0.70"), NearF(W.Dominant, Core.Growth.DominantWeightCap));
		TestTrue(TEXT("封顶-通用=0.15"), NearF(W.Generic, 0.15f));
		TestTrue(TEXT("封顶-其他=0.15"), NearF(W.Other, 0.15f));
		TestTrue(TEXT("封顶-合计=1"), NearF(W.Sum(), 1.f));
	}
	return true;
}

// =====================================================================
// 4. 三选一生命周期：保底计数、免费刷新、刷新不重置保底、扣除待处理升级
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeDraftLifecycleTest, "Rouge.Rules.DraftLifecycleAndRefresh", GRougeTestFlags)
bool FRougeDraftLifecycleTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 777);
	TestEqual(TEXT("开局保底计数 0"), Run.PityCounter, 0);

	Run.AddXP(Run.GetXPToNextLevel());
	TestEqual(TEXT("升到 2 级"), Run.Level, 2);
	TestEqual(TEXT("排队 1 次升级"), Run.PendingLevelUps, 1);

	TestTrue(TEXT("打开三选一"), Run.OpenDraft());
	TestEqual(TEXT("待处理升级被消耗"), Run.PendingLevelUps, 0);
	TestEqual(TEXT("保底计数 +1"), Run.PityCounter, 1);
	TestEqual(TEXT("三选一候选数"), Run.Draft.Candidates.Num(), 3);
	TestEqual(TEXT("免费刷新次数读表"), Run.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount);
	TestTrue(TEXT("三选一进行中"), Run.Draft.bActive);

	// 1 号位：来自主导流派池
	{
		const FSkillRow* R0 = Core.FindSkill(Run.Draft.Candidates[0].SkillId);
		TestTrue(TEXT("1 号位技能存在"), R0 != nullptr);
		if (R0)
		{
			TestEqual(TEXT("1 号位属于主导流派"), R0->ArchetypeId, Run.GetDominantArchetype());
		}
	}
	// 候选不得重复
	{
		TSet<FName> Seen;
		for (const FRougeDraftCandidate& C : Run.Draft.Candidates)
		{
			TestTrue(TEXT("候选存在"), Core.FindSkill(C.SkillId) != nullptr);
			TestFalse(TEXT("候选不重复"), Seen.Contains(C.SkillId));
			Seen.Add(C.SkillId);
		}
	}
	// 未满库（空 7 格）：三态权重 0.65/0.35/0，不出现替换
	for (const FRougeDraftCandidate& C : Run.Draft.Candidates)
	{
		TestTrue(TEXT("未满库不出现替换候选"), C.Category != ERougeDraftCategory::Replace);
	}

	const int32 PityBefore = Run.PityCounter;
	for (int32 k = 0; k < Core.Growth.FreeRefreshCount; ++k)
	{
		TestTrue(TEXT("免费刷新可用"), Run.RefreshDraft());
		TestEqual(TEXT("刷新不增加也不重置保底计数"), Run.PityCounter, PityBefore);
		TestEqual(TEXT("刷新次数递减"), Run.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount - k - 1);
		TestEqual(TEXT("刷新后仍是 3 个候选"), Run.Draft.Candidates.Num(), 3);
	}
	TestFalse(TEXT("刷新次数用完后不能再刷"), Run.RefreshDraft());
	TestEqual(TEXT("刷新次数停在 0"), Run.Draft.RefreshesLeft, 0);

	// 选中第 1 项
	FString Err;
	TestTrue(TEXT("选中候选成功"), Run.ApplyDraftCandidate(0, NAME_None, &Err));
	TestFalse(TEXT("选中后三选一关闭"), Run.Draft.bActive);
	TestFalse(TEXT("不能再重复选中"), Run.ApplyDraftCandidate(0, NAME_None, &Err));

	// 三态行与三态权重读数
	{
		const FDraftStateWeightRow* NotFull = Run.FindStateRow(7);
		TestTrue(TEXT("空格 7 命中未满行"), NotFull && NearF(NotFull->NewUnlockWeight, 0.65f) && NearF(NotFull->UpgradeWeight, 0.35f) && NearF(NotFull->ReplaceWeight, 0.f));
		const FDraftStateWeightRow* NearFull = Run.FindStateRow(1);
		TestTrue(TEXT("空格 1 命中接近满行"), NearFull && NearF(NearFull->NewUnlockWeight, 0.45f) && NearF(NearFull->UpgradeWeight, 0.55f) && NearF(NearFull->ReplaceWeight, 0.f));
		const FDraftStateWeightRow* Full = Run.FindStateRow(0);
		TestTrue(TEXT("空格 0 命中已满行"), Full && NearF(Full->NewUnlockWeight, 0.f) && NearF(Full->UpgradeWeight, 0.75f) && NearF(Full->ReplaceWeight, 0.25f) && Full->MinUpgradeOptions >= 1);
	}
	return true;
}

// =====================================================================
// 5. 经验曲线与多次升级排队
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeXPQueueTest, "Rouge.Rules.XPAndLevelQueue", GRougeTestFlags)
bool FRougeXPQueueTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 1);
	const int32 Need1 = FMath::RoundToInt(Core.Tuning.XpLevelBase + Core.Tuning.XpLevelGrowth * (Run.Level - 1));
	TestEqual(TEXT("1 级升 2 级所需经验"), Run.GetXPToNextLevel(), Need1);

	Run.AddXP(Need1);
	TestEqual(TEXT("升到 2 级"), Run.Level, 2);
	TestEqual(TEXT("经验清零"), Run.XP, 0);
	TestEqual(TEXT("排队 1 次"), Run.PendingLevelUps, 1);

	const int32 Need2 = Run.GetXPToNextLevel();
	TestEqual(TEXT("2 级升 3 级所需经验"), Need2, Need1 + FMath::RoundToInt(Core.Tuning.XpLevelGrowth));
	Run.AddXP(Need2 + 10);
	TestEqual(TEXT("升到 3 级"), Run.Level, 3);
	TestEqual(TEXT("溢出经验保留 10"), Run.XP, 10);
	TestEqual(TEXT("排队 2 次"), Run.PendingLevelUps, 2);

	// 逐个打开三选一并结算
	FString Err;
	TestTrue(TEXT("第 1 次三选一"), Run.OpenDraft());
	TestEqual(TEXT("剩 1 次待处理"), Run.PendingLevelUps, 1);
	TestTrue(TEXT("第 1 次选中"), Run.ApplyDraftCandidate(0, NAME_None, &Err));
	TestTrue(TEXT("第 2 次三选一"), Run.OpenDraft());
	TestEqual(TEXT("待处理清空"), Run.PendingLevelUps, 0);
	TestTrue(TEXT("保底计数受自然专属候选影响"), Run.PityCounter == 1 || Run.PityCounter == 2);
	TestFalse(TEXT("没有待处理时不能再开"), Run.OpenDraft());
	TestTrue(TEXT("第 2 次选中"), Run.ApplyDraftCandidate(0, NAME_None, &Err));

	// 一次加大量经验：与按公式逐级扣除的结果一致
	FRougeRun Run3 = MakeRun(Core, 3);
	Run3.AddXP(1000);
	int32 SimLevel = 1;
	int32 SimXP = 1000;
	while (SimXP >= FMath::RoundToInt(Core.Tuning.XpLevelBase + Core.Tuning.XpLevelGrowth * (SimLevel - 1)))
	{
		SimXP -= FMath::RoundToInt(Core.Tuning.XpLevelBase + Core.Tuning.XpLevelGrowth * (SimLevel - 1));
		++SimLevel;
	}
	TestEqual(TEXT("大量经验连升等级一致"), Run3.Level, SimLevel);
	TestEqual(TEXT("大量经验剩余经验一致"), Run3.XP, SimXP);
	TestEqual(TEXT("待处理升级数=升的级数"), Run3.PendingLevelUps, SimLevel - 1);

	// 金币
	FRougeRun Run4 = MakeRun(Core, 4);
	Run4.AddGold(50);
	TestEqual(TEXT("加金币"), Run4.Gold, 50);
	TestTrue(TEXT("扣金币成功"), Run4.SpendGold(20));
	TestEqual(TEXT("金币剩 30"), Run4.Gold, 30);
	TestFalse(TEXT("金币不足扣款失败"), Run4.SpendGold(31));
	TestEqual(TEXT("失败不扣款"), Run4.Gold, 30);
	return true;
}

// =====================================================================
// 6. 技能库上限：满库不出新解锁、替换必须选丢弃且不返还、满 8 仍可升级到硬上限 11
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeLibraryCapsTest, "Rouge.Rules.LibraryCapsAndReplace", GRougeTestFlags)
bool FRougeLibraryCapsTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const TArray<FName> Starters = MakeRun(Core, 1).GetStarterCandidates();
	const FName Starter = Starters[0];
	const FSkillRow* StarterRow = Core.FindSkill(Starter);
	const FName Arch = StarterRow->ArchetypeId;
	TArray<FName> Exclude;
	Exclude.Add(Starter);
	const FName SameArchPassive = FindNormalPoolSkill(Core, Arch, false, Exclude);
	TestFalse(TEXT("找到同流派被动技能"), SameArchPassive.IsNone());
	Exclude.Add(SameArchPassive);
	const FName FillerPassive = FindAnyPassiveNormalPoolSkill(Core, Exclude);
	TestFalse(TEXT("找到第 3 个填充用被动技能"), FillerPassive.IsNone());

	// 满库构造：启动技能 Lv3（可升级）+ 同流派被动 Lv4（已满级）+ 填充被动 Lv1（可升级）= 3+4+1 = 8 格
	auto MakeFullRun = [&Core, Starter, Arch, SameArchPassive, FillerPassive](int32 Seed)
	{
		FRougeRun R;
		R.Init(&Core, Seed);
		R.StarterSkill = Starter;
		R.StarterArchetype = Arch;
		R.Library.Reset();
		R.Library.Add({Starter, 3});
		R.Library.Add({SameArchPassive, 4});
		R.Library.Add({FillerPassive, 1});
		for (FName Id : Core.SkillOrder)
		{
			const FSkillRow* Row = Core.FindSkill(Id);
			if (R.Library.Num() >= R.LibraryCap) break;
			if (Row && Row->InNormalPool && Row->SkillType == ESkillType::Passive && !R.IsSkillOwned(Id))
				R.Library.Add({Id, 1});
		}
		return R;
	};

	const FRougeRun Full = MakeFullRun(1);
	TestEqual(TEXT("满库占格 8"), Full.GetSlotsUsed(), 8);
	TestEqual(TEXT("剩余空格 0"), Full.GetFreeSlots(), 0);
	TestTrue(TEXT("状态为已满"), Full.GetLibraryState() == ESkillLibraryState::Full);
	TestEqual(TEXT("占格 8 仍低于硬上限 11"), Core.Growth.LibraryCapHard, 11);

	const FDraftStateWeightRow* FullRow = Full.FindStateRow(0);
	TestTrue(TEXT("找到已满行"), FullRow != nullptr);
	const int32 MinUpgrades = FullRow ? FullRow->MinUpgradeOptions : 0;

	int32 TestedUpgrade = 0;
	int32 TestedReplace = 0;
	for (int32 Attempt = 0; Attempt < 60 && (TestedUpgrade == 0 || TestedReplace == 0); ++Attempt)
	{
		FRougeRun R = MakeFullRun(100 + Attempt);
		R.PendingLevelUps = 1;
		if (!R.OpenDraft())
		{
			AddError(TEXT("满库时 OpenDraft 失败"));
			continue;
		}
		TestTrue(TEXT("满库三态=已满"), R.Draft.State == ESkillLibraryState::Full);
		TestEqual(TEXT("满库候选数 3"), R.Draft.Candidates.Num(), 3);

		int32 UpgradeCount = 0;
		for (const FRougeDraftCandidate& C : R.Draft.Candidates)
		{
			TestTrue(TEXT("满库不出现新解锁候选"), C.Category != ERougeDraftCategory::NewUnlock);
			if (C.Category == ERougeDraftCategory::Upgrade)
			{
				++UpgradeCount;
			}
			else if (C.Category == ERougeDraftCategory::Replace)
			{
				TestFalse(TEXT("替换候选不是已拥有技能"), R.IsSkillOwned(C.SkillId));
				const FSkillRow* Row = Core.FindSkill(C.SkillId);
				TestTrue(TEXT("替换候选来自普通池"), Row && Row->InNormalPool);
			}
		}
		TestTrue(TEXT("满库至少 MinUpgradeOptions 个升级选项"), UpgradeCount >= MinUpgrades);

		for (int32 i = 0; i < R.Draft.Candidates.Num(); ++i)
		{
			const FRougeDraftCandidate C = R.Draft.Candidates[i];
			if (C.Category == ERougeDraftCategory::Replace && TestedReplace == 0)
			{
				// 不指定丢弃目标 → 失败，且三选一保持打开
				FString Err;
				TestFalse(TEXT("替换不指定丢弃目标失败"), R.ApplyDraftCandidate(i, NAME_None, &Err));
				TestFalse(TEXT("丢弃目标不存在失败"), R.ApplyDraftCandidate(i, FName(TEXT("SKILL_NOT_EXIST")), &Err));
				TestTrue(TEXT("失败后三选一仍在进行"), R.Draft.bActive);

				FRougeRun T = R;
				const TArray<FName> Options = T.GetValidDiscardOptions(C.SkillId);
				TestTrue(TEXT("替换有合法丢弃选项"), Options.Num() > 0);
				if (Options.Num() > 0)
				{
					const FName Discard = Options[0];
					const int32 SlotsBefore = T.GetSlotsUsed();
					const int32 ActiveBefore = T.GetActiveCount();
					const bool bOldActive = T.IsSkillActiveType(Discard);
					Err.Reset();
					TestTrue(TEXT("指定丢弃后替换成功"), T.ApplyDraftCandidate(i, Discard, &Err));
					TestFalse(TEXT("替换后三选一关闭"), T.Draft.bActive);
					TestFalse(TEXT("旧技能完全移除"), T.IsSkillOwned(Discard));
					TestTrue(TEXT("新技能进库"), T.IsSkillOwned(C.SkillId));
					TestEqual(TEXT("新技能为 1 级"), T.GetSkillLevel(C.SkillId), 1);
					TestEqual(TEXT("替换保持占格"), T.GetSlotsUsed(), SlotsBefore);
					TestTrue(TEXT("替换后不超过硬上限"), T.GetSlotsUsed() <= Core.Growth.LibraryCapHard);
					TestEqual(TEXT("主动个数按新旧类型增减"),
						T.GetActiveCount(),
						ActiveBefore - (bOldActive ? 1 : 0) + (T.IsSkillActiveType(C.SkillId) ? 1 : 0));
					++TestedReplace;
				}
			}
			else if (C.Category == ERougeDraftCategory::Upgrade && TestedUpgrade == 0)
			{
				FRougeRun T = R;
				const int32 Lv = T.GetSkillLevel(C.SkillId);
				TestTrue(TEXT("升级前等级在 1..MaxLevel-1"), Lv >= 1 && Lv < 4);
				const int32 SlotsBefore = T.GetSlotsUsed();
				FString Err;
				TestTrue(TEXT("满 8 格仍可升级"), T.ApplyDraftCandidate(i, NAME_None, &Err));
				TestEqual(TEXT("升级后等级 +1"), T.GetSkillLevel(C.SkillId), Lv + 1);
				TestEqual(TEXT("升级占格不变"), T.GetSlotsUsed(), SlotsBefore);
				TestEqual(TEXT("此时占格为 8"), T.GetSlotsUsed(), 8);
				++TestedUpgrade;
			}
		}
	}
	TestTrue(TEXT("样本中测到了替换"), TestedReplace > 0);
	TestTrue(TEXT("样本中测到了升级"), TestedUpgrade > 0);

	// 占格达到硬上限 11：任何候选都不能让占格继续上涨（无新解锁、无升级，只能替换）
	{
		TArray<FName> Ex;
		Ex.Add(Starter);
		Ex.Add(SameArchPassive);
		const FName Passive1 = FindAnyPassiveNormalPoolSkill(Core, Ex);
		Ex.Add(Passive1);
		const FName Passive2 = FindAnyPassiveNormalPoolSkill(Core, Ex);
		TestFalse(TEXT("找到两个额外被动技能"), Passive1.IsNone() || Passive2.IsNone());

		bool bSawCandidates = false;
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			FRougeRun Cap;
			Cap.Init(&Core, 900 + Attempt);
			Cap.StarterSkill = Starter;
			Cap.StarterArchetype = Arch;
			Cap.Library.Add({Starter, 4});
			Cap.Library.Add({SameArchPassive, 4});
			Cap.Library.Add({Passive1, 3});
			Cap.LibraryCap = Core.Growth.LibraryCapHard;
			Cap.PassiveCap = Cap.LibraryCap;
			for (FName Id : Core.SkillOrder)
			{
				const FSkillRow* Row = Core.FindSkill(Id);
				if (Cap.Library.Num() >= Cap.LibraryCap) break;
				if (Row && Row->InNormalPool && Row->SkillType == ESkillType::Passive && !Cap.IsSkillOwned(Id))
					Cap.Library.Add({Id, 1});
			}
			if (Cap.GetSlotsUsed() != Core.Growth.LibraryCapHard)
			{
				AddError(TEXT("硬上限测试的技能库占格不是 11，构造有误"));
				break;
			}
			Cap.PendingLevelUps = 1;
			TestTrue(TEXT("硬上限时仍打开三选一"), Cap.OpenDraft());
			for (int32 i = 0; i < Cap.Draft.Candidates.Num(); ++i)
			{
				const FRougeDraftCandidate& C = Cap.Draft.Candidates[i];
				TestTrue(TEXT("硬上限时没有新解锁"), C.Category != ERougeDraftCategory::NewUnlock);

				if (C.Category == ERougeDraftCategory::Replace)
				{
					bSawCandidates = true;
					FRougeRun T = Cap;
					const TArray<FName> Options = T.GetValidDiscardOptions(C.SkillId);
					TestTrue(TEXT("硬上限时替换仍有合法丢弃项"), Options.Num() > 0);
					if (Options.Num() > 0)
					{
						FString Err;
						TestTrue(TEXT("硬上限时替换成功"), T.ApplyDraftCandidate(i, Options[0], &Err));
						TestTrue(TEXT("替换后不突破硬上限"), T.GetSlotsUsed() <= Core.Growth.LibraryCapHard);
					}
					break;
				}
			}
		}
		TestTrue(TEXT("硬上限样本中出现了替换候选"), bSawCandidates);
	}

	// 主动上限：已有 3 个主动（含启动技能）时，新解锁候选不出现主动技能
	{
		TArray<FName> Ex;
		Ex.Add(Starter);
		// 初始技能库：启动技能(主动) + 2 个别的流派的普通池主动技能 = 3 个主动，共 3 格
		TArray<FName> Actives;
		for (const FName& Id : Core.SkillOrder)
		{
			if (Actives.Num() >= 2)
			{
				break;
			}
			const FSkillRow* Row = Core.FindSkill(Id);
			if (Row && Row->InNormalPool && Row->SkillType == ESkillType::Active && Row->ArchetypeId != Arch)
			{
				Actives.Add(Id);
			}
		}
		TestEqual(TEXT("找到 2 个其他流派主动技能"), Actives.Num(), 2);
		if (Actives.Num() == 2)
		{
			int32 CheckedNewUnlock = 0;
			for (int32 Attempt = 0; Attempt < 40 && CheckedNewUnlock < 6; ++Attempt)
			{
				FRougeRun R;
				R.Init(&Core, 2000 + Attempt);
				R.StarterSkill = Starter;
				R.StarterArchetype = Arch;
				R.Library.Reset();
				R.Library.Add({Starter, 1});
				R.Library.Add({Actives[0], 1});
				R.Library.Add({Actives[1], 1});
				R.PendingLevelUps = 1;
				TestTrue(TEXT("主动满时打开三选一"), R.OpenDraft());
				TestEqual(TEXT("主动数=3 不超默认主动上限"), R.GetActiveCount(), Core.Growth.ActiveCapDefault);
				for (const FRougeDraftCandidate& C : R.Draft.Candidates)
				{
					if (C.Category == ERougeDraftCategory::NewUnlock)
					{
						++CheckedNewUnlock;
						TestTrue(TEXT("主动已满时新解锁候选未拥有"), !R.IsSkillOwned(C.SkillId));
						TestTrue(TEXT("主动已满时新解锁候选不能是主动技能"), !R.IsSkillActiveType(C.SkillId));
					}
				}
			}
			TestTrue(TEXT("样本中出现了新解锁候选"), CheckedNewUnlock > 0);
		}
	}
	return true;
}

// =====================================================================
// 7. 商店（M3 口径）：全品类生效、扣款/涨价、刷新券、占位伤害、金币不足
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeShopBuyTest, "Rouge.Rules.ShopPurchasePriceAndTickets", GRougeTestFlags)
bool FRougeShopBuyTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const FName Ticket(TEXT("SHOP_REFRESH_TICKET"));
	const FName Stat(TEXT("SHOP_STAT_MAXHP"));
	const FName AffixPistol(TEXT("SHOP_AFFIX_PISTOL"));
	const FName AffixKnife(TEXT("SHOP_AFFIX_KNIFE"));
	const FName RiskItem(TEXT("SHOP_RISK_01"));
	const int32 PriceTicket = Core.ShopItems[Ticket].Price;
	const int32 GrowthTicket = Core.ShopItems[Ticket].PriceGrowthPerPurchase;
	const int32 PriceStat = Core.ShopItems[Stat].Price;
	const int32 GrowthStat = Core.ShopItems[Stat].PriceGrowthPerPurchase;
	const int32 PriceAffix = Core.ShopItems[AffixPistol].Price;
	const int32 GrowthAffix = Core.ShopItems[AffixPistol].PriceGrowthPerPurchase;

	FRougeRun Run = MakeRun(Core, 5);
	Run.AddGold(1000);
	Run.ShopStock.Reset();
	Run.ShopStock.Add(Ticket);
	Run.ShopStock.Add(Stat);
	Run.ShopStock.Add(AffixKnife);
	Run.ShopStock.Add(AffixPistol);
	Run.ShopStock.Add(RiskItem);

	// M3：初始手枪与小刀在规则层都视为已装备，RequiresWeaponEquipped 校验生效
	TestTrue(TEXT("手枪已装备：手枪词条重塑可用"), Run.HasWeaponForShopItem(AffixPistol));
	TestTrue(TEXT("小刀已装备：小刀词条重塑可用"), Run.HasWeaponForShopItem(AffixKnife));
	TestTrue(TEXT("小刀词条重塑可作为上架候选"), Run.CanItemAppearInStock(AffixKnife));
	TestTrue(TEXT("M3 全品类开放（缓解品）"), FRougeRun::IsCategoryEnabled(EShopCategory::RiskMitigation));
	TestFalse(TEXT("M2 阶段性口径可回归断言"), FRougeRun::IsCategoryEnabledInM2(EShopCategory::RiskMitigation));

	// 缓解品：类别已开放，但未激活风险线时不可买
	FString Reason;
	TestFalse(TEXT("未激活风险线时缓解品不可买"), Run.BuyItem(RiskItem, &Reason));
	TestTrue(TEXT("原因写明风险线"), Reason.Contains(TEXT("风险线")));

	// 词条重塑：M3 可买，购买后进入「选一条重塑」状态，价格按表递增
	TestTrue(TEXT("手枪词条重塑可买"), Run.BuyItem(AffixPistol, &Reason));
	TestEqual(TEXT("进入手枪词条重塑"), Run.PendingAffixWeapon, EWeaponTarget::Pistol);
	TestEqual(TEXT("词条重塑价格递增"), Run.GetItemPrice(AffixPistol), PriceAffix + GrowthAffix);
	Run.PendingAffixWeapon = EWeaponTarget::None;
	TestTrue(TEXT("小刀词条重塑可买"), Run.BuyItem(AffixKnife, &Reason));
	TestEqual(TEXT("进入小刀词条重塑"), Run.PendingAffixWeapon, EWeaponTarget::Knife);
	Run.PendingAffixWeapon = EWeaponTarget::None;
	TestFalse(TEXT("不在货架的商品不可买"), Run.BuyItem(FName(TEXT("SHOP_PASSIVE_SLOT")), &Reason));
	TestEqual(TEXT("失败购买不扣金币"), Run.Gold, 1000 - PriceAffix * 2);

	// 买技能刷新券：扣款、涨价、下一次三选一多 1 次刷新
	TestTrue(TEXT("买技能刷新券"), Run.BuyItem(Ticket, &Reason));
	TestEqual(TEXT("扣款正确"), Run.Gold, 1000 - PriceAffix * 2 - PriceTicket);
	TestEqual(TEXT("价格按表上涨"), Run.GetItemPrice(Ticket), PriceTicket + GrowthTicket);
	TestEqual(TEXT("刷新券累计 1"), Run.PendingBonusRefreshes, 1);

	// 买基础数值提升：占位 +5% 手枪伤害（含词条/改造的加算公式读表）
	auto ExpectedDamage = [&Core](const FRougeRun& R) -> int32
	{
		float Mult = 1.f
			+ Core.Tuning.StatBoostPistolDamagePct * R.StatBoostCount
			+ Core.Tuning.WeaponModPistolDamagePct * R.GetWeaponModLevel(EWeaponTarget::Pistol);
		for (const FRougeAffix& A : R.GetAffixes(EWeaponTarget::Pistol))
		{
			Mult += A.StatPct;
		}
		return FMath::RoundToInt(Core.Tuning.PistolDamage * Mult);
	};
	const int32 DmgBefore = Run.GetPistolDamage();
	TestTrue(TEXT("买基础数值提升"), Run.BuyItem(Stat, &Reason));
	TestEqual(TEXT("扣款正确（基础数值提升）"), Run.Gold, 1000 - PriceAffix * 2 - PriceTicket - PriceStat);
	TestEqual(TEXT("手枪伤害按占位公式提升"), Run.GetPistolDamage(), ExpectedDamage(Run));
	TestTrue(TEXT("伤害确实提高了"), Run.GetPistolDamage() > DmgBefore);
	TestEqual(TEXT("基础数值提升涨价"), Run.GetItemPrice(Stat), PriceStat + GrowthStat);
	TestEqual(TEXT("已购次数 1"), Run.GetItemPurchaseCount(Stat), 1);

	// 再买一次刷新券与伤害提升：券累计 2 张、伤害两次叠加
	TestTrue(TEXT("第二次买刷新券"), Run.BuyItem(Ticket, &Reason));
	TestEqual(TEXT("刷新券累计 2"), Run.PendingBonusRefreshes, 2);
	TestEqual(TEXT("刷新券价格再次上涨"), Run.GetItemPrice(Ticket), PriceTicket + GrowthTicket * 2);
	TestTrue(TEXT("第二次买基础数值提升"), Run.BuyItem(Stat, &Reason));
	TestEqual(TEXT("伤害两次叠加"), Run.GetPistolDamage(), ExpectedDamage(Run));

	// 金币不足：按钮不可用并给出还差多少
	Run.Gold = 10;
	TestFalse(TEXT("金币不足买不了"), Run.BuyItem(Stat, &Reason));
	TestTrue(TEXT("原因写明金币不足"), Reason.Contains(TEXT("金币不足")));
	TestEqual(TEXT("金币不足时金币不变"), Run.Gold, 10);

	// 刷新券在下一次升级三选一时生效，且只生效一次
	Run.Gold = 500;
	Run.AddXP(Run.GetXPToNextLevel());
	TestTrue(TEXT("带着 2 张券打开三选一"), Run.OpenDraft());
	TestEqual(TEXT("刷新次数 = 免费次数 + 2 张券"), Run.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount + 2);
	TestEqual(TEXT("刷新券已消耗"), Run.PendingBonusRefreshes, 0);
	TestEqual(TEXT("保底计数 +1"), Run.PityCounter, 1);
	for (int32 k = 0; k < Core.Growth.FreeRefreshCount + 2; ++k)
	{
		TestTrue(TEXT("券兑换的刷新可用"), Run.RefreshDraft());
	}
	TestFalse(TEXT("券用完后没有额外刷新"), Run.RefreshDraft());
	TestEqual(TEXT("刷新后保底计数仍为 1"), Run.PityCounter, 1);
	FString Err;
	TestTrue(TEXT("结算当前三选一"), Run.ApplyDraftCandidate(0, NAME_None, &Err));

	Run.AddXP(Run.GetXPToNextLevel());
	TestTrue(TEXT("下一次升级再开三选一"), Run.OpenDraft());
	TestEqual(TEXT("下一次三选一不再带券"), Run.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount);
	return true;
}

// =====================================================================
// 8. 商店：上架规则（加权不重复、过滤未装备武器）、锁定保留、未锁作废、限购售罄
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeShopStockTest, "Rouge.Rules.ShopLockStockAndLimits", GRougeTestFlags)
bool FRougeShopStockTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	// 多次进店：件数、同件不重复、不出现未装备武器的小刀商品
	int32 AvailableCount = 0;
	for (const FName& Id : Core.ShopItemOrder)
	{
		FRougeRun Probe = MakeRun(Core, 1);
		if (Probe.CanItemAppearInStock(Id))
		{
			++AvailableCount;
		}
	}
	const int32 ExpectedStock = FMath::Min(Core.Tuning.ShopStockCount, AvailableCount);
	for (int32 Seed = 1; Seed <= 15; ++Seed)
	{
		FRougeRun R = MakeRun(Core, Seed);
		for (int32 Visit = 0; Visit < 4; ++Visit)
		{
			R.OpenShop();
			TestEqual(TEXT("上架件数 = min(调参表件数, 可上架商品数)"), R.ShopStock.Num(), ExpectedStock);
			TSet<FName> Seen;
			for (const FName& Id : R.ShopStock)
			{
				TestTrue(TEXT("同一货架不重复上架同件商品"), !Seen.Contains(Id));
				Seen.Add(Id);
				TestFalse(TEXT("未激活风险线时缓解品不上架"), Id == FName(TEXT("SHOP_RISK_01")));
				TestTrue(TEXT("上架商品满足 CanItemAppearInStock"), R.CanItemAppearInStock(Id) || R.IsItemLocked(Id));
			}
			R.CloseShop();
			TestEqual(TEXT("离店后货架清空"), R.ShopStock.Num(), 0);
		}
	}

	// 锁定规则
	FRougeRun Run = MakeRun(Core, 11);
	Run.AddGold(1000);
	Run.ShopStock.Reset();
	Run.ShopStock.Add(FName(TEXT("SHOP_REFRESH_TICKET")));
	Run.ShopStock.Add(FName(TEXT("SHOP_STAT_MAXHP")));
	Run.ShopStock.Add(FName(TEXT("SHOP_RISK_01")));

	TestTrue(TEXT("锁定第 1 件"), Run.ToggleShopLock(FName(TEXT("SHOP_REFRESH_TICKET"))));
	TestTrue(TEXT("第 1 件已锁定"), Run.IsItemLocked(FName(TEXT("SHOP_REFRESH_TICKET"))));
	TestTrue(TEXT("锁定第 2 件（转移锁定）"), Run.ToggleShopLock(FName(TEXT("SHOP_STAT_MAXHP"))));
	TestFalse(TEXT("同时只锁 1 件：第 1 件解锁"), Run.IsItemLocked(FName(TEXT("SHOP_REFRESH_TICKET"))));
	TestTrue(TEXT("第 2 件已锁定"), Run.IsItemLocked(FName(TEXT("SHOP_STAT_MAXHP"))));
	TestFalse(TEXT("不在货架的锁定失败"), Run.ToggleShopLock(FName(TEXT("SHOP_PASSIVE_SLOT"))));

	Run.CloseShop();
	TestTrue(TEXT("离店后锁定状态仍保留"), Run.IsItemLocked(FName(TEXT("SHOP_STAT_MAXHP"))));
	Run.OpenShop();
	TestEqual(TEXT("再次进店件数不变"), Run.ShopStock.Num(), ExpectedStock);
	TestTrue(TEXT("锁定商品下次进店保留"), Run.ShopStock.Contains(FName(TEXT("SHOP_STAT_MAXHP"))));
	TestFalse(TEXT("未锁定商品离店作废（重新随机）"), Run.IsItemLocked(FName(TEXT("SHOP_REFRESH_TICKET"))));
	TestEqual(TEXT("锁定商品仍处于锁定状态"), Run.IsItemLocked(FName(TEXT("SHOP_STAT_MAXHP"))), true);

	// 解锁：再点一次
	TestTrue(TEXT("再点一次解锁"), Run.ToggleShopLock(FName(TEXT("SHOP_STAT_MAXHP"))));
	TestFalse(TEXT("解锁后不再锁定"), Run.IsItemLocked(FName(TEXT("SHOP_STAT_MAXHP"))));

	// 限购：小刀词条重塑每局 3 次（这里直接写入已购次数来验证售罄与限购逻辑）
	FRougeRun Lim = MakeRun(Core, 12);
	Lim.AddGold(5000);
	Lim.ShopStock.Reset();
	Lim.ShopStock.Add(FName(TEXT("SHOP_AFFIX_PISTOL")));
	Lim.ShopStock.Add(FName(TEXT("SHOP_STAT_MAXHP")));
	const int32 PistolLimit = Lim.GetItemPurchaseLimit(FName(TEXT("SHOP_AFFIX_PISTOL")));
	TestEqual(TEXT("手枪词条重塑限购次数读表"), PistolLimit, Core.ShopItems[FName(TEXT("SHOP_AFFIX_PISTOL"))].MaxPurchasesPerRun);
	Lim.ShopPurchases.FindOrAdd(FName(TEXT("SHOP_AFFIX_PISTOL"))) = PistolLimit;
	TestTrue(TEXT("达到限购即售罄"), Lim.IsItemSoldOut(FName(TEXT("SHOP_AFFIX_PISTOL"))));
	TestFalse(TEXT("售罄商品不再作为上架候选"), Lim.CanItemAppearInStock(FName(TEXT("SHOP_AFFIX_PISTOL"))));
	FString Reason;
	TestFalse(TEXT("售罄商品不可买"), Lim.BuyItem(FName(TEXT("SHOP_AFFIX_PISTOL")), &Reason));
	TestFalse(TEXT("售罄商品不能锁定"), Lim.ToggleShopLock(FName(TEXT("SHOP_AFFIX_PISTOL")), &Reason));

	// 不限购（MaxPurchasesPerRun=0）：可连续购买，价格持续上涨，购买次数跨进店累计
	FRougeRun Lim2 = MakeRun(Core, 13);
	Lim2.AddGold(5000);
	Lim2.ShopStock.Reset();
	Lim2.ShopStock.Add(FName(TEXT("SHOP_STAT_MAXHP")));
	const int32 BasePrice = Core.ShopItems[FName(TEXT("SHOP_STAT_MAXHP"))].Price;
	const int32 Step = Core.ShopItems[FName(TEXT("SHOP_STAT_MAXHP"))].PriceGrowthPerPurchase;
	for (int32 k = 1; k <= 4; ++k)
	{
		TestEqual(TEXT("每次购买前价格 = 基础 + 涨价×已购次数"), Lim2.GetItemPrice(FName(TEXT("SHOP_STAT_MAXHP"))), BasePrice + Step * (k - 1));
		TestTrue(TEXT("不限购可连续购买"), Lim2.BuyItem(FName(TEXT("SHOP_STAT_MAXHP")), &Reason));
		TestEqual(TEXT("已购次数累计"), Lim2.GetItemPurchaseCount(FName(TEXT("SHOP_STAT_MAXHP"))), k);
		TestFalse(TEXT("不限购商品不会售罄"), Lim2.IsItemSoldOut(FName(TEXT("SHOP_STAT_MAXHP"))));
	}
	Lim2.CloseShop();
	TestEqual(TEXT("离店后涨价与已购次数仍累计"), Lim2.GetItemPrice(FName(TEXT("SHOP_STAT_MAXHP"))), BasePrice + Step * 4);
	return true;
}

// =====================================================================
// 9. 楼层推进：确认上楼切到 2F（读 F02 行），波次重置为 1，商店状态清空
// =====================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeAscendTest, "Rouge.Rules.AscendFloor", GRougeTestFlags)
bool FRougeAscendTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 21);
	TestEqual(TEXT("初始楼层 F01"), Run.GetFloorId(), FName(TEXT("F01")));
	TestEqual(TEXT("初始波次 1"), Run.WaveIndex, 1);
	Run.WaveIndex = 3;
	Run.AddGold(100);
	Run.ShopStock.Add(FName(TEXT("SHOP_STAT_MAXHP")));
	Run.LockedShopItem = FName(TEXT("SHOP_REFRESH_TICKET"));
	Run.bAscendConfirmPending = true;

	FString Err;
	TestTrue(TEXT("确认上楼成功"), Run.AscendFloor(&Err));
	TestEqual(TEXT("楼层切到 F02"), Run.GetFloorId(), FName(TEXT("F02")));
	TestEqual(TEXT("波次重置为 1"), Run.WaveIndex, 1);
	TestFalse(TEXT("二次确认状态清除"), Run.bAscendConfirmPending);

	const FFloorRow* F2 = Run.GetFloorRow();
	TestTrue(TEXT("F02 行读表成功"), F2 != nullptr && F2->DisplayName.ToString() == TEXT("2F标准楼层"));
	TestEqual(TEXT("F02 波数读表"), Run.GetWaveCount(), 3);
	TestEqual(TEXT("F02 基础金币读表"), F2 ? F2->GoldBase : 0, 60);
	const FWaveRow* F2W1 = Run.FindWaveRow(1);
	TestTrue(TEXT("F02 第 1 波存在"), F2W1 != nullptr && F2W1->WaveIndex == 1 && F2W1->FloorId == FName(TEXT("F02")));
	TestEqual(TEXT("旧层货架清空"), Run.ShopStock.Num(), 0);
	TestTrue(TEXT("旧层锁定清空"), Run.LockedShopItem.IsNone());
	TestEqual(TEXT("金币不清空（本局累计）"), Run.Gold, 100);
	TestEqual(TEXT("技能库保留（本局累计）"), Run.Library.Num(), 1);

	// 跳到最后一层后不能继续上楼
	TestTrue(TEXT("跳到第 5 层"), Run.JumpToFloorIndex(Core.FloorOrder.Num() - 1, &Err));
	TestFalse(TEXT("最后一层不能再上楼"), Run.AscendFloor(&Err));
	TestTrue(TEXT("提示写明已是最后一层"), Err.Contains(TEXT("最后一层")));
	return true;
}

// =====================================================================
// M3 新增自动化测试（filter "Rouge." 一并运行）
// =====================================================================

namespace
{
	/** 找第一个满足 Flags 的技能 */
	FName FindSkillBy(const FRougeCore& Core, bool bWantLethal, bool bWantExternal, EWeaponTarget WantWeapon)
	{
		for (const FName& Id : Core.SkillOrder)
		{
			const FSkillRow* Row = Core.FindSkill(Id);
			if (!Row) { continue; }
			if (bWantLethal && Row->GrantsLethalRisk) { return Id; }
			if (bWantExternal && Row->IsExternalVersion) { return Id; }
			if (WantWeapon != EWeaponTarget::None && Row->WeaponTarget == WantWeapon) { return Id; }
		}
		return NAME_None;
	}
}

// ---- 10. 保底：计数、强制出现、触发清零、刷新不重置 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3PityTest, "Rouge.M3.PityTriggerAndRefresh", GRougeTestFlags)
bool FRougeM3PityTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 42);
	TestEqual(TEXT("开局保底计数 0"), Run.PityCounter, 0);
	FString Err;
	for (int32 i = 0; i < Core.Growth.PityInterval; ++i)
	{
		Run.AddXP(Run.GetXPToNextLevel());
		TestTrue(TEXT("打开三选一"), Run.OpenDraft());
		if (i < Core.Growth.PityInterval - 1)
		{
			TestTrue(TEXT("自然专属候选可清零计数"), Run.PityCounter >= 1 && Run.PityCounter <= i + 1);
			TestFalse(TEXT("未到间隔不触发保底"), Run.Draft.bPityActive);
			TestTrue(TEXT("结算三选一"), Run.ApplyDraftCandidate(0, NAME_None, &Err));
		}
	}
	if (!Run.Draft.bPityActive)
	{
		TestTrue(TEXT("先结算自然抽取"), Run.ApplyDraftCandidate(0, NAME_None, &Err));
		Run.PityCounter = Core.Growth.PityInterval - 1;
		Run.PendingLevelUps = 1;
		TestTrue(TEXT("模拟连续未见专属后的下一次升级"), Run.OpenDraft());
	}

	// 到达间隔：本次强制保底，触发后计数清零
	TestTrue(TEXT("到达间隔触发保底"), Run.Draft.bPityActive);
	TestTrue(TEXT("保底候选成功生成"), Run.Draft.bPitySatisfied);
	TestEqual(TEXT("触发后计数清零"), Run.PityCounter, 0);
	const FName PityArch = Run.GetPityArchetype();
	const FSkillRow* R0 = Core.FindSkill(Run.Draft.Candidates[0].SkillId);
	TestTrue(TEXT("1 号位技能存在"), R0 != nullptr);
	if (R0)
	{
		TestEqual(TEXT("1 号位属于保底流派（专属）"), R0->ArchetypeId, PityArch);
		TestFalse(TEXT("保底候选不是通用流派"), Core.IsGenericArchetype(R0->ArchetypeId));
	}

	// 刷新不重置计数；本次三选一仍强制保底
	Run.PendingBonusRefreshes = 1;
	FRougeRun R2 = MakeRun(Core, 43);
	R2.PityCounter = Core.Growth.PityInterval;
	R2.PendingBonusRefreshes = 1;
	R2.PendingLevelUps = 1;
	TestTrue(TEXT("带券打开保底三选一"), R2.OpenDraft());
	TestEqual(TEXT("刷新次数 = 免费 + 券"), R2.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount + 1);
	TestEqual(TEXT("保底触发后计数 0"), R2.PityCounter, 0);
	TestTrue(TEXT("第一次刷新"), R2.RefreshDraft());
	TestEqual(TEXT("刷新不重置保底计数"), R2.PityCounter, 0);
	TestTrue(TEXT("刷新后仍强制保底"), R2.Draft.bPityActive);
	const FSkillRow* RR = Core.FindSkill(R2.Draft.Candidates[0].SkillId);
	TestTrue(TEXT("刷新后 1 号位仍是保底流派专属"), RR && RR->ArchetypeId == R2.GetPityArchetype());

	// 再升级：计数从 0 重新累计
	TestTrue(TEXT("结算保底三选一"), R2.ApplyDraftCandidate(0, NAME_None, &Err));
	R2.AddXP(R2.GetXPToNextLevel());
	TestTrue(TEXT("下一次升级开三选一"), R2.OpenDraft());
	TestFalse(TEXT("不再触发保底"), R2.Draft.bPityActive);
	TestEqual(TEXT("计数重新累计为 1"), R2.PityCounter, 1);
	return true;
}

// ---- 11. 刷新倾向增幅器：只作用一次、用后消耗、公式读表 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3RefreshBoostTest, "Rouge.M3.RefreshBoostOnce", GRougeTestFlags)
bool FRougeM3RefreshBoostTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	// 公式：主导基础权重 ×(1+bonus) → 归一化 → 超过 70% 才封顶
	FRougeRun W;
	W.Init(&Core, 1);
	const FRougeSlotWeights Base = W.ComputeSlotWeights(true, true, true, 0.f);
	const FRougeSlotWeights Boosted = W.ComputeSlotWeights(true, true, true, Core.Growth.RefreshDominantBonus);
	const float RawDominant = Core.Growth.BaseWeightDominant * (1.f + Core.Growth.RefreshDominantBonus);
	const float RawTotal = RawDominant + Core.Growth.BaseWeightGeneric + Core.Growth.BaseWeightOther;
	TestTrue(TEXT("增幅后主导权重 = 归一化后的放大值"), NearF(Boosted.Dominant, RawDominant / RawTotal));
	TestTrue(TEXT("增幅确实提高主导权重"), Boosted.Dominant > Base.Dominant);
	TestTrue(TEXT("增幅后合计仍为 1"), NearF(Boosted.Sum(), 1.f));
	TestTrue(TEXT("未超过封顶时不封顶"), Boosted.Dominant <= Core.Growth.DominantWeightCap);

	FRougeRun Run = MakeRun(Core, 7);
	Run.PendingBonusRefreshes = 1;
	Run.AddXP(Run.GetXPToNextLevel());
	TestTrue(TEXT("打开三选一"), Run.OpenDraft());
	TestEqual(TEXT("开局无增幅"), Run.Draft.SlotWeightDominantBonus, 0.f);
	Run.PendingRefreshBoosts = 1;
	TestTrue(TEXT("第一次刷新"), Run.RefreshDraft());
	TestTrue(TEXT("增幅器作用于下一次刷新"), NearF(Run.Draft.SlotWeightDominantBonus, Core.Growth.RefreshDominantBonus));
	TestEqual(TEXT("增幅器用后消耗"), Run.PendingRefreshBoosts, 0);
	if (Run.Draft.RefreshesLeft > 0)
	{
		TestTrue(TEXT("第二次刷新"), Run.RefreshDraft());
		TestTrue(TEXT("只作用一次：再刷新恢复 0"), NearF(Run.Draft.SlotWeightDominantBonus, 0.f));
	}
	return true;
}

// ---- 12. 通用流派独立计数：不进六选一、不改主导、不激活风险线 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3GenericTest, "Rouge.M3.GenericIndependentCount", GRougeTestFlags)
bool FRougeM3GenericTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 11);
	const FName GenericArch(TEXT("ARCH_GENERIC"));
	TestTrue(TEXT("通用流派标记正确"), Core.IsGenericArchetype(GenericArch));
	for (const FName& Id : Run.GetStarterCandidates())
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		TestTrue(TEXT("六选一候选存在"), Row != nullptr);
		if (Row)
		{
			TestFalse(TEXT("六选一不含通用流派技能"), Core.IsGenericArchetype(Row->ArchetypeId));
		}
	}

	const FName GenericSkill = FindNormalPoolSkill(Core, GenericArch, false, TArray<FName>());
	TestFalse(TEXT("找到通用流派普通池技能"), GenericSkill.IsNone());
	const FName GenericWeaponSkill = FindSkillBy(Core, false, false, EWeaponTarget::Pistol);
	TestFalse(TEXT("找到武器改造技能"), GenericWeaponSkill.IsNone());

	const FName DominantBefore = Run.GetDominantArchetype();
	Run.Library.Add({GenericSkill, 2});
	TestEqual(TEXT("通用技能计入独立计数（占格）"), Run.GetGenericCount(), 2);
	TestEqual(TEXT("通用技能不改变主导流派"), Run.GetDominantArchetype(), DominantBefore);
	TestFalse(TEXT("通用技能不激活风险线"), Run.IsRiskLineActive());
	const float RiskBefore = Run.RiskValue;
	Run.NotifySkillAcquired(GenericSkill);
	TestTrue(TEXT("通用技能不修改风险刻度"), NearF(Run.RiskValue, RiskBefore));

	const FSkillRow* WeaponRow = Core.FindSkill(GenericWeaponSkill);
	if (WeaponRow && Core.IsGenericArchetype(WeaponRow->ArchetypeId))
	{
		Run.Library.Add({GenericWeaponSkill, 1});
		TestEqual(TEXT("通用武器改造也计入通用计数"), Run.GetGenericCount(), 3);
	}
	TestEqual(TEXT("保底流派仍取初始流派（未受通用影响）"), Run.GetPityArchetype(), DominantBefore);
	return true;
}

// ---- 13. 外援版入池、非主导致命技能不入池、不产生第二致命线 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3ExternalVersionTest, "Rouge.M3.ExternalVersionPool", GRougeTestFlags)
bool FRougeM3ExternalVersionTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const FName Lethal = FindSkillBy(Core, true, false, EWeaponTarget::None);
	const FName External = FindSkillBy(Core, false, true, EWeaponTarget::None);
	TestFalse(TEXT("找到致命技能"), Lethal.IsNone());
	TestFalse(TEXT("找到外援版技能"), External.IsNone());
	const FSkillRow* LethalRow = Core.FindSkill(Lethal);
	const FSkillRow* ExternalRow = Core.FindSkill(External);
	TestTrue(TEXT("致命技能带 GrantsLethalRisk"), LethalRow && LethalRow->GrantsLethalRisk);
	TestTrue(TEXT("外援版不带 GrantsLethalRisk"), ExternalRow && !ExternalRow->GrantsLethalRisk);
	TestTrue(TEXT("外援版归属源流派"), ExternalRow && LethalRow && ExternalRow->ArchetypeId == LethalRow->ArchetypeId);

	int32 SawExternal = 0;
	for (int32 Seed = 0; Seed < 120; ++Seed)
	{
		FRougeRun R = MakeRun(Core, 1000 + Seed);
		R.PendingLevelUps = 1;
		if (!R.OpenDraft()) { AddError(TEXT("样本三选一打开失败")); continue; }
		for (const FRougeDraftCandidate& C : R.Draft.Candidates)
		{
			TestFalse(TEXT("非主导流派的致命技能不入池"), C.SkillId == Lethal);
			const FSkillRow* Row = Core.FindSkill(C.SkillId);
			if (Row && Row->GrantsLethalRisk)
			{
				TestEqual(TEXT("致命技能只能属主导流派"), Row->ArchetypeId, R.GetDominantArchetype());
			}
			if (C.SkillId == External) { ++SawExternal; }
		}
	}
	TestTrue(TEXT("未激活其他风险线时不出外援"), SawExternal == 0);

	FRougeCore OtherRiskCore = Core;
	FRiskLineRow OtherRisk = *Core.FindRiskLine(FName(TEXT("RISK_03")));
	OtherRisk.ArchetypeId = FName(TEXT("ARCH_01"));
	OtherRiskCore.RiskLines.Add(FName(TEXT("TEST_OTHER_RISK")), OtherRisk);
	int32 EligibleExternalCount = 0;
	for (int32 Seed = 0; Seed < 80; ++Seed)
	{
		FRougeRun R;
		R.Init(&OtherRiskCore, Seed);
		R.StarterArchetype = FName(TEXT("ARCH_03"));
		R.Library.Add({FName(TEXT("SKILL_03_00")), 1});
		R.Library.Add({FName(TEXT("SKILL_03_01")), 1});
		R.ActiveRiskLineId = FName(TEXT("TEST_OTHER_RISK"));
		R.PendingLevelUps = 1;
		if (!R.OpenDraft()) continue;
		for (const auto& C : R.Draft.Candidates)
		{
			TestTrue(TEXT("已有其他风险时禁止本体"), C.SkillId != Lethal);
			EligibleExternalCount += C.SkillId == External ? 1 : 0;
		}
	}
	TestTrue(TEXT("已有其他风险且有引爆前置时可出现外援"), EligibleExternalCount > 0);

	// 外援版不产生第二致命线
	FRougeRun D = MakeRun(Core, 5);
	D.NotifySkillAcquired(Lethal);
	TestTrue(TEXT("首个致命技能激活风险线"), D.IsRiskLineActive());
	const FName FirstLine = D.ActiveRiskLineId;
	D.NotifySkillAcquired(External);
	TestEqual(TEXT("外援版不产生第二条致命线"), D.ActiveRiskLineId, FirstLine);
	TestEqual(TEXT("风险线表两条（雷殛/回炉过热）"), Core.RiskLines.Num(), 2);
	return true;
}

// ---- 14. 风险线激活、增长、阈值与缓解品 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3RiskLineTest, "Rouge.M3.RiskLineAndMitigation", GRougeTestFlags)
bool FRougeM3RiskLineTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 9);
	TestFalse(TEXT("开局未激活风险线"), Run.IsRiskLineActive());
	TestFalse(TEXT("开局无风险刻度"), Run.GetActiveRiskLine() != nullptr);
	const FName Lethal = FindSkillBy(Core, true, false, EWeaponTarget::None);
	TestFalse(TEXT("找到致命技能"), Lethal.IsNone());

	Run.NotifySkillAcquired(Lethal);
	TestTrue(TEXT("获得首个致命技能激活风险线"), Run.IsRiskLineActive());
	const FRiskLineRow* Line = Run.GetActiveRiskLine();
	TestTrue(TEXT("风险线读表成功"), Line != nullptr);
	TestEqual(TEXT("首个致命技能对应的风险线"), Run.ActiveRiskLineId, FName(TEXT("RISK_03")));
	if (!Line) { return true; }
	TestTrue(TEXT("回炉风险始于零"), NearF(Run.RiskValue, 0.f));
	TestTrue(TEXT("阈值关系读表"), Line->WarningThreshold < Line->FatalThreshold && Line->FatalThreshold <= Line->MaxValue);
	TestFalse(TEXT("初始未到警告线"), Run.IsRiskWarning());

	Run.AddRisk(Line->WarningThreshold);
	TestTrue(TEXT("达到警告线"), Run.IsRiskWarning());
	TestFalse(TEXT("未到致命线"), Run.IsRiskFatal());

	// 缓解品稳定上架并降低风险值
	Run.AddGold(1000);
	Run.OpenShop();
	TestTrue(TEXT("缓解品稳定上架"), Run.ShopStock.Contains(Line->MitigationShopItemId));
	const float Before = Run.RiskValue;
	FString Reason;
	TestTrue(TEXT("可购买缓解品"), Run.BuyItem(Line->MitigationShopItemId, &Reason));
	TestTrue(TEXT("缓解品按调参表降低风险"), NearF(Run.RiskValue, FMath::Max(0.f, Before - Core.Tuning.FoundryShopCooling)));
	TestFalse(TEXT("缓解后退出警告"), Run.IsRiskWarning());

	Run.AddRisk(Line->MaxValue);
	TestTrue(TEXT("达到致命值"), Run.IsRiskFatal());
	TestTrue(TEXT("风险值不超过上限"), NearF(Run.RiskValue, Line->MaxValue));
	Run.NotifySkillAcquired(Lethal);
	TestEqual(TEXT("再次获得致命技能仍是同一条线"), Run.ActiveRiskLineId, FName(TEXT("RISK_03")));
	return true;
}

// ---- 15. 商店全品类：被动槽限购与硬上限、增幅器、武器前置、缓解品 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3ShopAllTest, "Rouge.M3.ShopAllCategories", GRougeTestFlags)
bool FRougeM3ShopAllTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	for (const TPair<FName, FShopItemRow>& Pair : Core.ShopItems)
	{
		TestTrue(TEXT("表里每个商品类别都在 M3 开放"), FRougeRun::IsCategoryEnabled(Pair.Value.Category));
	}

	FRougeRun Run = MakeRun(Core, 13);
	Run.AddGold(5000);
	Run.ShopStock.Reset();
	Run.ShopStock.Add(FName(TEXT("SHOP_PASSIVE_SLOT")));
	Run.ShopStock.Add(FName(TEXT("SHOP_REFRESH_BOOST")));
	Run.ShopStock.Add(FName(TEXT("SHOP_AFFIX_PISTOL")));

	const int32 CapBefore = Run.PassiveCap;
	FString Reason;
	TestTrue(TEXT("被动槽扩展可买"), Run.BuyItem(FName(TEXT("SHOP_PASSIVE_SLOT")), &Reason));
	TestEqual(TEXT("只加被动容量"), Run.PassiveCap, FMath::Min(CapBefore + Core.Tuning.PassiveSlotIncrement, Run.GetPassiveCapHard()));
	TestEqual(TEXT("提高技能库容量"), Run.LibraryCap, Core.Growth.LibraryCapDefault + Core.Tuning.PassiveSlotIncrement);
	TestEqual(TEXT("不改主动上限"), Run.ActiveCap, Core.Growth.ActiveCapDefault);
	TestTrue(TEXT("被动容量不突破硬上限"), Run.PassiveCap <= Run.GetPassiveCapHard());
	TestTrue(TEXT("占格硬上限读表"), Run.GetPassiveCapHard() <= Core.Growth.LibraryCapHard);
	TestFalse(TEXT("被动槽每局限购 1 次"), Run.BuyItem(FName(TEXT("SHOP_PASSIVE_SLOT")), &Reason));
	TestTrue(TEXT("原因写明限购"), Reason.Contains(TEXT("限购")));

	TestTrue(TEXT("刷新倾向增幅器可买"), Run.BuyItem(FName(TEXT("SHOP_REFRESH_BOOST")), &Reason));
	TestEqual(TEXT("增幅器累计 1"), Run.PendingRefreshBoosts, 1);
	TestTrue(TEXT("武器词条重塑可买（武器前置满足）"), Run.BuyItem(FName(TEXT("SHOP_AFFIX_PISTOL")), &Reason));
	TestEqual(TEXT("进入手枪词条重塑"), Run.PendingAffixWeapon, EWeaponTarget::Pistol);

	// RequiresWeaponEquipped 判定：初始手枪/小刀已装备，副武器/道具未装备
	TestTrue(TEXT("初始手枪视为已装备"), Run.IsWeaponEquipped(EWeaponTarget::Pistol));
	TestTrue(TEXT("小刀视为已装备"), Run.IsWeaponEquipped(EWeaponTarget::Knife));
	TestFalse(TEXT("副武器未装备"), Run.IsWeaponEquipped(EWeaponTarget::Secondary));
	TestEqual(TEXT("商品行名映射到手枪"), Run.GetWeaponForShopItem(FName(TEXT("SHOP_AFFIX_PISTOL"))), EWeaponTarget::Pistol);
	TestEqual(TEXT("商品行名映射到小刀"), Run.GetWeaponForShopItem(FName(TEXT("SHOP_AFFIX_KNIFE"))), EWeaponTarget::Knife);
	TestTrue(TEXT("手枪词条重塑满足武器前置"), Run.HasWeaponForShopItem(FName(TEXT("SHOP_AFFIX_PISTOL"))));
	TestTrue(TEXT("小刀词条重塑满足武器前置"), Run.HasWeaponForShopItem(FName(TEXT("SHOP_AFFIX_KNIFE"))));
	return true;
}

// ---- 16. 初始武器改造与词条重塑（概率、锁定、价格递增） ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3WeaponAffixTest, "Rouge.M3.WeaponModAndAffix", GRougeTestFlags)
bool FRougeM3WeaponAffixTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const FName PistolMod(TEXT("SKILL_01_02"));
	const FName KnifeMod(TEXT("WS_KNIFE"));
	TestFalse(TEXT("找到手枪改造技能"), PistolMod.IsNone());
	TestFalse(TEXT("找到小刀改造技能"), KnifeMod.IsNone());
	// 表中带 WeaponTarget 的流派数（配置数据是否覆盖每个流派，见 M3 报告待确认）
	TSet<FName> ModArchetypes;
	for (const FName& Id : Core.SkillOrder)
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		if (Row && (Row->WeaponTarget == EWeaponTarget::Pistol || Row->WeaponTarget == EWeaponTarget::Knife))
		{
			ModArchetypes.Add(Row->ArchetypeId);
		}
	}
	TestTrue(TEXT("表中至少存在武器改造技能"), ModArchetypes.Num() > 0);

	FRougeRun Run = MakeRun(Core, 17);
	const int32 Dmg0 = Run.GetPistolDamage();
	Run.Library.Add({PistolMod, 2});
	TestEqual(TEXT("手枪改造等级读库"), Run.GetWeaponModLevel(EWeaponTarget::Pistol), 2);
	TestTrue(TEXT("手枪改造提升伤害"), Run.GetPistolDamage() > Dmg0);
	Run.Library.Add({KnifeMod, 3});
	TestEqual(TEXT("小刀改造等级读库"), Run.GetWeaponModLevel(EWeaponTarget::Knife), 3);

	TestEqual(TEXT("初始词条槽数读调参表"), Run.PistolAffixes.Num(), Core.Tuning.AffixSlotsPerWeapon);
	TestTrue(TEXT("词条概率合计为 1"), NearF(Core.Tuning.AffixCommonChance + Core.Tuning.AffixRareChance + Core.Tuning.AffixEpicChance, 1.f));
	FString Err;
	TestTrue(TEXT("重塑第 1 条成功"), Run.RerollAffix(EWeaponTarget::Pistol, 0, &Err));
	TestTrue(TEXT("另一条自动锁定"), Run.GetAffixes(EWeaponTarget::Pistol)[1].bLocked);
	TestFalse(TEXT("已锁定的词条不可重塑"), Run.RerollAffix(EWeaponTarget::Pistol, 1, &Err));
	TestTrue(TEXT("失败原因写明锁定"), Err.Contains(TEXT("锁定")));
	TestTrue(TEXT("切换锁定状态"), Run.ToggleAffixLock(EWeaponTarget::Pistol, 1, &Err));
	TestTrue(TEXT("解锁后可重塑"), Run.RerollAffix(EWeaponTarget::Pistol, 1, &Err));
	TestTrue(TEXT("重塑后另一条自动锁定"), Run.GetAffixes(EWeaponTarget::Pistol)[0].bLocked);
	TestFalse(TEXT("下标越界失败"), Run.RerollAffix(EWeaponTarget::Pistol, 99, &Err));

	// 词条重塑价格递增：连续购买后价格按表上涨
	FRougeRun Shop = MakeRun(Core, 18);
	Shop.AddGold(5000);
	Shop.ShopStock.Reset();
	Shop.ShopStock.Add(FName(TEXT("SHOP_AFFIX_PISTOL")));
	const FShopItemRow* AffixRow = Core.ShopItems.Find(FName(TEXT("SHOP_AFFIX_PISTOL")));
	const int32 P0 = Shop.GetItemPrice(FName(TEXT("SHOP_AFFIX_PISTOL")));
	FString Reason;
	TestTrue(TEXT("第一次买词条重塑"), Shop.BuyItem(FName(TEXT("SHOP_AFFIX_PISTOL")), &Reason));
	TestEqual(TEXT("价格递增"), Shop.GetItemPrice(FName(TEXT("SHOP_AFFIX_PISTOL"))), P0 + (AffixRow ? AffixRow->PriceGrowthPerPurchase : 0));
	return true;
}

// ---- 17. M1–M2 关键链路回归（六选一 / 三选一 / 占格 / 楼层 / 商店） ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeM3RegressionTest, "Rouge.M3.RegressionM2", GRougeTestFlags)
bool FRougeM3RegressionTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	FRougeRun Run = MakeRun(Core, 31);
	TestEqual(TEXT("六选一 6 个"), Run.GetStarterCandidates().Num(), 6);
	TestEqual(TEXT("初始库 1 条"), Run.Library.Num(), 1);
	TestEqual(TEXT("初始占 1 格"), Run.GetSlotsUsed(), 1);
	TestEqual(TEXT("初始楼层 F01"), Run.GetFloorId(), FName(TEXT("F01")));
	TestEqual(TEXT("初始波次 1"), Run.WaveIndex, 1);
	TestEqual(TEXT("F01 第 1 波敌人 8 只"), Core.FindWave(FName(TEXT("F01")), 1)->EnemyCount, 8);

	Run.AddXP(Run.GetXPToNextLevel());
	TestTrue(TEXT("升级开三选一"), Run.OpenDraft());
	TestEqual(TEXT("三选一 3 个候选"), Run.Draft.Candidates.Num(), 3);
	TestEqual(TEXT("免费刷新次数读表"), Run.Draft.RefreshesLeft, Core.Growth.FreeRefreshCount);
	const FRougeSlotWeights W = Run.ComputeSlotWeights(true, true, true, 0.f);
	TestTrue(TEXT("三桶权重合计 1"), NearF(W.Sum(), 1.f));
	FString Err;
	TestTrue(TEXT("选中候选"), Run.ApplyDraftCandidate(0, NAME_None, &Err));
	TestTrue(TEXT("占格不超硬上限"), Run.GetSlotsUsed() <= Core.Growth.LibraryCapHard);
	TestTrue(TEXT("主动不超硬上限"), Run.GetActiveCount() <= Core.Growth.ActiveCapHard);

	TestTrue(TEXT("确认上楼"), Run.AscendFloor(&Err));
	TestEqual(TEXT("切到 F02"), Run.GetFloorId(), FName(TEXT("F02")));
	TestEqual(TEXT("波次重置 1"), Run.WaveIndex, 1);

	Run.AddGold(500);
	Run.OpenShop();
	TestTrue(TEXT("商店按调参表上架"), Run.ShopStock.Num() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougePlanTest, "Rouge.Combat.WaveAndElite", GRougeTestFlags)
bool FRougePlanTest::RunTest(const FString&)
{
	const auto Core = FRougeCore::LoadFromProjectTables();
	FRandomStream Stream(42);
	for (int32 Index = 1; Index <= 3; ++Index)
	{
		const auto* Row = Core.FindWave(TEXT("F01"), Index);
		if (!TestNotNull(TEXT("一楼波次"), Row)) return false;
		for (float Chance : {0.f, Row->EliteChance, 1.f})
		{
			FWaveRow Wave = *Row;
			Wave.EliteChance = Chance;
			const auto Plan = RougeCombat::PlanWave(Wave, Stream);
			TestEqual(TEXT("总数含精英"), Plan.Num(), Wave.EnemyCount);
			int32 Count = 0;
			for (bool Elite : Plan) Count += Elite ? 1 : 0;
			TestTrue(TEXT("满足保底"), Count >= Wave.EliteCount);
			if (Chance == 0) TestEqual(TEXT("仅补保底"), Count, Wave.EliteCount);
			if (Chance == 1) TestEqual(TEXT("全精英"), Count, Wave.EnemyCount);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeRewardTest, "Rouge.Combat.GoldAndLevelPace", GRougeTestFlags)
bool FRougeRewardTest::RunTest(const FString&)
{
	const auto Core = FRougeCore::LoadFromProjectTables();
	auto Run = MakeRun(Core, 123);
	FWaveRow Wave;
	Wave.GoldDropChance = 0;
	TestEqual(TEXT("零概率"), RougeCombat::RollGold(Wave, Core.Tuning, Run.Rng), 0);
	Wave.GoldDropChance = 1;
	TestEqual(TEXT("必掉"), RougeCombat::RollGold(Wave, Core.Tuning, Run.Rng), FMath::RoundToInt(Core.Tuning.EnemyGoldDropAmount));
	for (int32 Index = 1; Index <= 3; ++Index)
	{
		const auto* Row = Core.FindWave(TEXT("F01"), Index);
		if (!Row) return false;
		for (int32 I = 0; I < Row->EnemyCount; ++I)
		{
			Run.AddXP(FMath::RoundToInt(Core.Tuning.XpPerKill));
		}
	}
	TestEqual(TEXT("一楼基础经验累计"), Run.Level, 6);
	TestEqual(TEXT("升级排队"), Run.PendingLevelUps, 5);
	TestEqual(TEXT("保留溢出经验"), Run.XP, 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougePathTest, "Rouge.Combat.CoverRoute", GRougeTestFlags)
bool FRougePathTest::RunTest(const FString&)
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* World = Context.World();
		if (!World || World->WorldType != EWorldType::Editor || World->GetMapName() != TEXT("L_Greybox_Floor")) continue;
		const FVector Start(-1000,0,10);
		const FVector Top(1750,0,325);
		auto CheckRoute = [&](FVector From, FVector To, const TCHAR* Label)
		{
			auto* Route = UNavigationSystemV1::FindPathToLocationSynchronously(World, From, To);
			TestTrue(Label, Route && Route->IsValid() && !Route->IsPartial() &&
				FVector::Dist(Route->PathPoints.Last(), To) < 40);
		};
		CheckRoute(FVector(650,380,10), Start, TEXT("从刷怪口绕过掩体"));
		CheckRoute(Start, Top, TEXT("上楼梯"));
		CheckRoute(Top, Start, TEXT("下楼梯"));
		return true;
	}
	AddError(TEXT("请在 L_Greybox_Floor 编辑器地图执行导航回归"));
	return false;
}

// ---- M5.5 ARCH_01 疾风剑豪：配置与核心数值（血量 / 小刀伤害 / 调参列） ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeWindSwordsmanTest, "Rouge.M5.5.WindSwordsman", GRougeTestFlags)
bool FRougeWindSwordsmanTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const FName Arch(TEXT("ARCH_01"));
	const FName Starter(TEXT("SKILL_01_00"));
	const FName Step(TEXT("SKILL_01_01"));
	const FName Gap(TEXT("SKILL_01_02"));
	const FName Tempest(TEXT("WS_TEMPEST"));
	const FName Body(TEXT("WS_BODY"));
	const FName Knife(TEXT("WS_KNIFE"));
	const FName Guard(TEXT("WS_GUARD"));
	const FName Spirit(TEXT("WS_SPIRIT"));

	TestEqual(TEXT("ARCH_01 显示名"), Core.GetArchetypeDisplayName(Arch), FString(TEXT("疾风剑豪")));
	const TArray<FName> Expected = {Starter, Step, Gap, Tempest, Body, Knife, Guard, Spirit};
	int32 ArchCount = 0;
	for (const FName& Id : Core.SkillOrder)
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		if (Row && Row->ArchetypeId == Arch) ++ArchCount;
	}
	TestEqual(TEXT("ARCH_01 技能数 8"), ArchCount, 8);
	for (const FName& Id : Expected)
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		if (!TestNotNull(TEXT("技能存在"), Row)) continue;
		TestEqual(TEXT("技能归 ARCH_01"), Row->ArchetypeId, Arch);
		TestEqual(TEXT("最高 3 级"), Row->MaxLevel, 3);
		TestFalse(TEXT("不带致命风险"), Row->GrantsLethalRisk);
		TestFalse(TEXT("非外援"), Row->IsExternalVersion);
		TestEqual(TEXT("普通池资格：仅启动技能不可抽"), Row->InNormalPool, Id != Starter);
		TestEqual(TEXT("保底资格：启动与武器改造不可"), Row->PityEligible, Id != Starter && Id != Gap && Id != Knife);
	}
	TestEqual(TEXT("断风刀为 Knife 改造"), Core.FindSkill(Knife)->WeaponTarget, EWeaponTarget::Knife);
	TestEqual(TEXT("枪斗术为 Pistol 改造"), Core.FindSkill(Gap)->WeaponTarget, EWeaponTarget::Pistol);

	// 调参表 Wind* 列已导入
	TestTrue(TEXT("剑意上限 100"), NearF(Core.Tuning.WindMax, 100.f, 0.001f));
	TestTrue(TEXT("起风攻速 +25%"), NearF(Core.Tuning.WindSpiritAttackSpeedPct, 0.25f, 0.001f));
	TestEqual(TEXT("风隙至多 3 层"), Core.Tuning.WindGapMaxStacks, 3);
	TestEqual(TEXT("断风每 3 刀"), Core.Tuning.WindComboEvery, 3);

	// 规则层数值：WS_BODY 提高生命上限与小刀伤害；WS_KNIFE 按武器改造 +10%/级
	FRougeRun Run;
	Run.Init(&Core, 41);
	FString Err;
	TestEqual(TEXT("开局候选 6 个"), Run.GetStarterCandidates().Num(), 6);
	TestTrue(TEXT("可选疾风剑豪启动技能"), Run.SelectStarter(Starter, &Err));
	TestEqual(TEXT("初始生命 100"), Run.GetPlayerMaxHP(), 100);
	TestEqual(TEXT("初始小刀伤害 22（20 × 初始两条词条 1.10）"), Run.GetKnifeDamage(), 22);
	Run.Library.Add({Body, 3});
	TestEqual(TEXT("剑豪体魄 3 级：生命上限 150"), Run.GetPlayerMaxHP(), 150);
	TestEqual(TEXT("剑豪体魄 3 级：小刀伤害 29（20 × 1.46）"), Run.GetKnifeDamage(), 29);
	Run.Library.Add({Knife, 1});
	TestEqual(TEXT("断风刀 1 级：武器改造 +10%，小刀伤害 31（20 × 1.56）"), Run.GetKnifeDamage(), 31);
	const int32 PistolBefore = Run.GetPistolDamage();
	Run.Library.Add({Gap, 2});
	TestTrue(TEXT("枪斗术提升手枪伤害"), Run.GetPistolDamage() > PistolBefore);
	return true;
}

// ---- M5.5 ARCH_02 惊雷使：配置 / 风险线 / 过载规则 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRougeThunderCallerTest, "Rouge.M5.5.ThunderCaller", GRougeTestFlags)
bool FRougeThunderCallerTest::RunTest(const FString& Parameters)
{
	const FRougeCore Core = FRougeCore::LoadFromProjectTables();
	if (!Core.bValid) { AddError(TEXT("配置未加载，跳过")); return false; }

	const FName Arch(TEXT("ARCH_02"));
	const FName Strike(TEXT("SKILL_02_00"));
	const FName Ring(TEXT("SKILL_02_01"));
	const FName Storm(TEXT("SKILL_02_02"));
	const FName Pistol(TEXT("WS_PISTOL"));
	const FName Chain(TEXT("WS_CHAIN"));
	const FName Scatter(TEXT("WS_SCATTER"));
	const FName Guard(TEXT("WS_THUNDER_GUARD"));
	const FName Overload(TEXT("WS_OVERLOAD"));
	const FName Ext(TEXT("WS_OVERLOAD_EXT"));
	const FName Ground(TEXT("WS_GROUND"));
	const FName Drain(TEXT("WS_DRAIN"));
	const FName Rod(TEXT("WS_ROD"));

	TestEqual(TEXT("ARCH_02 显示名"), Core.GetArchetypeDisplayName(Arch), FString(TEXT("惊雷使")));
	const TArray<FName> Expected = {Strike, Ring, Storm, Pistol, Chain, Scatter, Guard, Overload, Ext, Ground, Drain, Rod};
	int32 ArchCount = 0;
	for (const FName& Id : Core.SkillOrder)
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		if (Row && Row->ArchetypeId == Arch) ++ArchCount;
	}
	TestEqual(TEXT("ARCH_02 技能数 12"), ArchCount, 12);
	for (const FName& Id : Expected)
	{
		const FSkillRow* Row = Core.FindSkill(Id);
		if (!TestNotNull(TEXT("惊雷使技能存在"), Row)) continue;
		TestEqual(TEXT("技能归 ARCH_02"), Row->ArchetypeId, Arch);
		TestEqual(TEXT("最高 3 级"), Row->MaxLevel, 3);
		TestEqual(TEXT("仅引雷为启动技能"), Row->IsStarter, Id == Strike);
		TestEqual(TEXT("普通池资格：启动技能不可抽"), Row->InNormalPool, Id != Strike);
		TestEqual(TEXT("仅引雷入体带致命风险"), Row->GrantsLethalRisk, Id == Overload);
		TestEqual(TEXT("仅余电瓶为外援版"), Row->IsExternalVersion, Id == Ext);
		TestEqual(TEXT("仅蓄雷弹为手枪改造"), Row->WeaponTarget, Id == Pistol ? EWeaponTarget::Pistol : EWeaponTarget::None);
	}
	TestEqual(TEXT("暖机启动前置：无"), Core.FindSkill(Strike)->RequiredAnySkills, FString());
	TestEqual(TEXT("雷环前置引雷"), Core.FindSkill(Ring)->RequiredAnySkills, FString(TEXT("SKILL_02_00")));
	TestEqual(TEXT("万雷前置引雷或雷环"), Core.FindSkill(Storm)->RequiredAnySkills, FString(TEXT("SKILL_02_00|SKILL_02_01")));
	TestEqual(TEXT("连锁导体前置引雷"), Core.FindSkill(Chain)->RequiredAnySkills, FString(TEXT("SKILL_02_00")));
	TestEqual(TEXT("散雷前置引雷"), Core.FindSkill(Scatter)->RequiredAnySkills, FString(TEXT("SKILL_02_00")));
	TestEqual(TEXT("静电回击无前置"), Core.FindSkill(Guard)->RequiredAnySkills, FString());
	TestEqual(TEXT("余电瓶要求其他致命风险线"), Core.FindSkill(Ext)->RequiredRiskArchetype, FName(TEXT("Other")));
	TestEqual(TEXT("接地线要求 ARCH_02 风险线"), Core.FindSkill(Ground)->RequiredRiskArchetype, Arch);
	TestEqual(TEXT("静电引流要求 ARCH_02 风险线"), Core.FindSkill(Drain)->RequiredRiskArchetype, Arch);
	TestEqual(TEXT("避雷针要求 ARCH_02 风险线"), Core.FindSkill(Rod)->RequiredRiskArchetype, Arch);
	TestEqual(TEXT("引雷入体与外援同组互斥"), Core.FindSkill(Ext)->ExclusiveGroup, Core.FindSkill(Overload)->ExclusiveGroup);
	TestEqual(TEXT("互斥组名 THUNDER_OVERLOAD"), Core.FindSkill(Overload)->ExclusiveGroup, FName(TEXT("THUNDER_OVERLOAD")));

	// 调参表 Thunder* 列已导入
	TestEqual(TEXT("电荷上限 3 层"), Core.Tuning.ThunderChargeMax, 3);
	TestTrue(TEXT("每层引爆追加 20%"), NearF(Core.Tuning.ThunderDetonatePerStackPct, 0.20f, 0.001f));
	TestTrue(TEXT("弹射衰减 50%"), NearF(Core.Tuning.ThunderChainDecay, 0.50f, 0.001f));
	TestTrue(TEXT("连锁 2 级衰减 75%"), NearF(Core.Tuning.ThunderChainDecayUp, 0.75f, 0.001f));
	TestTrue(TEXT("引雷每道过载 +6"), NearF(Core.Tuning.ThunderOverloadPerStrike, 6.f, 0.001f));
	TestTrue(TEXT("雷殛自伤 20"), NearF(Core.Tuning.ThunderFatalSelfDamage, 20.f, 0.001f));
	TestTrue(TEXT("雷殛麻痹 2 秒"), NearF(Core.Tuning.ThunderFatalParalyzeTime, 2.f, 0.001f));
	TestTrue(TEXT("商店铜接地线泄放 35"), NearF(Core.Tuning.ThunderShopVent, 35.f, 0.001f));
	TestTrue(TEXT("避雷针触发线 95"), NearF(Core.Tuning.ThunderRodTrigger, 95.f, 0.001f));

	// 风险线 RISK_02 雷殛与商店缓解品
	const FRiskLineRow* Risk = Core.FindRiskLine(FName(TEXT("RISK_02")));
	if (TestNotNull(TEXT("找到 RISK_02"), Risk))
	{
		TestEqual(TEXT("RISK_02 归属 ARCH_02"), Risk->ArchetypeId, Arch);
		TestEqual(TEXT("RISK_02 缓解品"), Risk->MitigationShopItemId, FName(TEXT("SHOP_RISK_02")));
		TestTrue(TEXT("RISK_02 阈值 70/100/100"), NearF(Risk->WarningThreshold, 70.f) && NearF(Risk->FatalThreshold, 100.f) && NearF(Risk->MaxValue, 100.f));
	}
	TestTrue(TEXT("商店含 SHOP_RISK_02"), Core.ShopItems.Contains(FName(TEXT("SHOP_RISK_02"))));

	// 规则层：选惊雷使启动 → 获得引雷入体激活 RISK_02（初始 0）→ 商店缓解 35
	FRougeRun Run;
	Run.Init(&Core, 77);
	FString Err;
	TestEqual(TEXT("开局候选 6 个"), Run.GetStarterCandidates().Num(), 6);
	TestTrue(TEXT("可选惊雷使启动技能"), Run.GetStarterCandidates().Contains(Strike));
	TestTrue(TEXT("选择引雷"), Run.SelectStarter(Strike, &Err));
	TestEqual(TEXT("主导流派为惊雷使"), Run.GetDominantArchetype(), Arch);
	TestEqual(TEXT("初始生命 100"), Run.GetPlayerMaxHP(), 100);
	TestFalse(TEXT("未拿引雷入体前不激活风险线"), Run.IsRiskLineActive());
	Run.Library.Add({Overload, 1});
	Run.NotifySkillAcquired(Overload);
	TestTrue(TEXT("引雷入体激活风险线"), Run.IsRiskLineActive());
	TestEqual(TEXT("激活的是 RISK_02 雷殛"), Run.ActiveRiskLineId, FName(TEXT("RISK_02")));
	TestTrue(TEXT("过载始于 0"), NearF(Run.RiskValue, 0.f));
	TestFalse(TEXT("初始不在警戒区"), Run.IsRiskWarning());
	Run.AddRisk(60.f);
	Run.AddGold(1000);
	Run.OpenShop();
	TestTrue(TEXT("铜接地线稳定上架"), Run.ShopStock.Contains(FName(TEXT("SHOP_RISK_02"))));
	const float BeforeMitigate = Run.RiskValue;
	TestTrue(TEXT("可购买铜接地线"), Run.BuyItem(FName(TEXT("SHOP_RISK_02")), &Err));
	TestTrue(TEXT("铜接地线降 35 点过载"), NearF(Run.RiskValue, FMath::Max(0.f, BeforeMitigate - Core.Tuning.ThunderShopVent)));
	TestTrue(TEXT("60 - 35 后剩 25 点过载"), NearF(Run.RiskValue, 25.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
