#include "RougeConfigValidator.h"

#include "RougeTypes.h"
#include "Engine/DataTable.h"
#include "UObject/UnrealType.h"

namespace
{
	const TCHAR* RowContext = TEXT("RougeConfigValidator");

	void AddError(TArray<FString>& Errors, const FString& Message)
	{
		Errors.Add(Message);
	}

	bool IsNearlyOne(float Value)
	{
		return FMath::Abs(Value - 1.0f) <= 0.001f;
	}

	void CollectRows(const UDataTable* Table, TArray<FName>& OutNames)
	{
		OutNames.Reset();
		if (Table)
		{
			OutNames = Table->GetRowNames();
		}
	}
}

bool URougeConfigValidator::ValidateAll(
	const UDataTable* ArchetypeTable,
	const UDataTable* SkillTable,
	const UDataTable* GrowthTable,
	const UDataTable* StateWeightTable,
	const UDataTable* FloorTable,
	const UDataTable* WaveTable,
	const UDataTable* RiskTable,
	const UDataTable* ShopTable,
	TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	TArray<FString> LocalErrors;
	ValidateSkillDraft(ArchetypeTable, SkillTable, LocalErrors);
	OutErrors.Append(LocalErrors);

	ValidateGrowth(GrowthTable, StateWeightTable, LocalErrors);
	OutErrors.Append(LocalErrors);

	ValidateFloors(FloorTable, WaveTable, LocalErrors);
	OutErrors.Append(LocalErrors);

	ValidateRiskLines(RiskTable, ArchetypeTable, ShopTable, LocalErrors);
	OutErrors.Append(LocalErrors);

	return OutErrors.Num() == 0;
}

bool URougeConfigValidator::ValidateSkillDraft(const UDataTable* ArchetypeTable, const UDataTable* SkillTable, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!ArchetypeTable || !SkillTable)
	{
		AddError(OutErrors, TEXT("流派表或技能表为空"));
		return false;
	}

	TSet<FName> GenericArchetypes;
	TSet<FName> NonGenericArchetypes;
	TArray<FName> ArchetypeNames;
	CollectRows(ArchetypeTable, ArchetypeNames);

	for (const FName& ArchetypeName : ArchetypeNames)
	{
		const FArchetypeRow* Row = ArchetypeTable->FindRow<FArchetypeRow>(ArchetypeName, RowContext);
		if (!Row)
		{
			continue;
		}
		(Row->IsGeneric ? GenericArchetypes : NonGenericArchetypes).Add(ArchetypeName);
	}

	if (NonGenericArchetypes.Num() != 6)
	{
		AddError(OutErrors, FString::Printf(TEXT("非通用流派数量必须是 6，当前 %d"), NonGenericArchetypes.Num()));
	}

	TMap<FName, int32> StarterCountByArchetype;
	TArray<FName> SkillNames;
	CollectRows(SkillTable, SkillNames);

	for (const FName& SkillName : SkillNames)
	{
		const FSkillRow* Row = SkillTable->FindRow<FSkillRow>(SkillName, RowContext);
		if (!Row)
		{
			AddError(OutErrors, FString::Printf(TEXT("技能 %s 无法按 FSkillRow 解析"), *SkillName.ToString()));
			continue;
		}

		if (!NonGenericArchetypes.Contains(Row->ArchetypeId) && !GenericArchetypes.Contains(Row->ArchetypeId))
		{
			AddError(OutErrors, FString::Printf(TEXT("技能 %s 引用了不存在的流派 %s"), *SkillName.ToString(), *Row->ArchetypeId.ToString()));
		}

		if (Row->MaxLevel < 1 || Row->MaxLevel > 4)
		{
			AddError(OutErrors, FString::Printf(TEXT("技能 %s 的 MaxLevel=%d，必须在 1—4"), *SkillName.ToString(), Row->MaxLevel));
		}

		if (Row->IsStarter)
		{
			if (GenericArchetypes.Contains(Row->ArchetypeId))
			{
				AddError(OutErrors, FString::Printf(TEXT("启动技能 %s 不能属于通用流派"), *SkillName.ToString()));
			}
			if (Row->GrantsLethalRisk)
			{
				AddError(OutErrors, FString::Printf(TEXT("启动技能 %s 不得携带致命风险线"), *SkillName.ToString()));
			}
			if (Row->InNormalPool)
			{
				AddError(OutErrors, FString::Printf(TEXT("启动技能 %s 不得进入普通三选一解锁池"), *SkillName.ToString()));
			}
			StarterCountByArchetype.FindOrAdd(Row->ArchetypeId)++;
		}

		if (Row->IsExternalVersion && Row->GrantsLethalRisk)
		{
			AddError(OutErrors, FString::Printf(TEXT("外援版技能 %s 必须是外援版非致命，不得 GrantsLethalRisk"), *SkillName.ToString()));
		}
	}

	for (const FName& ArchetypeName : NonGenericArchetypes)
	{
		const int32 Count = StarterCountByArchetype.FindRef(ArchetypeName);
		if (Count != 1)
		{
			AddError(OutErrors, FString::Printf(TEXT("流派 %s 的启动技能数量为 %d，必须恰好 1 个"), *ArchetypeName.ToString(), Count));
		}
	}

	int32 StarterTotal = 0;
	for (const TPair<FName, int32>& Pair : StarterCountByArchetype)
	{
		StarterTotal += Pair.Value;
	}
	if (StarterTotal != 6)
	{
		AddError(OutErrors, FString::Printf(TEXT("开局六选一候选数必须是 6，当前 %d"), StarterTotal));
	}

	return OutErrors.Num() == 0;
}

