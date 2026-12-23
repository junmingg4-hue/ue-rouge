#include "RougeCore.h"

#include "Engine/DataTable.h"

const TCHAR* FRougeCore::ArchetypeTablePath = TEXT("/Game/Data/DT_Archetype.DT_Archetype");
const TCHAR* FRougeCore::SkillTablePath = TEXT("/Game/Data/DT_Skill.DT_Skill");
const TCHAR* FRougeCore::GrowthTablePath = TEXT("/Game/Data/DT_GrowthParams.DT_GrowthParams");
const TCHAR* FRougeCore::DraftStateTablePath = TEXT("/Game/Data/DT_DraftStateWeights.DT_DraftStateWeights");
const TCHAR* FRougeCore::FloorTablePath = TEXT("/Game/Data/DT_Floor.DT_Floor");
const TCHAR* FRougeCore::WaveTablePath = TEXT("/Game/Data/DT_Wave.DT_Wave");
const TCHAR* FRougeCore::ShopItemTablePath = TEXT("/Game/Data/DT_ShopItem.DT_ShopItem");
const TCHAR* FRougeCore::RiskLineTablePath = TEXT("/Game/Data/DT_RiskLine.DT_RiskLine");
const TCHAR* FRougeCore::TuningTablePath = TEXT("/Game/Greybox/Data/DT_GreyboxTuning.DT_GreyboxTuning");

namespace
{
	const TCHAR* Ctx = TEXT("RougeCore");

	void SortNamesLex(TArray<FName>& Names)
	{
		Names.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
	}
}

// =====================================================================
// FRougeCore
// =====================================================================

FRougeCore FRougeCore::LoadFromProjectTables()
{
	FRougeCore C;
	auto LoadTable = [&C](const TCHAR* Path) -> const UDataTable*
	{
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, Path);
		if (!Table)
		{
			C.LoadErrors.Add(FString::Printf(TEXT("找不到数据表资产：%s"), Path));
		}
		return Table;
	};

	// ---- 流派表 ----
	if (const UDataTable* T = LoadTable(ArchetypeTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FArchetypeRow* R = T->FindRow<FArchetypeRow>(N, Ctx))
			{
				C.Archetypes.Add(N, *R);
				C.ArchetypeOrder.Add(N);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("流派行 %s 无法解析为 FArchetypeRow"), *N.ToString()));
			}
		}
		C.ArchetypeOrder.Sort([&C](const FName& A, const FName& B)
		{
			const FArchetypeRow* RA = C.Archetypes.Find(A);
			const FArchetypeRow* RB = C.Archetypes.Find(B);
			const int32 SA = RA ? RA->SortOrder : 0;
			const int32 SB = RB ? RB->SortOrder : 0;
			if (SA != SB)
			{
				return SA < SB;
			}
			return A.ToString() < B.ToString();
		});
	}

	// ---- 技能表 ----
	if (const UDataTable* T = LoadTable(SkillTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FSkillRow* R = T->FindRow<FSkillRow>(N, Ctx))
			{
				C.Skills.Add(N, *R);
				C.SkillOrder.Add(N);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("技能行 %s 无法解析为 FSkillRow"), *N.ToString()));
			}
		}
	}

	// ---- 成长参数表（单行 Default） ----
	if (const UDataTable* T = LoadTable(GrowthTablePath))
	{
		if (const FGrowthParamsRow* R = T->FindRow<FGrowthParamsRow>(FName(TEXT("Default")), Ctx))
		{
			C.Growth = *R;
		}
		else
		{
			C.LoadErrors.Add(TEXT("DT_GrowthParams 缺少 RowName=Default 的行"));
		}
	}

	// ---- 满库三态权重表 ----
	if (const UDataTable* T = LoadTable(DraftStateTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FDraftStateWeightRow* R = T->FindRow<FDraftStateWeightRow>(N, Ctx))
			{
				C.DraftStates.Add(*R);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("三态行 %s 无法解析为 FDraftStateWeightRow"), *N.ToString()));
			}
		}
		C.DraftStates.Sort([](const FDraftStateWeightRow& A, const FDraftStateWeightRow& B)
		{
			return A.SlotsFreeMin < B.SlotsFreeMin;
		});
	}

	// ---- 楼层表 ----
	if (const UDataTable* T = LoadTable(FloorTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FFloorRow* R = T->FindRow<FFloorRow>(N, Ctx))
			{
				C.Floors.Add(N, *R);
				C.FloorOrder.Add(N);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("楼层行 %s 无法解析为 FFloorRow"), *N.ToString()));
			}
		}
	}

	// ---- 波次表 ----
	if (const UDataTable* T = LoadTable(WaveTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FWaveRow* R = T->FindRow<FWaveRow>(N, Ctx))
			{
				C.Waves.Add(N, *R);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("波次行 %s 无法解析为 FWaveRow"), *N.ToString()));
			}
		}
	}

	// ---- 商店表 ----
	if (const UDataTable* T = LoadTable(ShopItemTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FShopItemRow* R = T->FindRow<FShopItemRow>(N, Ctx))
			{
				C.ShopItems.Add(N, *R);
				C.ShopItemOrder.Add(N);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("商品行 %s 无法解析为 FShopItemRow"), *N.ToString()));
			}
		}
	}

	// ---- 风险线表（M3 起加载） ----
	if (const UDataTable* T = LoadTable(RiskLineTablePath))
	{
		TArray<FName> Names = T->GetRowNames();
		SortNamesLex(Names);
		for (const FName& N : Names)
		{
			if (const FRiskLineRow* R = T->FindRow<FRiskLineRow>(N, Ctx))
			{
				C.RiskLines.Add(N, *R);
				C.RiskLineOrder.Add(N);
			}
			else
			{
				C.LoadErrors.Add(FString::Printf(TEXT("风险线行 %s 无法解析为 FRiskLineRow"), *N.ToString()));
			}
		}
	}

	// ---- 灰盒调参表（单行 Default） ----
	if (const UDataTable* T = LoadTable(TuningTablePath))
	{
		if (const FGreyboxTuningRow* R = T->FindRow<FGreyboxTuningRow>(FName(TEXT("Default")), Ctx))
		{
			C.Tuning = *R;
		}
		else
		{
			C.LoadErrors.Add(TEXT("DT_GreyboxTuning 缺少 RowName=Default 的行"));
		}
	}

	// ---- 基本完整性检查 ----
	if (C.Skills.Num() == 0) { C.LoadErrors.Add(TEXT("技能表为空")); }
	if (C.Archetypes.Num() == 0) { C.LoadErrors.Add(TEXT("流派表为空")); }
	if (C.FloorOrder.Num() == 0) { C.LoadErrors.Add(TEXT("楼层表为空")); }
	if (C.DraftStates.Num() != 3) { C.LoadErrors.Add(FString::Printf(TEXT("满库三态表应恰好 3 行，实际 %d"), C.DraftStates.Num())); }
	if (C.ShopItems.Num() == 0) { C.LoadErrors.Add(TEXT("商店表为空")); }
	if (C.RiskLines.Num() == 0) { C.LoadErrors.Add(TEXT("风险线表为空")); }
	if (C.Growth.LibraryCapDefault <= 0 || C.Growth.LibraryCapHard <= 0) { C.LoadErrors.Add(TEXT("成长参数表上限非法")); }
	if (C.Tuning.PlayerMaxHP <= 0.f || C.Tuning.PistolDamage <= 0.f || C.Tuning.ShopStockCount <= 0) { C.LoadErrors.Add(TEXT("灰盒调参表关键数值非法")); }

	C.bValid = (C.LoadErrors.Num() == 0);
	return C;
}

bool FRougeCore::IsGenericArchetype(FName ArchetypeId) const
{
	const FArchetypeRow* Row = Archetypes.Find(ArchetypeId);
	return Row ? Row->IsGeneric : false;
}

const FArchetypeRow* FRougeCore::FindArchetype(FName ArchetypeId) const
{
	return Archetypes.Find(ArchetypeId);
}

const FSkillRow* FRougeCore::FindSkill(FName SkillId) const
{
	return Skills.Find(SkillId);
}

const FFloorRow* FRougeCore::FindFloor(FName FloorId) const
{
	return Floors.Find(FloorId);
}

const FWaveRow* FRougeCore::FindWave(FName FloorId, int32 WaveIndex) const
{
	for (const TPair<FName, FWaveRow>& Pair : Waves)
	{
		if (Pair.Value.FloorId == FloorId && Pair.Value.WaveIndex == WaveIndex)
		{
			return &Pair.Value;
		}
	}
	return nullptr;
}

FName FRougeCore::GetFloorIdByIndex(int32 Index) const
{
	return FloorOrder.IsValidIndex(Index) ? FloorOrder[Index] : NAME_None;
}