bool URougeConfigValidator::ValidateGrowth(const UDataTable* GrowthTable, const UDataTable* StateWeightTable, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!GrowthTable || !StateWeightTable)
	{
		AddError(OutErrors, TEXT("成长参数表或三态权重表为空"));
		return false;
	}

	const FName GrowthRowName = FName(TEXT("Default"));
	const FGrowthParamsRow* Growth = GrowthTable->FindRow<FGrowthParamsRow>(GrowthRowName, RowContext);
	if (!Growth)
	{
		AddError(OutErrors, TEXT("成长参数表缺少 RowName=Default 的行"));
		return false;
	}

	const float BaseWeightSum = Growth->BaseWeightDominant + Growth->BaseWeightGeneric + Growth->BaseWeightOther;
	if (!IsNearlyOne(BaseWeightSum))
	{
		AddError(OutErrors, FString::Printf(TEXT("基础权重合计必须为 1，当前 %.3f"), BaseWeightSum));
	}
	if (Growth->DominantWeightCap <= 0.f || Growth->DominantWeightCap > 1.f)
	{
		AddError(OutErrors, FString::Printf(TEXT("主导流派封顶必须在 (0,1]，当前 %.3f"), Growth->DominantWeightCap));
	}
	if (Growth->DominantWeightCap < Growth->BaseWeightDominant)
	{
		AddError(OutErrors, TEXT("主导流派封顶不得低于基础主导权重"));
	}
	if (Growth->LibraryCapDefault > Growth->LibraryCapHard || Growth->ActiveCapDefault > Growth->ActiveCapHard)
	{
		AddError(OutErrors, TEXT("默认上限不得超过全局硬上限"));
	}
	if (Growth->PityInterval < 1)
	{
		AddError(OutErrors, TEXT("保底间隔必须 >= 1"));
	}

	int32 StateRowCount = 0;
	int32 FullStateMinUpgrade = -1;
	TSet<int32> CoveredSlots;
	TArray<FName> StateNames;
	CollectRows(StateWeightTable, StateNames);

	for (const FName& StateName : StateNames)
	{
		const FDraftStateWeightRow* Row = StateWeightTable->FindRow<FDraftStateWeightRow>(StateName, RowContext);
		if (!Row)
		{
			AddError(OutErrors, FString::Printf(TEXT("三态行 %s 无法按 FDraftStateWeightRow 解析"), *StateName.ToString()));
			continue;
		}

		++StateRowCount;

		const float Sum = Row->NewUnlockWeight + Row->UpgradeWeight + Row->ReplaceWeight;
		if (!IsNearlyOne(Sum))
		{
			AddError(OutErrors, FString::Printf(TEXT("三态行 %s 权重合计必须为 1，当前 %.3f"), *StateName.ToString(), Sum));
		}
		if (Row->SlotsFreeMin > Row->SlotsFreeMax)
		{
			AddError(OutErrors, FString::Printf(TEXT("三态行 %s 的格子区间上下限颠倒"), *StateName.ToString()));
		}
		if (Row->SlotsFreeMax > 0 && Row->NewUnlockWeight <= 0.f)
		{
			AddError(OutErrors, FString::Printf(TEXT("三态行 %s 仍有空位，但新解锁权重为 0"), *StateName.ToString()));
		}
		if (Row->SlotsFreeMin == 0)
		{
			FullStateMinUpgrade = Row->MinUpgradeOptions;
			if (Row->ReplaceWeight <= 0.f)
			{
				AddError(OutErrors, FString::Printf(TEXT("三态行 %s 为满库态，替换权重必须大于 0"), *StateName.ToString()));
			}
		}
		for (int32 Slot = Row->SlotsFreeMin; Slot <= Row->SlotsFreeMax && Slot <= Growth->LibraryCapHard; ++Slot)
		{
			CoveredSlots.Add(Slot);
		}
	}

	if (StateRowCount != 3)
	{
		AddError(OutErrors, FString::Printf(TEXT("满库三态必须恰好 3 行，当前 %d"), StateRowCount));
	}
	if (FullStateMinUpgrade < 1)
	{
		AddError(OutErrors, TEXT("满库态至少要有 1 个升级选项"));
	}
	for (int32 Slot = 0; Slot <= Growth->LibraryCapHard; ++Slot)
	{
		if (!CoveredSlots.Contains(Slot))
		{
			AddError(OutErrors, FString::Printf(TEXT("剩余空格 %d 没有被任何三态行覆盖"), Slot));
		}
	}

	return OutErrors.Num() == 0;
}

bool URougeConfigValidator::ValidateFloors(const UDataTable* FloorTable, const UDataTable* WaveTable, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!FloorTable || !WaveTable)
	{
		AddError(OutErrors, TEXT("楼层表或波次表为空"));
		return false;
	}

	TArray<FName> FloorNames;
	CollectRows(FloorTable, FloorNames);
	if (FloorNames.Num() != 5)
	{
		AddError(OutErrors, FString::Printf(TEXT("楼层数必须是 5，当前 %d"), FloorNames.Num()));
	}

	TMap<FName, int32> WaveCountByFloor;
	int32 BossFloorCount = 0;

	for (const FName& FloorName : FloorNames)
	{
		const FFloorRow* Row = FloorTable->FindRow<FFloorRow>(FloorName, RowContext);
		if (!Row)
		{
			AddError(OutErrors, FString::Printf(TEXT("楼层 %s 无法按 FFloorRow 解析"), *FloorName.ToString()));
			continue;
		}

		if (Row->IsBossFloor)
		{
			++BossFloorCount;
			if (Row->WaveCount != 1)
			{
				AddError(OutErrors, FString::Printf(TEXT("Boss 层 %s 的波数应为 1，当前 %d"), *FloorName.ToString(), Row->WaveCount));
			}
			if (!Row->HasPreEvacuationShop || !Row->HasEvacuationPoint)
			{
				AddError(OutErrors, FString::Printf(TEXT("Boss 层 %s 必须开启撤离前商店与楼顶撤离点"), *FloorName.ToString()));
			}
		}
		else if (Row->WaveCount != 3)
		{
			AddError(OutErrors, FString::Printf(TEXT("普通层 %s 的波数必须是 3，当前 %d"), *FloorName.ToString(), Row->WaveCount));
		}

		if (!Row->HasShopAfterWaves && !Row->HasPreEvacuationShop)
		{
			AddError(OutErrors, FString::Printf(TEXT("楼层 %s 没有配置任何商店"), *FloorName.ToString()));
		}
	}

	if (BossFloorCount != 1)
	{
		AddError(OutErrors, FString::Printf(TEXT("必须恰好有 1 个 Boss 层，当前 %d"), BossFloorCount));
	}

	TArray<FName> WaveNames;
	CollectRows(WaveTable, WaveNames);
	TSet<int32> SeenWaveIndex;

	for (const FName& WaveName : WaveNames)
	{
		const FWaveRow* Row = WaveTable->FindRow<FWaveRow>(WaveName, RowContext);
		if (!Row)
		{
			AddError(OutErrors, FString::Printf(TEXT("波次 %s 无法按 FWaveRow 解析"), *WaveName.ToString()));
			continue;
		}

		if (!FloorNames.Contains(Row->FloorId))
		{
			AddError(OutErrors, FString::Printf(TEXT("波次 %s 引用了不存在的楼层 %s"), *WaveName.ToString(), *Row->FloorId.ToString()));
			continue;
		}
		if (Row->EnemyCount <= 0)
		{
			AddError(OutErrors, FString::Printf(TEXT("波次 %s 的敌人数量必须大于 0"), *WaveName.ToString()));
		}
		WaveCountByFloor.FindOrAdd(Row->FloorId)++;
	}

	for (const FName& FloorName : FloorNames)
	{
		const FFloorRow* Row = FloorTable->FindRow<FFloorRow>(FloorName, RowContext);
		if (!Row)
		{
			continue;
		}
		const int32 ActualWaves = WaveCountByFloor.FindRef(FloorName);
		if (ActualWaves != Row->WaveCount)
		{
			AddError(OutErrors, FString::Printf(TEXT("楼层 %s 配置波数 %d，波次表实际 %d 条"), *FloorName.ToString(), Row->WaveCount, ActualWaves));
		}

		SeenWaveIndex.Reset();
		for (const FName& WaveName : WaveNames)
		{
			const FWaveRow* WaveRow = WaveTable->FindRow<FWaveRow>(WaveName, RowContext);
			if (!WaveRow || WaveRow->FloorId != FloorName)
			{
				continue;
			}
			if (SeenWaveIndex.Contains(WaveRow->WaveIndex))
			{
				AddError(OutErrors, FString::Printf(TEXT("楼层 %s 的 WaveIndex=%d 重复"), *FloorName.ToString(), WaveRow->WaveIndex));
			}
			else
			{
				SeenWaveIndex.Add(WaveRow->WaveIndex);
			}
			if (WaveRow->WaveIndex < 1 || WaveRow->WaveIndex > Row->WaveCount)
			{
				AddError(OutErrors, FString::Printf(TEXT("波次 %s 的 WaveIndex=%d 超出 1—%d"), *WaveName.ToString(), WaveRow->WaveIndex, Row->WaveCount));
			}
		}
	}

	return OutErrors.Num() == 0;
}