FString FRougeCore::GetSkillDisplayName(FName SkillId) const
{
	if (const FSkillRow* Row = FindSkill(SkillId))
	{
		return Row->DisplayName.ToString();
	}
	return SkillId.ToString();
}

FString FRougeCore::GetArchetypeDisplayName(FName ArchetypeId) const
{
	if (ArchetypeId.IsNone())
	{
		return TEXT("—");
	}
	if (const FArchetypeRow* Row = FindArchetype(ArchetypeId))
	{
		return Row->DisplayName.ToString();
	}
	return ArchetypeId.ToString();
}

FString FRougeCore::GetShopItemDisplayName(FName ItemId) const
{
	if (const FShopItemRow* Row = ShopItems.Find(ItemId))
	{
		return Row->DisplayName.ToString();
	}
	return ItemId.ToString();
}

FString FRougeCore::GetFloorDisplayName(FName FloorId) const
{
	if (const FFloorRow* Row = FindFloor(FloorId))
	{
		return Row->DisplayName.ToString();
	}
	return FloorId.ToString();
}

const FRiskLineRow* FRougeCore::FindRiskLine(FName RiskLineId) const
{
	return RiskLines.Find(RiskLineId);
}

const FRiskLineRow* FRougeCore::FindRiskLineForArchetype(FName ArchetypeId) const
{
	for (const FName& Id : RiskLineOrder)
	{
		const FRiskLineRow* Row = RiskLines.Find(Id);
		if (Row && Row->ArchetypeId == ArchetypeId)
		{
			return Row;
		}
	}
	// 占位兜底：风险线表只有一条占位线，流派不匹配时取第一行（口径见 M3 报告「待确认」）
	return RiskLineOrder.Num() > 0 ? RiskLines.Find(RiskLineOrder[0]) : nullptr;
}

FString FRougeCore::GetAffixRarityName(int32 Rarity)
{
	switch (Rarity)
	{
	case 1: return TEXT("稀有");
	case 2: return TEXT("史诗");
	default: return TEXT("普通");
	}
}

// =====================================================================
// FRougeRun：初始化与六选一
// =====================================================================

void FRougeRun::Init(const FRougeCore* InCore, int32 Seed)
{
	Core = InCore;
	Rng.Initialize(Seed);

	StarterSkill = NAME_None;
	StarterArchetype = NAME_None;
	Library.Reset();
	LibraryCap = Core ? Core->Growth.LibraryCapDefault : 8;
	ActiveCap = Core ? Core->Growth.ActiveCapDefault : 3;
	PassiveCap = LibraryCap;
	FloorIndex = 0;
	WaveIndex = 1;
	Level = 1;
	XP = 0;
	Gold = 0;
	PendingLevelUps = 0;
	PityCounter = 0;
	StatBoostCount = 0;
	bRevivesEnabled = false;
	RevivesRemaining = 0;
	PendingBonusRefreshes = 0;
	PendingRefreshBoosts = 0;
	PlayerHP = GetPlayerMaxHP();
	ActiveRiskLineId = NAME_None;
	RiskValue = 0.f;
	PendingAffixWeapon = EWeaponTarget::None;
	InitAffixes();
	Draft = FRougeDraft();
	ShopStock.Reset();
	LockedShopItem = NAME_None;
	ShopPurchases.Reset();
	bAscendConfirmPending = false;
}

TArray<FName> FRougeRun::GetStarterCandidates() const
{
	TArray<FName> Result;
	if (!Core)
	{
		return Result;
	}
	for (const FName& ArchId : Core->ArchetypeOrder)
	{
		if (Core->IsGenericArchetype(ArchId))
		{
			continue;
		}
		for (const FName& SkillId : Core->SkillOrder)
		{
			const FSkillRow* Row = Core->FindSkill(SkillId);
			if (Row && Row->IsStarter && Row->ArchetypeId == ArchId)
			{
				Result.Add(SkillId);
				break;
			}
		}
	}
	return Result;
}

bool FRougeRun::SelectStarter(FName SkillId, FString* OutError)
{
	auto Fail = [OutError](const FString& Msg)
	{
		if (OutError) { *OutError = Msg; }
		return false;
	};
	if (!Core)
	{
		return Fail(TEXT("配置未加载"));
	}
	if (!StarterSkill.IsNone())
	{
		return Fail(TEXT("已经选过启动技能"));
	}
	const FSkillRow* Row = Core->FindSkill(SkillId);
	if (!Row || !Row->IsStarter)
	{
		return Fail(TEXT("不是合法的启动技能"));
	}
	if (Core->IsGenericArchetype(Row->ArchetypeId))
	{
		return Fail(TEXT("启动技能不能属于通用流派"));
	}
	if (Library.Num() != 0)
	{
		return Fail(TEXT("技能库不为空，不能重新选择启动技能"));
	}
	StarterSkill = SkillId;
	StarterArchetype = Row->ArchetypeId;
	Library.Add({SkillId, 1});
	return true;
}

// =====================================================================
// FRougeRun：技能库查询
// =====================================================================

int32 FRougeRun::GetSlotsUsed() const
{
	return Library.Num();
}

int32 FRougeRun::GetActiveCount() const
{
	int32 Count = 0;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		if (IsSkillActiveType(Owned.SkillId))
		{
			++Count;
		}
	}
	return Count;
}

int32 FRougeRun::GetPassiveCount() const
{
	int32 Count = 0;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		if (!IsSkillActiveType(Owned.SkillId))
		{
			++Count;
		}
	}
	return Count;
}

int32 FRougeRun::GetGenericCount() const
{
	if (!Core)
	{
		return 0;
	}
	int32 Count = 0;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
		if (Row && Core->IsGenericArchetype(Row->ArchetypeId))
		{
			Count += Owned.Level;
		}
	}
	return Count;
}

int32 FRougeRun::GetFreeSlots() const
{
	return FMath::Max(0, LibraryCap - GetSlotsUsed());
}

const FRougeOwnedSkill* FRougeRun::FindOwned(FName SkillId) const
{
	for (const FRougeOwnedSkill& Owned : Library)
	{
		if (Owned.SkillId == SkillId)
		{
			return &Owned;
		}
	}
	return nullptr;
}

FRougeOwnedSkill* FRougeRun::FindOwnedMutable(FName SkillId)
{
	for (FRougeOwnedSkill& Owned : Library)
	{
		if (Owned.SkillId == SkillId)
		{
			return &Owned;
		}
	}
	return nullptr;
}

int32 FRougeRun::GetSkillLevel(FName SkillId) const
{
	const FRougeOwnedSkill* Owned = FindOwned(SkillId);
	return Owned ? Owned->Level : 0;
}

bool FRougeRun::IsSkillOwned(FName SkillId) const
{
	return FindOwned(SkillId) != nullptr;
}

bool FRougeRun::IsSkillActiveType(FName SkillId) const
{
	if (!Core)
	{
		return false;
	}
	const FSkillRow* Row = Core->FindSkill(SkillId);
	return Row && Row->SkillType == ESkillType::Active;
}

FName FRougeRun::GetDominantArchetype() const
{
	if (!Core || Library.Num() == 0)
	{
		return StarterArchetype;
	}

	// 统计每个非通用流派的占格数（= 该流派技能等级之和）
	TMap<FName, int32> SlotsByArchetype;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
		if (!Row || Core->IsGenericArchetype(Row->ArchetypeId))
		{
			continue;
		}
		SlotsByArchetype.FindOrAdd(Row->ArchetypeId) += Owned.Level;
	}
	if (SlotsByArchetype.Num() == 0)
	{
		return StarterArchetype;
	}

	auto SortOrderOf = [this](FName ArchId) -> int32
	{
		const FArchetypeRow* Row = Core->FindArchetype(ArchId);
		return Row ? Row->SortOrder : MAX_int32;
	};
	// 确定性比较：占格多者优先 → 并列时初始六选一流派优先 → 再并列时 SortOrder 小者优先 → RowName 字典序
	auto IsBetter = [this, &SortOrderOf](FName A, int32 SlotsA, FName B, int32 SlotsB) -> bool
	{
		if (SlotsA != SlotsB)
		{
			return SlotsA > SlotsB;
		}
		const bool bAStarter = (A == StarterArchetype);
		const bool bBStarter = (B == StarterArchetype);
		if (bAStarter != bBStarter)
		{
			return bAStarter;
		}
		const int32 OA = SortOrderOf(A);
		const int32 OB = SortOrderOf(B);
		if (OA != OB)
		{
			return OA < OB;
		}
		return A.ToString() < B.ToString();
	};

	FName BestArch = NAME_None;
	int32 BestSlots = -1;
	for (const TPair<FName, int32>& Pair : SlotsByArchetype)
	{
		if (BestArch.IsNone() || IsBetter(Pair.Key, Pair.Value, BestArch, BestSlots))
		{
			BestArch = Pair.Key;
			BestSlots = Pair.Value;
		}
	}
	return BestArch;
}