bool URougeConfigValidator::ValidateRiskLines(const UDataTable* RiskTable, const UDataTable* ArchetypeTable, const UDataTable* ShopTable, TArray<FString>& OutErrors)
{
	OutErrors.Reset();

	if (!RiskTable || !ArchetypeTable || !ShopTable)
	{
		AddError(OutErrors, TEXT("风险线表、流派表或商店表为空"));
		return false;
	}

	TArray<FName> RiskNames;
	CollectRows(RiskTable, RiskNames);

	for (const FName& RiskName : RiskNames)
	{
		const FRiskLineRow* Row = RiskTable->FindRow<FRiskLineRow>(RiskName, RowContext);
		if (!Row)
		{
			AddError(OutErrors, FString::Printf(TEXT("风险线 %s 无法按 FRiskLineRow 解析"), *RiskName.ToString()));
			continue;
		}

		if (!ArchetypeTable->FindRow<FArchetypeRow>(Row->ArchetypeId, RowContext))
		{
			AddError(OutErrors, FString::Printf(TEXT("风险线 %s 引用了不存在的流派 %s"), *RiskName.ToString(), *Row->ArchetypeId.ToString()));
		}
		if (!(Row->WarningThreshold > 0.f && Row->WarningThreshold < Row->FatalThreshold && Row->MaxValue >= Row->FatalThreshold))
		{
			AddError(OutErrors, FString::Printf(TEXT("风险线 %s 的阈值关系应为 0 < 警告阈值 < 致命阈值 <= 上限"), *RiskName.ToString()));
		}

		const FShopItemRow* Mitigation = ShopTable->FindRow<FShopItemRow>(Row->MitigationShopItemId, RowContext);
		if (!Mitigation)
		{
			AddError(OutErrors, FString::Printf(TEXT("风险线 %s 的缓解品 %s 不在商店表中"), *RiskName.ToString(), *Row->MitigationShopItemId.ToString()));
		}
		else if (Mitigation->Category != EShopCategory::RiskMitigation)
		{
			AddError(OutErrors, FString::Printf(TEXT("风险线 %s 的缓解品 %s 类别不是 RiskMitigation"), *RiskName.ToString(), *Row->MitigationShopItemId.ToString()));
		}
	}

	return OutErrors.Num() == 0;
}