FName FRougeRun::GetPityArchetype() const
{
	const FName Dominant = GetDominantArchetype();
	if (Dominant.IsNone() || (Core && Core->IsGenericArchetype(Dominant)))
	{
		return StarterArchetype;
	}
	return Dominant;
}

bool FRougeRun::IsPityDue() const
{
	return Core && PityCounter >= Core->Growth.PityInterval;
}

const FDraftStateWeightRow* FRougeRun::FindStateRow(int32 FreeSlots) const
{
	if (!Core)
	{
		return nullptr;
	}
	for (const FDraftStateWeightRow& Row : Core->DraftStates)
	{
		if (FreeSlots >= Row.SlotsFreeMin && FreeSlots <= Row.SlotsFreeMax)
		{
			return &Row;
		}
	}
	return nullptr;
}

ESkillLibraryState FRougeRun::GetLibraryState(int32* OutFreeSlots) const
{
	const int32 Free = GetFreeSlots();
	if (OutFreeSlots)
	{
		*OutFreeSlots = Free;
	}
	if (const FDraftStateWeightRow* Row = FindStateRow(Free == 0 ? 0 : (GetSlotsUsed() <= FMath::FloorToInt(.7f * LibraryCap) ? 3 : 1)))
	{
		if (Row->SlotsFreeMin == 0)
		{
			return ESkillLibraryState::Full;
		}
		if (Row->SlotsFreeMax < 3)
		{
			return ESkillLibraryState::NearFull;
		}
		return ESkillLibraryState::NotFull;
	}
	if (Free <= 0)
	{
		return ESkillLibraryState::Full;
	}
	return Free <= 2 ? ESkillLibraryState::NearFull : ESkillLibraryState::NotFull;
}

// =====================================================================
// FRougeRun：权重
// =====================================================================

FRougeSlotWeights FRougeRun::ComputeSlotWeights(bool bHasDominant, bool bHasGeneric, bool bHasOther, float DominantRelativeBonus) const
{
	FRougeSlotWeights W;
	if (!Core)
	{
		return W;
	}
	int32 DominantCount = 0;
	const FName Dominant = GetDominantArchetype();
	for (const FRougeOwnedSkill& Owned : Library)
	{
		const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
		if (Row && Row->ArchetypeId == Dominant) DominantCount += Owned.Level;
	}
	const auto Multiplier = [](int32 Count) { return 1.f + FMath::Min(.20f, .02f * Count); };
	float WD = bHasDominant ? Core->Growth.BaseWeightDominant * Multiplier(DominantCount) * (1.f + DominantRelativeBonus) : 0.f;
	float WG = bHasGeneric ? Core->Growth.BaseWeightGeneric * Multiplier(GetGenericCount()) : 0.f;
	float OtherMultiplier = 0.f;
	int32 OtherCount = 0;
	for (const auto& Pair : Core->Archetypes)
	{
		if (Pair.Key == Dominant || Pair.Value.IsGeneric) continue;
		int32 Count = 0;
		for (const FRougeOwnedSkill& Owned : Library)
		{
			const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
			if (Row && Row->ArchetypeId == Pair.Key) Count += Owned.Level;
		}
		OtherMultiplier += Multiplier(Count);
		++OtherCount;
	}
	float WO = bHasOther ? Core->Growth.BaseWeightOther * (OtherCount ? OtherMultiplier / OtherCount : 1.f) : 0.f;

	const float Total = WD + WG + WO;
	if (Total <= KINDA_SMALL_NUMBER)
	{
		return W;
	}
	WD /= Total;
	WG /= Total;
	WO /= Total;

	// 归一化后主导权重超过封顶 → 封顶，并把剩余权重按原比例分给其他可用桶
	const float Cap = Core->Growth.DominantWeightCap;
	const float Others = WG + WO;
	if (WD > Cap && Others > KINDA_SMALL_NUMBER)
	{
		WD = Cap;
		const float Scale = (1.f - Cap) / Others;
		WG *= Scale;
		WO *= Scale;
	}

	W.Dominant = WD;
	W.Generic = WG;
	W.Other = WO;
	return W;
}

// =====================================================================
// FRougeRun：三选一
// =====================================================================

bool FRougeRun::CanAddNewSkillNow(const FSkillRow& Skill) const
{
	if (!Core)
	{
		return false;
	}
	// 新技能 1 级进库：占格 +1 不得超过默认上限，也不得超过硬上限
	const int32 NextSlots = GetSlotsUsed() + 1;
	if (NextSlots > LibraryCap || NextSlots > Core->Growth.LibraryCapHard)
	{
		return false;
	}
	// 主动技能受主动上限约束；被动技能受被动容量约束（被动槽扩展只加 PassiveCap）
	if (Skill.SkillType == ESkillType::Active)
	{
		if (NextSlots > Core->Growth.LibraryCapDefault && GetSlotsUsed() >= Core->Growth.LibraryCapDefault) return false;
		const int32 NextActive = GetActiveCount() + 1;
		if (NextActive > ActiveCap || NextActive > Core->Growth.ActiveCapHard)
		{
			return false;
		}
	}
	else
	{
		const int32 NextPassive = GetPassiveCount() + 1;
		if (NextPassive > PassiveCap || NextPassive > GetPassiveCapHard())
		{
			return false;
		}
	}
	return true;
}

bool FRougeRun::CanUpgradeNow() const
{
	if (!Core)
	{
		return false;
	}
	// 升级 +1 格：任何情况不得超过硬上限（已满默认占格时仍可升级，直到硬上限）
	return GetSlotsUsed() <= Core->Growth.LibraryCapHard;
}

bool FRougeRun::CanReplaceWith(FName NewSkillId, FName DiscardSkillId) const
{
	if (!Core || DiscardSkillId.IsNone())
	{
		return false;
	}
	const FSkillRow* NewRow = Core->FindSkill(NewSkillId);
	const FRougeOwnedSkill* Old = FindOwned(DiscardSkillId);
	if (!NewRow || !Old)
	{
		return false;
	}
	if (NewRow->InNormalPool == false || IsSkillOwned(NewSkillId))
	{
		return false;
	}
	const FSkillRow* OldRow = Core->FindSkill(Old->SkillId);
	if (!OldRow)
	{
		return false;
	}
	// 主动个数：丢弃主动/被动 + 新技能主动/被动 后的数量不得超上限与硬上限
	const int32 NewActive = GetActiveCount()
		- (OldRow->SkillType == ESkillType::Active ? 1 : 0)
		+ (NewRow->SkillType == ESkillType::Active ? 1 : 0);
	if (NewActive > ActiveCap || NewActive > Core->Growth.ActiveCapHard)
	{
		return false;
	}
	const int32 NewPassive = GetPassiveCount()
		- (OldRow->SkillType == ESkillType::Passive ? 1 : 0)
		+ (NewRow->SkillType == ESkillType::Passive ? 1 : 0);
	if (NewPassive > PassiveCap || NewPassive > GetPassiveCapHard())
	{
		return false;
	}
	// 占格：旧技能整体移除（不返还等级），新技能 1 级 → 占格 = 旧占格 - 旧等级 + 1
	const int32 NewSlots = GetSlotsUsed();
	if (NewActive > Core->Growth.LibraryCapDefault || NewSlots - NewPassive > Core->Growth.LibraryCapDefault) return false;
	if (NewSlots > Core->Growth.LibraryCapHard)
	{
		return false;
	}
	return true;
}

bool FRougeRun::HasValidDiscardOption(FName NewSkillId) const
{
	for (const FRougeOwnedSkill& Owned : Library)
	{
		if (CanReplaceWith(NewSkillId, Owned.SkillId))
		{
			return true;
		}
	}
	return false;
}

TArray<FName> FRougeRun::GetValidDiscardOptions(FName NewSkillId) const
{
	TArray<FName> Options;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		if (CanReplaceWith(NewSkillId, Owned.SkillId))
		{
			Options.Add(Owned.SkillId);
		}
	}
	return Options;
}

bool FRougeRun::IsSkillAllowedInPool(const FSkillRow& Row, FName DominantArchetype) const
{
	// 外援版（GrantsLethalRisk=False）正常入池，不产生第二致命线；
	// 非主导流派的致命技能（GrantsLethalRisk=True 且非外援版）不得入池，只允许其外援版出现。
	if (Row.GrantsLethalRisk && IsRiskLineActive() && GetActiveRiskLine()->ArchetypeId != Row.ArchetypeId)
	{
		return false;
	}
	return true;
}

TArray<FName> FRougeRun::CollectPool(ERougeDraftCategory Category, int32 Bucket, const TArray<FName>& Exclude, FName DominantArchetype, int32 FreeSlots, FName ForceArchetype) const
{
	TArray<FName> Out;
	if (!Core)
	{
		return Out;
	}
	for (const FName& Id : Core->SkillOrder)
	{
		if (Exclude.Contains(Id))
		{
			continue;
		}
		const FSkillRow* Row = Core->FindSkill(Id);
		if (!Row)
		{
			continue;
		}
		if (Category != ERougeDraftCategory::Upgrade)
		{
			if (!IsSkillAllowedInPool(*Row, DominantArchetype)
				|| Row->WeaponTarget == EWeaponTarget::Secondary || Row->WeaponTarget == EWeaponTarget::Consumable)
				continue;

			TArray<FString> Required;
			Row->RequiredAnySkills.ParseIntoArray(Required, TEXT("|"), true);
			if (Required.Num() > 0 && !Required.ContainsByPredicate([this](const FString& Skill)
				{ return IsSkillOwned(FName(*Skill)); })) continue;

			if (!Row->RequiredRiskArchetype.IsNone())
			{
				const FRiskLineRow* Risk = GetActiveRiskLine();
				if (!Risk || (Row->RequiredRiskArchetype == FName(TEXT("Other"))
					? Risk->ArchetypeId == Row->ArchetypeId : Risk->ArchetypeId != Row->RequiredRiskArchetype)) continue;
			}
			if (!Row->ExclusiveGroup.IsNone())
			{
				bool bConflict = false;
				for (const FRougeOwnedSkill& Owned : Library)
				{
					const FSkillRow* Existing = Core->FindSkill(Owned.SkillId);
					bConflict |= Existing && Existing->ExclusiveGroup == Row->ExclusiveGroup;
				}
				if (bConflict) continue;
			}
		}
		const bool bGeneric = Core->IsGenericArchetype(Row->ArchetypeId);
		bool bInBucket = false;
		if (!ForceArchetype.IsNone())
		{
			// 保底专用：只收集该流派（专属 = 属于保底流派池）
			bInBucket = (!bGeneric && Row->ArchetypeId == ForceArchetype);
		}
		else if (Bucket == 0)
		{
			bInBucket = (!bGeneric && Row->ArchetypeId == DominantArchetype);
		}
		else if (Bucket == 1)
		{
			bInBucket = bGeneric;
		}
		else
		{
			bInBucket = (!bGeneric && Row->ArchetypeId != DominantArchetype);
		}
		if (!bInBucket)
		{
			continue;
		}

		if (Category == ERougeDraftCategory::NewUnlock)
		{
			if (!Row->InNormalPool || IsSkillOwned(Id) || !CanAddNewSkillNow(*Row))
			{
				continue;
			}
		}
		else if (Category == ERougeDraftCategory::Upgrade)
		{
			const FRougeOwnedSkill* Owned = FindOwned(Id);
			if (!Owned || Owned->Level >= Row->MaxLevel || !CanUpgradeNow())
			{
				continue;
			}
		}
		else // Replace
		{
			if (FreeSlots > 0)
			{
				continue; // 仅已满（无空格）时出现替换
			}
			if (!Row->InNormalPool || IsSkillOwned(Id) || !HasValidDiscardOption(Id))
			{
				continue;
			}
		}
		Out.Add(Id);
	}
	return Out;
}

int32 FRougeRun::PickIndexWeighted(const TArray<float>& Weights)
{
	float Sum = 0.f;
	for (const float W : Weights)
	{
		if (W > 0.f)
		{
			Sum += W;
		}
	}
	if (Sum <= KINDA_SMALL_NUMBER)
	{
		return -1;
	}
	float Roll = Rng.FRand() * Sum;
	for (int32 i = 0; i < Weights.Num(); ++i)
	{
		if (Weights[i] <= 0.f)
		{
			continue;
		}
		Roll -= Weights[i];
		if (Roll <= 0.f)
		{
			return i;
		}
	}
	// 浮点兜底：返回最后一个正权重下标
	for (int32 i = Weights.Num() - 1; i >= 0; --i)
	{
		if (Weights[i] > 0.f)
		{
			return i;
		}
	}
	return -1;
}