bool URougeConfigValidator::ValidateGreyboxTuning(const UDataTable* TuningTable, TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	if (!TuningTable)
	{
		AddError(OutErrors, TEXT("灰盒调参表为空"));
		return false;
	}
	TArray<FName> Names;
	CollectRows(TuningTable, Names);
	if (Names.Num() != 1 || !Names.Contains(FName(TEXT("Default"))))
	{
		AddError(OutErrors, TEXT("灰盒调参表必须恰好 1 行且 RowName=Default"));
		return false;
	}

	const FGreyboxTuningRow* Row = TuningTable->FindRow<FGreyboxTuningRow>(FName(TEXT("Default")), RowContext);
	if (!Row)
	{
		AddError(OutErrors, TEXT("灰盒调参表 Default 行无法按 FGreyboxTuningRow 解析"));
		return false;
	}

	auto CheckPositive = [&OutErrors](float Value, const TCHAR* Field)
	{
		if (Value <= 0.f)
		{
			AddError(OutErrors, FString::Printf(TEXT("灰盒调参表 %s=%.4f，必须大于 0"), Field, Value));
		}
	};
	auto CheckPositiveInt = [&OutErrors](int32 Value, const TCHAR* Field)
	{
		if (Value < 1)
		{
			AddError(OutErrors, FString::Printf(TEXT("灰盒调参表 %s=%d，必须 >= 1"), Field, Value));
		}
	};

	// 与离线校验的 positive_float 列表一致的 M3 新增字段
	CheckPositive(Row->RiskGainPerSecond, TEXT("RiskGainPerSecond"));
	CheckPositive(Row->RiskGainOnAcquire, TEXT("RiskGainOnAcquire"));
	CheckPositive(Row->RiskMitigationAmount, TEXT("RiskMitigationAmount"));
	CheckPositive(Row->AffixCommonStatPct, TEXT("AffixCommonStatPct"));
	CheckPositive(Row->AffixRareStatPct, TEXT("AffixRareStatPct"));
	CheckPositive(Row->AffixEpicStatPct, TEXT("AffixEpicStatPct"));
	CheckPositive(Row->WeaponModPistolDamagePct, TEXT("WeaponModPistolDamagePct"));
	CheckPositive(Row->WeaponModKnifeDamagePct, TEXT("WeaponModKnifeDamagePct"));
	CheckPositive(Row->KnifeDamage, TEXT("KnifeDamage"));
	CheckPositiveInt(Row->MagazineSize, TEXT("MagazineSize"));
	CheckPositive(Row->ReloadTime, TEXT("ReloadTime"));
	CheckPositive(Row->PistolSpread, TEXT("PistolSpread"));
	CheckPositive(Row->PistolKick, TEXT("PistolKick"));
	CheckPositive(Row->SwapTime, TEXT("SwapTime"));
	CheckPositive(Row->KnifeRange, TEXT("KnifeRange"));
	CheckPositive(Row->KnifeHalfAngle, TEXT("KnifeHalfAngle"));
	CheckPositive(Row->KnifeWindup, TEXT("KnifeWindup"));
	CheckPositive(Row->KnifeRecovery, TEXT("KnifeRecovery"));
	CheckPositive(Row->AttackWindup, TEXT("AttackWindup"));
	CheckPositive(Row->HitStun, TEXT("HitStun"));
	CheckPositive(Row->DeathTime, TEXT("DeathTime"));
	CheckPositive(Row->EliteHealthScale, TEXT("EliteHealthScale"));
	CheckPositive(Row->EliteDamageScale, TEXT("EliteDamageScale"));
	CheckPositive(Row->FeedbackTime, TEXT("FeedbackTime"));
	CheckPositiveInt(Row->SpawnRetryLimit, TEXT("SpawnRetryLimit"));
	CheckPositive(Row->MoveAcceleration, TEXT("MoveAcceleration"));
	CheckPositive(Row->MoveBrake, TEXT("MoveBrake"));
	CheckPositive(Row->StrideLength, TEXT("StrideLength"));
	CheckPositive(Row->FlashSeconds, TEXT("FlashSeconds"));
	CheckPositive(Row->ImpactPush, TEXT("ImpactPush"));
	CheckPositive(Row->EnemySpacing, TEXT("EnemySpacing"));
	CheckPositive(Row->ChipLifetime, TEXT("ChipLifetime"));
	CheckPositive(Row->MarkLifetime, TEXT("MarkLifetime"));
	CheckPositiveInt(Row->MaxChips, TEXT("MaxChips"));
	CheckPositiveInt(Row->MaxMarks, TEXT("MaxMarks"));
	CheckPositive(Row->JumpGravityScale, TEXT("JumpGravityScale"));
	CheckPositive(Row->LandingDuration, TEXT("LandingDuration"));
	CheckPositive(Row->GroundGrip, TEXT("GroundGrip"));
	CheckPositive(Row->EnemyRepathTime, TEXT("EnemyRepathTime"));
	if (Row->JumpAirControl < 0 || Row->JumpAirControl > 1 || Row->LandingDip < 0)
	{
		AddError(OutErrors, TEXT("空中控制须在 0 到 1，落地缓冲幅度不可为负"));
	}
	if (Row->WalkBob < 0 || Row->CameraKick < 0 || Row->CombatVolume < 0 || Row->CombatVolume > 1 ||
		Row->MaxChips > 512 || Row->MaxMarks > 256)
	{
		AddError(OutErrors, TEXT("起伏和后坐不能为负，音量须在0到1，碎块和弹孔上限分别为512和256"));
	}
	if (Row->PistolSpread >= 90.f || Row->KnifeHalfAngle > 90.f || Row->EliteHealthScale <= 1.f || Row->EliteDamageScale <= 1.f)
	{
		AddError(OutErrors, TEXT("手枪散布须小于90度，刀半角至多90度，精英倍率须大于1"));
	}

	CheckPositiveInt(Row->PassiveCapDefault, TEXT("PassiveCapDefault"));
	CheckPositiveInt(Row->PassiveCapHard, TEXT("PassiveCapHard"));
	CheckPositiveInt(Row->PassiveSlotIncrement, TEXT("PassiveSlotIncrement"));
	CheckPositiveInt(Row->AffixSlotsPerWeapon, TEXT("AffixSlotsPerWeapon"));
	CheckPositiveInt(Row->ShopStockCount, TEXT("ShopStockCount"));
	CheckPositiveInt(Row->ShopLockCount, TEXT("ShopLockCount"));

	if (Row->PassiveCapDefault > Row->PassiveCapHard)
	{
		AddError(OutErrors, TEXT("灰盒调参表 PassiveCapDefault 不得超过 PassiveCapHard"));
	}
	if (Row->AffixSlotsPerWeapon < 2)
	{
		AddError(OutErrors, TEXT("每把初始武器至少要有 2 条词条，才能「锁定另一条」"));
	}
	const float ChanceSum = Row->AffixCommonChance + Row->AffixRareChance + Row->AffixEpicChance;
	if (Row->AffixCommonChance < 0.f || Row->AffixRareChance < 0.f || Row->AffixEpicChance < 0.f)
	{
		AddError(OutErrors, TEXT("词条概率不能为负"));
	}
	if (!IsNearlyOne(ChanceSum))
	{
		AddError(OutErrors, FString::Printf(TEXT("普通/稀有/史诗词条概率合计必须为 1，当前 %.3f"), ChanceSum));
	}

	// M5.5 ARCH_01/ARCH_02：Wind* 与 Thunder* 调参列必须为正（浮点）/ >= 1（整数）
	for (TFieldIterator<FFloatProperty> It(FGreyboxTuningRow::StaticStruct()); It; ++It)
	{
		const FString Name = It->GetName();
		if (Name.StartsWith(TEXT("Wind")) || Name.StartsWith(TEXT("Thunder")))
		{
			CheckPositive(It->GetPropertyValue_InContainer(Row), *Name);
		}
	}
	for (TFieldIterator<FIntProperty> It(FGreyboxTuningRow::StaticStruct()); It; ++It)
	{
		const FString Name = It->GetName();
		if (Name.StartsWith(TEXT("Wind")) || Name.StartsWith(TEXT("Thunder")))
		{
			CheckPositiveInt(It->GetPropertyValue_InContainer(Row), *Name);
		}
	}
	return OutErrors.Num() == 0;
}