void FRougeRun::GenerateDraftCandidates()
{
	Draft.Candidates.Reset();
	Draft.bPitySatisfied = false;
	if (!Core)
	{
		return;
	}
	const int32 Free = GetFreeSlots();
	Draft.FreeSlots = Free;
	Draft.State = GetLibraryState();
	const FDraftStateWeightRow* StateRow = FindStateRow(Free == 0 ? 0 :
		(GetSlotsUsed() <= FMath::FloorToInt(.7f * LibraryCap) ? 3 : 1));
	if (!StateRow)
	{
		return;
	}
	const FName Dominant = GetDominantArchetype();

	// 状态权重：新解锁 / 升级 / 替换（下标同 ERougeDraftCategory）
	const float CatWeights[3] = { StateRow->NewUnlockWeight, StateRow->UpgradeWeight, StateRow->ReplaceWeight };

	TArray<FName> Chosen;

	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		// ---- M3 保底：到达间隔时，1 号位必须是「保底流派」专属技能 ----
		// 保底候选同样通过 CollectPool 受池 / 上限 / 满库 / 外援版规则约束。
		if (Draft.bPityActive && Slot == 0)
		{
			const FName PityArch = GetPityArchetype();
			TArray<FName> PityPools[3];
			for (int32 c = 0; c < 3; ++c)
			{
				PityPools[c] = CollectPool((ERougeDraftCategory)c, 0, Chosen, Dominant, Free, PityArch);
				PityPools[c].RemoveAll([this](FName Id)
				{
					const FSkillRow* Row = Core->FindSkill(Id);
					return !Row || !Row->PityEligible;
				});
			}
			TArray<float> PityCatW;
			PityCatW.Init(0.f, 3);
			for (int32 c = 0; c < 3; ++c)
			{
				if (CatWeights[c] > 0.f && PityPools[c].Num() > 0)
				{
					PityCatW[c] = CatWeights[c];
				}
			}
			const int32 PityCat = PickIndexWeighted(PityCatW);
			if (PityCat >= 0)
			{
				const FName Picked = PityPools[PityCat][Rng.RandRange(0, PityPools[PityCat].Num() - 1)];
				Chosen.Add(Picked);
				FRougeDraftCandidate Cand;
				Cand.SkillId = Picked;
				Cand.Category = (ERougeDraftCategory)PityCat;
				if (Cand.Category == ERougeDraftCategory::Upgrade)
				{
					Cand.FromLevel = GetSkillLevel(Picked);
					Cand.ToLevel = Cand.FromLevel + 1;
				}
				else
				{
					Cand.FromLevel = 0;
					Cand.ToLevel = 1;
				}
				Draft.Candidates.Add(Cand);
				Draft.bPitySatisfied = true;
				continue;
			}
			// 兜底：保底流派无任何合法候选 → 本次不强制（计数不清零），退化到普通权重规则
		}

		// 收集三类 × 三桶（主导 / 通用 / 其他）的当前可选池
		TArray<FName> Pools[3][3];
		for (int32 c = 0; c < 3; ++c)
		{
			for (int32 b = 0; b < 3; ++b)
			{
				Pools[c][b] = CollectPool((ERougeDraftCategory)c, b, Chosen, Dominant, Free);
			}
		}

		// 1 号位（Slot 0）：限定来自主导流派池；主导池完全无候选时退化为普通权重规则
		bool bDominantOnly = (Slot == 0);
		if (bDominantOnly)
		{
			bool bAnyInDominant = false;
			for (int32 c = 0; c < 3; ++c)
			{
				if (Pools[c][0].Num() > 0)
				{
					bAnyInDominant = true;
					break;
				}
			}
			if (!bAnyInDominant)
			{
				bDominantOnly = false;
			}
		}

		if (Slot == 2)
		{
			bool bHasMix = false;
			for (int32 Category = 0; Category < 3; ++Category)
			{
				bHasMix |= CatWeights[Category] > 0.f && (Pools[Category][1].Num() > 0 || Pools[Category][2].Num() > 0);
			}
			if (bHasMix)
			{
				for (auto& Pool : Pools) Pool[0].Reset();
			}
		}

		// ① 选类别：按三态权重组，仅在「该类别有可用候选」的类别里按权抽取
		TArray<float> CatW;
		CatW.Init(0.f, 3);
		for (int32 c = 0; c < 3; ++c)
		{
			if (CatWeights[c] <= 0.f)
			{
				continue;
			}
			bool bAvail = false;
			if (bDominantOnly)
			{
				bAvail = Pools[c][0].Num() > 0;
			}
			else
			{
				bAvail = (Pools[c][0].Num() + Pools[c][1].Num() + Pools[c][2].Num()) > 0;
			}
			if (bAvail)
			{
				CatW[c] = CatWeights[c];
			}
		}
		const int32 Cat = PickIndexWeighted(CatW);
		if (Cat < 0)
		{
			FRougeDraftCandidate& Fallback = Draft.Candidates.AddDefaulted_GetRef();
			Fallback.Category = ERougeDraftCategory::GoldFallback;
			Fallback.ToLevel = Core->Tuning.EnemyGoldDropAmount;
			continue;
		}

		// ② 选桶：1 号位固定主导桶；2/3 号位按基础权重（归一化 + 主导封顶 70%）
		TArray<FName> PickList;
		if (bDominantOnly)
		{
			PickList = Pools[Cat][0];
		}
		else
		{
			const FRougeSlotWeights W = ComputeSlotWeights(
				Pools[Cat][0].Num() > 0,
				Pools[Cat][1].Num() > 0,
				Pools[Cat][2].Num() > 0,
				Draft.SlotWeightDominantBonus);
			TArray<float> BucketW;
			BucketW.Add(W.Dominant);
			BucketW.Add(W.Generic);
			BucketW.Add(W.Other);
			const int32 Bucket = PickIndexWeighted(BucketW);
			if (Bucket < 0)
			{
				break;
			}
			PickList = Pools[Cat][Bucket];
		}
		if (PickList.Num() == 0)
		{
			break;
		}

		// ③ 在桶内均匀抽一个技能
		TArray<float> SkillWeights;
		for (FName CandidateId : PickList)
		{
			const FSkillRow* CandidateRow = Core->FindSkill(CandidateId);
			int32 ArchCount = 0;
			int32 PoolCount = 0;
			for (const FRougeOwnedSkill& Owned : Library)
			{
				const FSkillRow* OwnedRow = Core->FindSkill(Owned.SkillId);
				if (OwnedRow && OwnedRow->ArchetypeId == CandidateRow->ArchetypeId) ArchCount += Owned.Level;
			}
			for (FName PoolId : PickList)
			{
				if (Core->FindSkill(PoolId)->ArchetypeId == CandidateRow->ArchetypeId) ++PoolCount;
			}
			SkillWeights.Add((1.f + FMath::Min(.2f, .02f * ArchCount)) / FMath::Max(1, PoolCount));
		}
		const int32 PickIndex = PickIndexWeighted(SkillWeights);
		const FName Picked = PickList[FMath::Max(0, PickIndex)];
		Chosen.Add(Picked);

		FRougeDraftCandidate Cand;
		Cand.SkillId = Picked;
		Cand.Category = (ERougeDraftCategory)Cat;
		if (Cand.Category == ERougeDraftCategory::Upgrade)
		{
			Cand.FromLevel = GetSkillLevel(Picked);
			Cand.ToLevel = Cand.FromLevel + 1;
		}
		else
		{
			Cand.FromLevel = 0;
			Cand.ToLevel = 1;
		}
		Draft.Candidates.Add(Cand);
	}

	// 满库态保底：至少 MinUpgradeOptions 个升级选项（优先把非升级候选替换为可升级的已有技能）
	int32 UpgradeCount = 0;
	for (const FRougeDraftCandidate& C : Draft.Candidates)
	{
		if (C.Category == ERougeDraftCategory::Upgrade)
		{
			++UpgradeCount;
		}
	}
	if (UpgradeCount < StateRow->MinUpgradeOptions)
	{
		for (int32 i = 0; i < Draft.Candidates.Num() && UpgradeCount < StateRow->MinUpgradeOptions; ++i)
		{
			if (Draft.Candidates[i].Category == ERougeDraftCategory::Upgrade)
			{
				continue;
			}
			// 保底候选不得被满库兜底替换掉（保底同样受 MinUpgradeOptions 约束）
			if (Draft.bPityActive && i == 0 && Draft.bPitySatisfied)
			{
				const FSkillRow* Protected = Core->FindSkill(Draft.Candidates[i].SkillId);
				if (Protected && Protected->ArchetypeId == GetPityArchetype())
				{
					continue;
				}
			}
			TArray<FName> UpPool;
			if (CanUpgradeNow())
			{
				for (const FRougeOwnedSkill& Owned : Library)
				{
					if (Chosen.Contains(Owned.SkillId))
					{
						continue;
					}
					const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
					if (Row && Owned.Level < Row->MaxLevel)
					{
						UpPool.Add(Owned.SkillId);
					}
				}
			}
			if (UpPool.Num() == 0)
			{
				break; // 没有可升级技能（全部满级或已达硬上限）：兜底放弃
			}
			const FName Picked = UpPool[Rng.RandRange(0, UpPool.Num() - 1)];
			Chosen.Remove(Draft.Candidates[i].SkillId);
			Chosen.Add(Picked);
			Draft.Candidates[i].SkillId = Picked;
			Draft.Candidates[i].Category = ERougeDraftCategory::Upgrade;
			Draft.Candidates[i].FromLevel = GetSkillLevel(Picked);
			Draft.Candidates[i].ToLevel = Draft.Candidates[i].FromLevel + 1;
			++UpgradeCount;
		}
	}
}

bool FRougeRun::OpenDraft()
{
	if (!Core || PendingLevelUps <= 0)
	{
		return false;
	}
	--PendingLevelUps;
	// 每次升级保底计数 +1；刷新不重置
	++PityCounter;
	Draft = FRougeDraft();
	Draft.bActive = true;
	Draft.bPityActive = IsPityDue(); // 本次升级是否到达保底间隔
	Draft.RefreshesLeft = Core->Growth.FreeRefreshCount + PendingBonusRefreshes;
	PendingBonusRefreshes = 0;
	GenerateDraftCandidates();
	// 触发后计数清零（保底候选成功生成才算触发；无可用技能时保留到下次，见 M3 报告待确认）
	if (Draft.bPityActive && Draft.bPitySatisfied)
	{
		PityCounter = 0;
	}
	return true;
}

bool FRougeRun::RefreshDraft()
{
	if (!Draft.bActive || Draft.RefreshesLeft <= 0)
	{
		return false;
	}
	--Draft.RefreshesLeft;
	// 刷新倾向增幅器：只作用「下一次刷新」，用后消耗
	float Bonus = 0.f;
	if (Core && PendingRefreshBoosts > 0)
	{
		Bonus = Core->Growth.RefreshDominantBonus;
		--PendingRefreshBoosts;
	}
	Draft.SlotWeightDominantBonus = Bonus;
	// 注意：刷新不重置保底计数；保底仍强制（Draft.bPityActive 保持）
	GenerateDraftCandidates();
	return true;
}

bool FRougeRun::ApplyDraftCandidate(int32 CandidateIndex, FName DiscardSkillId, FString* OutError)
{
	auto Fail = [OutError](const FString& Msg)
	{
		if (OutError) { *OutError = Msg; }
		return false;
	};
	if (!Core)
	{
		return Fail(TEXT("配置未加载"));
	}
	if (!Draft.bActive)
	{
		return Fail(TEXT("当前没有进行中的三选一"));
	}
	if (!Draft.Candidates.IsValidIndex(CandidateIndex))
	{
		return Fail(TEXT("候选下标越界"));
	}
	const FRougeDraftCandidate Cand = Draft.Candidates[CandidateIndex];
	const bool bDisplayedSpecialty = Draft.Candidates.ContainsByPredicate([this](const FRougeDraftCandidate& Option)
	{
		const FSkillRow* Row = Core->FindSkill(Option.SkillId);
		return Row && Row->ArchetypeId == GetPityArchetype() && Row->PityEligible;
	});
	if (Cand.Category == ERougeDraftCategory::GoldFallback)
	{
		Gold += Cand.ToLevel;
		if (bDisplayedSpecialty) PityCounter = 0;
		Draft.bActive = false;
		Draft.Candidates.Reset();
		return true;
	}
	const FSkillRow* Row = Core->FindSkill(Cand.SkillId);
	if (!Row)
	{
		return Fail(TEXT("候选技能不存在"));
	}

	switch (Cand.Category)
	{
	case ERougeDraftCategory::NewUnlock:
	{
		if (!Row->InNormalPool || IsSkillOwned(Cand.SkillId))
		{
			return Fail(TEXT("候选不是可解锁的新技能"));
		}
		if (!CanAddNewSkillNow(*Row))
		{
			return Fail(TEXT("新技能会超出技能库占格上限或主动上限"));
		}
		Library.Add({Cand.SkillId, 1});
		break;
	}
	case ERougeDraftCategory::Upgrade:
	{
		FRougeOwnedSkill* Owned = FindOwnedMutable(Cand.SkillId);
		if (!Owned || Owned->Level >= Row->MaxLevel)
		{
			return Fail(TEXT("该技能不存在或已满级"));
		}
		if (!CanUpgradeNow())
		{
			return Fail(TEXT("升级会突破占格硬上限"));
		}
		Owned->Level += 1;
		break;
	}
	case ERougeDraftCategory::Replace:
	{
		if (GetFreeSlots() > 0)
		{
			return Fail(TEXT("未满库时不能使用替换"));
		}
		if (DiscardSkillId.IsNone())
		{
			return Fail(TEXT("替换需要先指定要丢弃的技能"));
		}
		if (!CanReplaceWith(Cand.SkillId, DiscardSkillId))
		{
			return Fail(TEXT("替换不合法：会突破上限或目标不存在"));
		}
		// 旧技能完全移除（不返还等级/占格），新技能 1 级进库
		Library.RemoveAll([DiscardSkillId](const FRougeOwnedSkill& O) { return O.SkillId == DiscardSkillId; });
		Library.Add({Cand.SkillId, 1});
		break;
	}
	default:
		return Fail(TEXT("未知候选类别"));
	}

	// 获得首个 GrantsLethalRisk 技能时激活唯一一条致命风险线（升级到已有致命技能时幂等）
	NotifySkillAcquired(Cand.SkillId);
	if (bDisplayedSpecialty) PityCounter = 0;

	Draft.bActive = false;
	Draft.Candidates.Reset();
	return true;
}

bool FRougeRun::SkipEmptyDraft()
{
	if (!Draft.bActive || Draft.Candidates.Num() > 0)
	{
		return false;
	}
	Draft.bActive = false;
	return true;
}

// =====================================================================
// FRougeRun：经验、金币、血量
// =====================================================================

int32 FRougeRun::GetXPToNextLevel() const
{
	if (!Core)
	{
		return 100;
	}
	const float Value = Core->Tuning.XpLevelBase + Core->Tuning.XpLevelGrowth * (Level - 1);
	return FMath::Max(1, FMath::RoundToInt(Value));
}

void FRougeRun::AddXP(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	XP += Amount;
	while (XP >= GetXPToNextLevel())
	{
		XP -= GetXPToNextLevel();
		++Level;
		++PendingLevelUps;
	}
}

void FRougeRun::AddGold(int32 Amount)
{
	if (Amount > 0)
	{
		Gold += Amount;
	}
}

bool FRougeRun::SpendGold(int32 Amount)
{
	if (Amount < 0 || Gold < Amount)
	{
		return false;
	}
	Gold -= Amount;
	return true;
}

// =====================================================================
// FRougeRun：M3 唯一致命风险线
// =====================================================================

bool FRougeRun::IsRiskLineActive() const
{
	return !ActiveRiskLineId.IsNone() && Core && Core->RiskLines.Contains(ActiveRiskLineId);
}

const FRiskLineRow* FRougeRun::GetActiveRiskLine() const
{
	return IsRiskLineActive() ? Core->FindRiskLine(ActiveRiskLineId) : nullptr;
}

void FRougeRun::NotifySkillAcquired(FName SkillId)
{
	if (!Core || IsRiskLineActive())
	{
		return;
	}
	const FSkillRow* Row = Core->FindSkill(SkillId);
	if (!Row || !Row->GrantsLethalRisk)
	{
		return;
	}
	const FRiskLineRow* Line = Core->FindRiskLineForArchetype(Row->ArchetypeId);
	if (!Line)
	{
		return;
	}
	// 反查行名（风险线表是只读配置，指针比较即可定位唯一行）
	for (const FName& Id : Core->RiskLineOrder)
	{
		if (Core->FindRiskLine(Id) == Line)
		{
			ActiveRiskLineId = Id;
			break;
		}
	}
	if (IsRiskLineActive())
	{
		// 回炉过热（RISK_03）与雷殛（RISK_02）都从 0 起步；其余风险线沿用通用初始值。
		const bool bZeroStart = ActiveRiskLineId == FName(TEXT("RISK_03")) || ActiveRiskLineId == FName(TEXT("RISK_02"));
		RiskValue = bZeroStart ? 0.f : FMath::Max(0.f, Core->Tuning.RiskGainOnAcquire);
	}
}

void FRougeRun::AddRisk(float Delta)
{
	if (!IsRiskLineActive() || Delta <= 0.f)
	{
		return;
	}
	const FRiskLineRow* Line = GetActiveRiskLine();
	RiskValue = FMath::Clamp(RiskValue + Delta, 0.f, Line ? Line->MaxValue : RiskValue + Delta);
}

void FRougeRun::MitigateRisk()
{
	if (!IsRiskLineActive() || !Core)
	{
		return;
	}
	// 商店缓解品幅度按风险线取各自调参：回炉过热用 FoundryShopCooling，雷殛用过载泄放 ThunderShopVent。
	float Amount = Core->Tuning.RiskMitigationAmount;
	if (ActiveRiskLineId == FName(TEXT("RISK_03")))
	{
		Amount = Core->Tuning.FoundryShopCooling;
	}
	else if (ActiveRiskLineId == FName(TEXT("RISK_02")))
	{
		Amount = Core->Tuning.ThunderShopVent;
	}
	RiskValue = FMath::Max(0.f, RiskValue - Amount);
}

bool FRougeRun::IsRiskWarning() const
{
	const FRiskLineRow* Line = GetActiveRiskLine();
	return Line && RiskValue >= Line->WarningThreshold;
}

bool FRougeRun::IsRiskFatal() const
{
	const FRiskLineRow* Line = GetActiveRiskLine();
	return Line && RiskValue >= Line->FatalThreshold;
}

// =====================================================================
// FRougeRun：M3 初始武器改造与词条
// =====================================================================

void FRougeRun::InitAffixes()
{
	PistolAffixes.Reset();
	KnifeAffixes.Reset();
	const int32 Slots = Core ? FMath::Max(2, Core->Tuning.AffixSlotsPerWeapon) : 2;
	for (int32 i = 0; i < Slots; ++i)
	{
		FRougeAffix A;
		A.Rarity = 0;
		A.StatPct = GetAffixStatPct(0);
		A.bLocked = false;
		PistolAffixes.Add(A);
		KnifeAffixes.Add(A);
	}
}

float FRougeRun::GetAffixStatPct(int32 Rarity) const
{
	if (!Core)
	{
		return 0.f;
	}
	switch (Rarity)
	{
	case 1: return Core->Tuning.AffixRareStatPct;
	case 2: return Core->Tuning.AffixEpicStatPct;
	default: return Core->Tuning.AffixCommonStatPct;
	}
}

int32 FRougeRun::GetWeaponModLevel(EWeaponTarget Weapon) const
{
	if (!Core)
	{
		return 0;
	}
	int32 Sum = 0;
	for (const FRougeOwnedSkill& Owned : Library)
	{
		const FSkillRow* Row = Core->FindSkill(Owned.SkillId);
		if (Row && Row->WeaponTarget == Weapon && Owned.SkillId != FName(TEXT("RF_PISTOL")) && Owned.SkillId != FName(TEXT("RF_KNIFE")))
		{
			Sum += Owned.Level;
		}
	}
	return Sum;
}

const TArray<FRougeAffix>& FRougeRun::GetAffixes(EWeaponTarget Weapon) const
{
	return Weapon == EWeaponTarget::Knife ? KnifeAffixes : PistolAffixes;
}

FString FRougeRun::GetAffixSummary(EWeaponTarget Weapon) const
{
	const TArray<FRougeAffix>& Arr = GetAffixes(Weapon);
	FString S;
	for (int32 i = 0; i < Arr.Num(); ++i)
	{
		S += FString::Printf(TEXT("%d:%s(%.0f%%)%s "), i + 1,
			*FRougeCore::GetAffixRarityName(Arr[i].Rarity), Arr[i].StatPct * 100.f,
			Arr[i].bLocked ? TEXT("[锁]") : TEXT(""));
	}
	return S.TrimEnd();
}

bool FRougeRun::IsWeaponEquipped(EWeaponTarget Weapon) const
{
	// M3 规则层：初始手枪与小刀均视为已装备（M4 才补小刀挥砍与武器切换输入）
	return Weapon == EWeaponTarget::Pistol || Weapon == EWeaponTarget::Knife;
}

EWeaponTarget FRougeRun::GetWeaponForShopItem(FName ItemId) const
{
	const FString Name = ItemId.ToString().ToUpper();
	if (Name.Contains(TEXT("PISTOL")))
	{
		return EWeaponTarget::Pistol;
	}
	if (Name.Contains(TEXT("KNIFE")))
	{
		return EWeaponTarget::Knife;
	}
	return EWeaponTarget::None;
}

bool FRougeRun::RerollAffix(EWeaponTarget Weapon, int32 Slot, FString* OutError)
{
	auto Fail = [OutError](const FString& Msg)
	{
		if (OutError) { *OutError = Msg; }
		return false;
	};
	if (!Core)
	{
		return Fail(TEXT("配置未加载"));
	}
	if (Weapon != EWeaponTarget::Pistol && Weapon != EWeaponTarget::Knife)
	{
		return Fail(TEXT("武器不合法"));
	}
	TArray<FRougeAffix>& Arr = Weapon == EWeaponTarget::Knife ? KnifeAffixes : PistolAffixes;
	if (!Arr.IsValidIndex(Slot))
	{
		return Fail(TEXT("词条槽下标越界"));
	}
	if (Arr[Slot].bLocked)
	{
		return Fail(TEXT("该词条已锁定，请先解锁"));
	}
	const float Common = Core->Tuning.AffixCommonChance;
	const float Rare = Core->Tuning.AffixRareChance;
	const float Roll = Rng.FRand();
	const int32 Rarity = Roll < Common ? 0 : (Roll < Common + Rare ? 1 : 2);
	Arr[Slot].Rarity = Rarity;
	Arr[Slot].StatPct = GetAffixStatPct(Rarity);
	// 重塑一条时，另一条自动锁定（可锁定另一条）
	for (int32 i = 0; i < Arr.Num(); ++i)
	{
		if (i != Slot)
		{
			Arr[i].bLocked = true;
		}
	}
	return true;
}

bool FRougeRun::ToggleAffixLock(EWeaponTarget Weapon, int32 Slot, FString* OutError)
{
	auto Fail = [OutError](const FString& Msg)
	{
		if (OutError) { *OutError = Msg; }
		return false;
	};
	if (Weapon != EWeaponTarget::Pistol && Weapon != EWeaponTarget::Knife)
	{
		return Fail(TEXT("武器不合法"));
	}
	TArray<FRougeAffix>& Arr = Weapon == EWeaponTarget::Knife ? KnifeAffixes : PistolAffixes;
	if (!Arr.IsValidIndex(Slot))
	{
		return Fail(TEXT("词条槽下标越界"));
	}
	Arr[Slot].bLocked = !Arr[Slot].bLocked;
	return true;
}

int32 FRougeRun::GetPistolDamage() const
{
	if (!Core)
	{
		return 1;
	}
	float Mult = 1.f
		+ Core->Tuning.StatBoostPistolDamagePct * StatBoostCount
		+ Core->Tuning.WeaponModPistolDamagePct * GetWeaponModLevel(EWeaponTarget::Pistol);
	for (const FRougeAffix& A : PistolAffixes)
	{
		Mult += A.StatPct;
	}
	return FMath::Max(1, FMath::RoundToInt(Core->Tuning.PistolDamage * Mult));
}

int32 FRougeRun::GetKnifeDamage() const
{
	if (!Core)
	{
		return 1;
	}
	float Mult = 1.f + Core->Tuning.WeaponModKnifeDamagePct * GetWeaponModLevel(EWeaponTarget::Knife);
	for (const FRougeAffix& A : KnifeAffixes)
	{
		Mult += A.StatPct;
	}
	// M5.5 ARCH_01 剑豪体魄：按等级提高小刀伤害
	switch (GetSkillLevel(FName(TEXT("WS_BODY"))))
	{
	case 1: Mult += Core->Tuning.WindBodyKnifePct1; break;
	case 2: Mult += Core->Tuning.WindBodyKnifePct2; break;
	case 3: Mult += Core->Tuning.WindBodyKnifePct3; break;
	default: break;
	}
	return FMath::Max(1, FMath::RoundToInt(Core->Tuning.KnifeDamage * Mult));
}

int32 FRougeRun::GetPassiveCapHard() const
{
	if (!Core)
	{
		return PassiveCap;
	}
	return Core->Growth.LibraryCapHard;
}

int32 FRougeRun::GetPlayerMaxHP() const
{
	if (!Core)
	{
		return 100;
	}
	// M5.5 ARCH_01 剑豪体魄：按等级提高生命上限
	float Mult = 1.f;
	switch (GetSkillLevel(FName(TEXT("WS_BODY"))))
	{
	case 1: Mult += Core->Tuning.WindBodyMaxHpPct1; break;
	case 2: Mult += Core->Tuning.WindBodyMaxHpPct2; break;
	case 3: Mult += Core->Tuning.WindBodyMaxHpPct3; break;
	default: break;
	}
	return FMath::Max(1, FMath::RoundToInt(Core->Tuning.PlayerMaxHP * Mult));
}

void FRougeRun::TakePlayerDamage(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	PlayerHP = FMath::Max(0, PlayerHP - Amount);
}

bool FRougeRun::IsPlayerDead() const
{
	return PlayerHP <= 0;
}

// =====================================================================
// FRougeRun：楼层与波次
// =====================================================================

FName FRougeRun::GetFloorId() const
{
	return Core ? Core->GetFloorIdByIndex(FloorIndex) : NAME_None;
}

const FFloorRow* FRougeRun::GetFloorRow() const
{
	return Core ? Core->FindFloor(GetFloorId()) : nullptr;
}

int32 FRougeRun::GetWaveCount() const
{
	const FFloorRow* Row = GetFloorRow();
	return Row ? Row->WaveCount : 0;
}

const FWaveRow* FRougeRun::FindWaveRow(int32 InWaveIndex) const
{
	return Core ? Core->FindWave(GetFloorId(), InWaveIndex) : nullptr;
}

const FWaveRow* FRougeRun::GetWaveRow() const
{
	return FindWaveRow(WaveIndex);
}

bool FRougeRun::AscendFloor(FString* OutError)
{
	if (!Core)
	{
		if (OutError) { *OutError = TEXT("配置未加载"); }
		return false;
	}
	if (!Core->FloorOrder.IsValidIndex(FloorIndex + 1))
	{
		if (OutError) { *OutError = TEXT("已经是最后一层（后续楼层 M6 接入）"); }
		return false;
	}
	++FloorIndex;
	WaveIndex = 1;
	bAscendConfirmPending = false;
	// 新层：商店货架与锁定作废
	ShopStock.Reset();
	LockedShopItem = NAME_None;
	PendingAffixWeapon = EWeaponTarget::None;
	return true;
}

bool FRougeRun::JumpToFloorIndex(int32 InFloorIndex, FString* OutError)
{
	if (!Core || !Core->FloorOrder.IsValidIndex(InFloorIndex))
	{
		if (OutError) { *OutError = TEXT("楼层下标非法"); }
		return false;
	}
	FloorIndex = InFloorIndex;
	WaveIndex = 1;
	bAscendConfirmPending = false;
	ShopStock.Reset();
	LockedShopItem = NAME_None;
	return true;
}

// =====================================================================
// FRougeRun：商店
// =====================================================================

bool FRougeRun::IsCategoryEnabledInM2(EShopCategory Category)
{
	// M2 阶段性口径（保留供回归测试断言用）
	return Category == EShopCategory::RefreshTicket || Category == EShopCategory::StatBoost;
}

bool FRougeRun::IsCategoryEnabled(EShopCategory Category)
{
	// M3 起商店全品类生效
	return Category == EShopCategory::RiskMitigation
		|| Category == EShopCategory::RefreshTicket
		|| Category == EShopCategory::PassiveSlot
		|| Category == EShopCategory::AffixReroll
		|| Category == EShopCategory::StatBoost
		|| Category == EShopCategory::RefreshBoost
		|| Category == EShopCategory::Revive;
}

bool FRougeRun::HasWeaponForShopItem(FName ItemId) const
{
	if (!Core)
	{
		return false;
	}
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	if (!Row)
	{
		return false;
	}
	if (!Row->RequiresWeaponEquipped)
	{
		return true;
	}
	// 商品表没有「需求哪把武器」列，按 RowName 关键字映射到武器后校验是否已装备（见 M3 报告待确认）
	return IsWeaponEquipped(GetWeaponForShopItem(ItemId));
}

bool FRougeRun::CanItemAppearInStock(FName ItemId) const
{
	if (!Core || !Core->ShopItems.Contains(ItemId))
	{
		return false;
	}
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	if (!Row || !IsCategoryEnabled(Row->Category))
	{
		return false;
	}
	if (!HasWeaponForShopItem(ItemId))
	{
		return false;
	}
	if (IsItemSoldOut(ItemId))
	{
		return false;
	}
	if (Row->Category == EShopCategory::Revive && (!bRevivesEnabled || RevivesRemaining >= MaxRevives))
	{
		return false;
	}
	// 缓解品只在风险线激活后上架（购买后才有可降的风险值）
	if (Row->Category == EShopCategory::RiskMitigation && !IsRiskLineActive())
	{
		return false;
	}
	// 被动槽扩展达到容量硬上限后不再上架
	if (Row->Category == EShopCategory::PassiveSlot && LibraryCap >= GetPassiveCapHard())
	{
		return false;
	}
	return true;
}

int32 FRougeRun::GetItemPrice(FName ItemId) const
{
	if (!Core)
	{
		return 0;
	}
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	if (!Row)
	{
		return 0;
	}
	return Row->Price + Row->PriceGrowthPerPurchase * (GetItemPurchaseCount(ItemId) + (Row->Category == EShopCategory::RiskMitigation ? FloorIndex : 0));
}

int32 FRougeRun::GetItemPurchaseCount(FName ItemId) const
{
	const int32* Count = ShopPurchases.Find(ItemId);
	return Count ? *Count : 0;
}

int32 FRougeRun::GetItemPurchaseLimit(FName ItemId) const
{
	if (!Core)
	{
		return 0;
	}
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	return Row ? Row->MaxPurchasesPerRun : 0;
}

bool FRougeRun::IsItemSoldOut(FName ItemId) const
{
	const int32 Limit = GetItemPurchaseLimit(ItemId);
	return Limit > 0 && GetItemPurchaseCount(ItemId) >= Limit;
}

bool FRougeRun::CanBuyItem(FName ItemId, FString* OutReason) const
{
	auto Fail = [OutReason](const FString& Msg)
	{
		if (OutReason) { *OutReason = Msg; }
		return false;
	};
	if (!Core)
	{
		return Fail(TEXT("配置未加载"));
	}
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	if (!Row)
	{
		return Fail(TEXT("商品不存在"));
	}
	if (!ShopStock.Contains(ItemId))
	{
		return Fail(TEXT("不在当前货架"));
	}
	if (!IsCategoryEnabled(Row->Category))
	{
		return Fail(TEXT("该类别未开放"));
	}
	if (!HasWeaponForShopItem(ItemId))
	{
		return Fail(TEXT("未装备对应武器"));
	}
	if (IsItemSoldOut(ItemId))
	{
		return Fail(TEXT("已达限购次数"));
	}
	if (Row->Category == EShopCategory::RiskMitigation && !IsRiskLineActive())
	{
		return Fail(TEXT("当前没有激活的致命风险线"));
	}
	if (Row->Category == EShopCategory::PassiveSlot && LibraryCap >= GetPassiveCapHard())
	{
		return Fail(TEXT("被动容量已达硬上限"));
	}
	if (Row->Category == EShopCategory::Revive && (!bRevivesEnabled || RevivesRemaining >= MaxRevives))
	{
		return Fail(TEXT("重生机会已满或本关不可补购"));
	}
	const int32 Price = GetItemPrice(ItemId);
	if (Gold < Price)
	{
		return Fail(FString::Printf(TEXT("金币不足（还差 %d）"), Price - Gold));
	}
	return true;
}

void FRougeRun::OpenShop()
{
	ShopStock.Reset();
	bAscendConfirmPending = false;
	if (!Core)
	{
		return;
	}
	// 锁定商品下次进店保留（若已售罄或不再满足上架条件则自动解除）
	if (!LockedShopItem.IsNone())
	{
		if (CanItemAppearInStock(LockedShopItem))
		{
			ShopStock.Add(LockedShopItem);
		}
		else
		{
			LockedShopItem = NAME_None;
		}
	}

	// 风险线激活时，MitigationShopItemId 对应的缓解品稳定上架（不依赖随机权重）
	if (const FRiskLineRow* Line = GetActiveRiskLine())
	{
		const FName MitigationId = Line->MitigationShopItemId;
		if (!MitigationId.IsNone() && CanItemAppearInStock(MitigationId) && !ShopStock.Contains(MitigationId))
		{
			ShopStock.Add(MitigationId);
		}
	}

	// An empty revive balance should never require rerolling the shop.
	for (const FName& Id : Core->ShopItemOrder)
	{
		if (Core->ShopItems.FindChecked(Id).Category == EShopCategory::Revive
			&& !ShopStock.Contains(Id) && CanItemAppearInStock(Id))
		{
			ShopStock.Add(Id);
			break;
		}
	}

	// 其余候选：按 StockWeight 加权、不放回抽取
	TArray<FName> Pool;
	for (const FName& Id : Core->ShopItemOrder)
	{
		if (CanItemAppearInStock(Id) && !ShopStock.Contains(Id))
		{
			Pool.Add(Id);
		}
	}
	const int32 Target = FMath::Max(0, Core->Tuning.ShopStockCount);
	while (ShopStock.Num() < Target && Pool.Num() > 0)
	{
		float TotalWeight = 0.f;
		for (const FName& Id : Pool)
		{
			const FShopItemRow* Row = Core->ShopItems.Find(Id);
			TotalWeight += Row ? FMath::Max(0.f, Row->StockWeight) : 0.f;
		}
		int32 PickIdx = 0;
		if (TotalWeight > KINDA_SMALL_NUMBER)
		{
			float Roll = Rng.FRand() * TotalWeight;
			PickIdx = Pool.Num() - 1;
			for (int32 i = 0; i < Pool.Num(); ++i)
			{
				const FShopItemRow* Row = Core->ShopItems.Find(Pool[i]);
				Roll -= Row ? FMath::Max(0.f, Row->StockWeight) : 0.f;
				if (Roll <= 0.f)
				{
					PickIdx = i;
					break;
				}
			}
		}
		ShopStock.Add(Pool[PickIdx]);
		Pool.RemoveAt(PickIdx);
	}
}

bool FRougeRun::BuyItem(FName ItemId, FString* OutReason)
{
	if (!CanBuyItem(ItemId, OutReason))
	{
		return false;
	}
	const int32 Price = GetItemPrice(ItemId);
	const FShopItemRow* Row = Core->ShopItems.Find(ItemId);
	if (!SpendGold(Price) || !Row)
	{
		return false;
	}
	ShopPurchases.FindOrAdd(ItemId) += 1;

	// M3 商店全品类生效效果（数值全部来自 8 张正式表 + 灰盒调参表）
	switch (Row->Category)
	{
	case EShopCategory::RiskMitigation:
		// 降低风险值（占位量 RiskMitigationAmount）
		MitigateRisk();
		break;
	case EShopCategory::RefreshTicket:
		// 下一次升级三选一额外 +1 次刷新（可累加）
		PendingBonusRefreshes += 1;
		break;
	case EShopCategory::PassiveSlot:
		// 每局限购 1 次；只加被动容量，不绕过满库替换、不突破硬上限
		LibraryCap = FMath::Min(LibraryCap + Core->Tuning.PassiveSlotIncrement, GetPassiveCapHard());
		PassiveCap = LibraryCap;
		break;
	case EShopCategory::AffixReroll:
		// 进入「选一条词条重塑」子界面（价格递增由 PriceGrowthPerPurchase 生效）
		PendingAffixWeapon = GetWeaponForShopItem(ItemId);
		break;
	case EShopCategory::StatBoost:
		// 占位：+StatBoostPistolDamagePct 手枪伤害（加算，见 GetPistolDamage）
		StatBoostCount += 1;
		break;
	case EShopCategory::RefreshBoost:
		// 下一次刷新的主导权重相对增幅，只作用一次、用后消耗
		PendingRefreshBoosts += 1;
		break;
	case EShopCategory::Revive:
		++RevivesRemaining;
		break;
	default:
		break;
	}

	// 售罄且被锁定 → 自动解除锁定
	if (IsItemSoldOut(ItemId) && LockedShopItem == ItemId)
	{
		LockedShopItem = NAME_None;
	}
	return true;
}

bool FRougeRun::ToggleShopLock(FName ItemId, FString* OutReason)
{
	auto Fail = [OutReason](const FString& Msg)
	{
		if (OutReason) { *OutReason = Msg; }
		return false;
	};
	if (!Core)
	{
		return Fail(TEXT("配置未加载"));
	}
	if (!ShopStock.Contains(ItemId))
	{
		return Fail(TEXT("不在当前货架"));
	}
	if (IsItemSoldOut(ItemId))
	{
		return Fail(TEXT("商品已售罄，无需锁定"));
	}
	if (LockedShopItem == ItemId)
	{
		LockedShopItem = NAME_None; // 解锁
		return true;
	}
	// 同时只能锁 ShopLockCount（默认 1）件：锁新商品时替换旧锁定
	LockedShopItem = ItemId;
	return true;
}

void FRougeRun::CloseShop()
{
	// 未锁定商品离店作废；锁定的保留在 LockedShopItem 里，下次进店 OpenShop 时保留
	ShopStock.Reset();
	bAscendConfirmPending = false;
	PendingAffixWeapon = EWeaponTarget::None;
}

bool FRougeRun::IsItemLocked(FName ItemId) const
{
	return !ItemId.IsNone() && LockedShopItem == ItemId;
}
