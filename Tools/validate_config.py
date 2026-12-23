#!/usr/bin/env python3
"""本地校验 Config/Data 下的配置表，规则与 C++ URougeConfigValidator 保持一致。

用法: python3 Tools/validate_config.py [--data-dir Config/Data]
退出码: 0 通过, 1 存在错误
"""

import argparse
import csv
import sys
from pathlib import Path

EXPECTED_COLUMNS = {
    "DT_Archetype.csv": ["RowName", "DisplayName", "IsGeneric", "SortOrder"],
    "DT_Skill.csv": [
        "RowName", "DisplayName", "ArchetypeId", "SkillType", "MaxLevel",
        "IsStarter", "InNormalPool", "GrantsLethalRisk", "IsExternalVersion",
        "WeaponTarget", "Description",
        "RequiredAnySkills", "RequiredRiskArchetype", "ExclusiveGroup", "PityEligible",
    ],
    "DT_GrowthParams.csv": [
        "RowName", "LibraryCapDefault", "ActiveCapDefault", "LibraryCapHard",
        "ActiveCapHard", "BaseWeightDominant", "BaseWeightGeneric",
        "BaseWeightOther", "DominantWeightCap", "PityInterval",
        "FreeRefreshCount", "RefreshDominantBonus",
    ],
    "DT_DraftStateWeights.csv": [
        "RowName", "SlotsFreeMin", "SlotsFreeMax", "NewUnlockWeight",
        "UpgradeWeight", "ReplaceWeight", "MinUpgradeOptions",
    ],
    "DT_Floor.csv": [
        "RowName", "DisplayName", "WaveCount", "IsBossFloor",
        "HasShopAfterWaves", "HasPreEvacuationShop", "HasEvacuationPoint",
        "EnemyPoolId", "LightingTheme", "RiskCurveId", "GoldBase", "ShopPoolId",
    ],
    "DT_Wave.csv": [
        "RowName", "FloorId", "WaveIndex", "EnemyCount", "EliteCount",
        "EliteChance", "SpawnGroup", "GoldDropChance",
    ],
    "DT_ShopItem.csv": [
        "RowName", "DisplayName", "Category", "Price",
        "PriceGrowthPerPurchase", "MaxPurchasesPerRun", "StockWeight",
        "RequiresWeaponEquipped",
    ],
    "DT_RiskLine.csv": [
        "RowName", "DisplayName", "ArchetypeId", "MaxValue",
        "WarningThreshold", "FatalThreshold", "MitigationShopItemId",
    ],
    "DT_GreyboxTuning.csv": [
        "RowName", "MainAreaSizeX", "MainAreaSizeY", "WallHeight", "WallThickness",
        "PrepZoneSize", "ShopZoneSize", "ShopDoorWidth", "EntryDoorWidth",
        "CoverLowHeight", "CoverHighHeight", "MinMainAisleWidth",
        "StairStepCount", "StairStepRise", "StairStepRun", "StairWidth",
        "PlayerWalkSpeed", "PlayerJumpZVelocity", "MouseSensitivity", "HintDuration",
        "PlayerMaxHP", "PistolDamage", "PistolFireInterval", "PistolRange",
        "StatBoostPistolDamagePct", "XpPerKill", "XpLevelBase", "XpLevelGrowth",
        "EnemyMaxHP", "EnemyMoveSpeed", "EnemyContactDamage", "EnemyAttackInterval",
        "EnemyAttackRange", "EnemySpawnInterval", "EnemyCapsuleRadius",
        "EnemyCapsuleHalfHeight", "EnemySpawnScatter", "EnemyGoldDropAmount",
        "WaveIntermission", "ShopStockCount", "ShopLockCount",
        # M3 新增占位玩法数值
        "PassiveCapDefault", "PassiveCapHard", "PassiveSlotIncrement",
        "RiskGainPerSecond", "RiskGainOnAcquire", "RiskMitigationAmount",
        "AffixSlotsPerWeapon", "AffixCommonChance", "AffixRareChance",
        "AffixEpicChance", "AffixCommonStatPct", "AffixRareStatPct",
        "AffixEpicStatPct", "WeaponModPistolDamagePct", "WeaponModKnifeDamagePct",
        "KnifeDamage",
        "MagazineSize", "ReloadTime", "PistolSpread", "PistolKick",
        "SwapTime", "KnifeRange", "KnifeHalfAngle", "KnifeWindup",
        "KnifeRecovery", "AttackWindup", "HitStun", "DeathTime",
        "EliteHealthScale", "EliteDamageScale", "FeedbackTime", "SpawnRetryLimit",
        "MoveAcceleration", "MoveBrake", "WalkBob", "StrideLength",
        "CameraKick", "FlashSeconds", "ImpactPush", "EnemySpacing",
        "ChipLifetime", "MarkLifetime", "MaxChips", "MaxMarks",
        "CombatVolume", "JumpGravityScale", "JumpAirControl", "LandingDip",
        "LandingDuration", "GroundGrip", "EnemyRepathTime",
        "FoundryMarkDuration", "FoundryMarkDurationUpgraded", "FoundryStarterCooldown", "FoundryPulseCooldown", "FoundryCoolCooldown", "FoundryBurstRadius", "FoundryBurstDamage", "FoundryStarterBonus", "FoundryHeatPerBurst", "FoundryManualCooling", "FoundryReloadCooling", "FoundryReloadCooldown", "FoundryQuietDelay", "FoundryQuietCoolingRate", "FoundryShopCooling", "FoundryChainRadius", "FoundryChainRadiusUpgraded", "FoundryFurnaceBonusDamage", "FoundryExternalBonusDamage", "FoundryFuseSuppression", "FoundryFuseSuppressionUpgraded", "FoundryPulseStun", "FoundryChainSpeedMultiplier", "FoundryChainCooldown", "FoundryChainSpeedDuration",
    ],
}

# M5.5 ARCH_01 疾风剑豪（Wind*）新增调参列
WIND_FLOAT_COLUMNS = [
    "WindMax", "WindOnKnifeHit", "WindOnKill", "WindDecayDelay", "WindDecayRate", "WindKnifeDamagePer10Pct",
    "WindSlashDamagePct", "WindSlashDamagePctUp", "WindSlashLength", "WindSlashLengthUp", "WindSlashWidth", "WindSlashWidthUp",
    "WindSlashKnockback", "WindSlashCooldown", "WindSlashWindPerHit", "WindSlashWindPerHitUp", "WindSlashWindCap", "WindSlashWindCapUp", "WindSlashKillHeal",
    "WindStepDistance", "WindStepDistanceUp", "WindStepDamagePct", "WindStepDamagePctUp", "WindStepCooldown", "WindStepWindPerEnemy",
    "WindStepWindCap", "WindStepHasteWindow", "WindStepRecoveryCut", "WindStepRefund", "WindStepRefundCap", "WindStepDuration",
    "WindTempestRadius", "WindTempestRadiusUp", "WindTempestDamagePct", "WindTempestDamagePctUp", "WindTempestBonusPer10Pct", "WindTempestCooldown",
    "WindTempestKnockback", "WindTempestKnockbackUp", "WindTempestSecondPct", "WindTempestSecondDelay", "WindTempestStun", "WindTempestSecondThreshold",
    "WindGapDuration", "WindGapDurationUp", "WindGapDamagePerStack", "WindGapDamagePerStackUp", "WindGapWindPerStack", "WindGapWindPerStackUp",
    "WindGapSplashRadius", "WindGapSplashPct", "WindBodyMaxHpPct1", "WindBodyMaxHpPct2", "WindBodyMaxHpPct3", "WindBodyKnifePct1",
    "WindBodyKnifePct2", "WindBodyKnifePct3", "WindBodyKillHeal1", "WindBodyKillHeal2", "WindBodyKillHeal3", "WindBodyKillHastePct",
    "WindBodyKillHasteTime", "WindComboDamagePct", "WindComboWind", "WindComboRecoveryCut", "WindComboSplashRadius", "WindComboSplashPct",
    "WindComboHeal", "WindComboRefund", "WindGuardRadius", "WindGuardPerEnemyPct", "WindGuardCapPct1", "WindGuardCapPct2",
    "WindGuardWindPerProc", "WindGuardWindProcPerSec", "WindRetaliateRadius", "WindRetaliatePct", "WindRetaliateKnockback", "WindRetaliateCooldown",
    "WindSpiritThreshold", "WindSpiritHastePct", "WindSpiritRecoveryCut", "WindSpiritDecayDelay", "WindSpiritGainPct", "WindSpiritKnifePct",
    "WindSpiritAttackSpeedPct", "WindKatanaRange", "WindKatanaHalfAngle",
]
WIND_INT_COLUMNS = [
    "WindComboEvery", "WindGapMaxStacks", "WindReloadDoubleStack",
]
EXPECTED_COLUMNS["DT_GreyboxTuning.csv"] += WIND_FLOAT_COLUMNS + WIND_INT_COLUMNS

# M5.5 ARCH_02 惊雷使（Thunder*）新增调参列
THUNDER_FLOAT_COLUMNS = [
    "ThunderChargeDuration", "ThunderDetonatePerStackPct", "ThunderChainRange", "ThunderChainDecay",
    "ThunderStrikeDamagePct", "ThunderStrikeDamagePctUp", "ThunderStrikeDamagePctMax", "ThunderStrikeRange",
    "ThunderStrikeCooldown", "ThunderStrikeSplashRadius", "ThunderStrikeSplashPct",
    "ThunderStrikeFullSplashRadius", "ThunderStrikeFullSplashPct", "ThunderRingRadius",
    "ThunderRingRadiusUp", "ThunderRingDamagePct", "ThunderRingDamagePctUp", "ThunderRingCooldown",
    "ThunderRingOrbRadius", "ThunderRingOrbPct", "ThunderRingChainRangeUp", "ThunderStormDamagePct",
    "ThunderStormDamagePctUp", "ThunderStormCooldown", "ThunderStormWeakPct", "ThunderStormKillRefund",
    "ThunderStormRefundCap", "ThunderPistolMarkedBonusPct", "ThunderChainDecayUp", "ThunderScatterRadius",
    "ThunderScatterPct1", "ThunderScatterPct2", "ThunderGuardRadius", "ThunderGuardPct1", "ThunderGuardPct2",
    "ThunderGuardCooldown1", "ThunderGuardCooldown2", "ThunderGuardSlow", "ThunderOverloadPerStrike",
    "ThunderOverloadPerRing", "ThunderOverloadPerStormBolt", "ThunderOverloadStormCap",
    "ThunderOverloadPerDetonate", "ThunderOverloadDecayDelay", "ThunderOverloadDecayRate",
    "ThunderOverloadBonusPer20Pct1", "ThunderOverloadBonusPer20Pct2", "ThunderOverloadGainCut",
    "ThunderFatalSelfDamage", "ThunderFatalParalyzeTime", "ThunderFatalAftermath", "ThunderFatalBonusMult",
    "ThunderGroundVent1", "ThunderGroundVent2", "ThunderGroundVent3", "ThunderGroundCooldown",
    "ThunderGroundRadius", "ThunderDrainVent1", "ThunderDrainVent2", "ThunderDrainVent3",
    "ThunderDrainCooldown", "ThunderDrainRadius", "ThunderRodDrop1", "ThunderRodDrop2", "ThunderRodDrop3",
    "ThunderRodPause1", "ThunderRodPause2", "ThunderRodPause3", "ThunderRodTrigger",
    "ThunderRodStormBonusPct", "ThunderExtCooldown", "ThunderExtCooldownUp", "ThunderExtBonusPct",
    "ThunderExtStun", "ThunderShopVent",
]
THUNDER_INT_COLUMNS = [
    "ThunderChargeMax", "ThunderPistolCharge", "ThunderChainCount", "ThunderPistolExtraStack",
    "ThunderPistolReloadFullStack", "ThunderChainExtraLink", "ThunderScatterTargets2",
    "ThunderGroundTargets3", "ThunderDrainTargets3", "ThunderExtExtraBounce",
]
EXPECTED_COLUMNS["DT_GreyboxTuning.csv"] += THUNDER_FLOAT_COLUMNS + THUNDER_INT_COLUMNS

ENUMS = {
    "SkillType": {"Active", "Passive"},
    "WeaponTarget": {"None", "Pistol", "Knife", "Secondary", "Consumable"},
    "Category": {"RiskMitigation", "RefreshTicket", "PassiveSlot", "AffixReroll", "StatBoost", "RefreshBoost", "Revive"},
}

errors = []


def err(message):
    errors.append(message)


def as_bool(value, table, row, column):
    lowered = value.strip().lower()
    if lowered == "true":
        return True
    if lowered == "false":
        return False
    err(f"{table}[{row}].{column} 不是合法的 True/False: {value!r}")
    return False


def as_int(value, table, row, column):
    try:
        return int(value)
    except (TypeError, ValueError):
        err(f"{table}[{row}].{column} 不是整数: {value!r}")
        return 0


def as_float(value, table, row, column):
    try:
        return float(value)
    except (TypeError, ValueError):
        err(f"{table}[{row}].{column} 不是数字: {value!r}")
        return 0.0


def load(path, table):
    with path.open(encoding="utf-8-sig", newline="") as handle:
        reader = csv.DictReader(handle)
        header = reader.fieldnames or []
        expected = EXPECTED_COLUMNS[table]
        if header != expected:
            err(f"{table} 表头与结构体不一致:\n  实际 {header}\n  期望 {expected}")
            return []
        rows = []
        for raw in reader:
            row_name = (raw.get("RowName") or "").strip()
            if not row_name:
                err(f"{table} 存在 RowName 为空的行")
                continue
            rows.append(raw)
        return rows


def check_archetype(rows):
    generic = set()
    non_generic = set()
    for row in rows:
        name = row["RowName"]
        is_generic = as_bool(row["IsGeneric"], "DT_Archetype", name, "IsGeneric")
        as_int(row["SortOrder"], "DT_Archetype", name, "SortOrder")
        if not row["DisplayName"].strip():
            err(f"流派 {name} DisplayName 为空")
        (generic if is_generic else non_generic).add(name)
    if len(non_generic) != 6:
        err(f"非通用流派数量必须是 6，当前 {len(non_generic)}")
    return generic, non_generic


def check_skill(rows, generic, non_generic):
    starters = {}
    skill_ids = {row["RowName"] for row in rows}
    for row in rows:
        name = row["RowName"]
        archetype = row["ArchetypeId"].strip()
        skill_type = row["SkillType"].strip()
        max_level = as_int(row["MaxLevel"], "DT_Skill", name, "MaxLevel")
        is_starter = as_bool(row["IsStarter"], "DT_Skill", name, "IsStarter")
        in_pool = as_bool(row["InNormalPool"], "DT_Skill", name, "InNormalPool")
        lethal = as_bool(row["GrantsLethalRisk"], "DT_Skill", name, "GrantsLethalRisk")
        external = as_bool(row["IsExternalVersion"], "DT_Skill", name, "IsExternalVersion")
        target = row["WeaponTarget"].strip()
        as_bool(row["PityEligible"], "DT_Skill", name, "PityEligible")
        for required in filter(None, row["RequiredAnySkills"].split("|")):
            if required not in skill_ids:
                err(f"技能 {name} 引用了不存在的前置技能 {required}")
        risk = row["RequiredRiskArchetype"].strip()
        if risk and risk != "Other" and risk not in non_generic:
            err(f"技能 {name} 的风险前置流派不存在 {risk}")

        if skill_type not in ENUMS["SkillType"]:
            err(f"技能 {name} SkillType 非法: {skill_type}")
        if target not in ENUMS["WeaponTarget"]:
            err(f"技能 {name} WeaponTarget 非法: {target}")
        if archetype not in generic | non_generic:
            err(f"技能 {name} 引用了不存在的流派 {archetype}")
        if not 1 <= max_level <= 4:
            err(f"技能 {name} MaxLevel={max_level}，必须在 1—4")
        if is_starter:
            if archetype in generic:
                err(f"启动技能 {name} 不能属于通用流派")
            if lethal:
                err(f"启动技能 {name} 不得携带致命风险线")
            if in_pool:
                err(f"启动技能 {name} 不得进入普通三选一解锁池")
            starters[archetype] = starters.get(archetype, 0) + 1
        if external and lethal:
            err(f"外援版技能 {name} 不得 GrantsLethalRisk")
        if lethal and is_starter is False and not in_pool:
            err(f"致命技能 {name} 未进入普通池，将永远无法获得")

    for archetype in sorted(non_generic):
        count = starters.get(archetype, 0)
        if count != 1:
            err(f"流派 {archetype} 的启动技能数量为 {count}，必须恰好 1 个")
    if sum(starters.values()) != 6:
        err(f"开局六选一候选数必须是 6，当前 {sum(starters.values())}")


def check_growth(rows, state_rows):
    default = next((r for r in rows if r["RowName"].strip() == "Default"), None)
    if default is None:
        err("DT_GrowthParams 缺少 RowName=Default 的行")
        return None
    name = "Default"
    library_cap = as_int(default["LibraryCapDefault"], "DT_GrowthParams", name, "LibraryCapDefault")
    active_cap = as_int(default["ActiveCapDefault"], "DT_GrowthParams", name, "ActiveCapDefault")
    library_hard = as_int(default["LibraryCapHard"], "DT_GrowthParams", name, "LibraryCapHard")
    active_hard = as_int(default["ActiveCapHard"], "DT_GrowthParams", name, "ActiveCapHard")
    dominant = as_float(default["BaseWeightDominant"], "DT_GrowthParams", name, "BaseWeightDominant")
    generic_w = as_float(default["BaseWeightGeneric"], "DT_GrowthParams", name, "BaseWeightGeneric")
    other = as_float(default["BaseWeightOther"], "DT_GrowthParams", name, "BaseWeightOther")
    cap = as_float(default["DominantWeightCap"], "DT_GrowthParams", name, "DominantWeightCap")
    pity = as_int(default["PityInterval"], "DT_GrowthParams", name, "PityInterval")
    as_int(default["FreeRefreshCount"], "DT_GrowthParams", name, "FreeRefreshCount")
    as_float(default["RefreshDominantBonus"], "DT_GrowthParams", name, "RefreshDominantBonus")

    if abs(dominant + generic_w + other - 1.0) > 0.001:
        err(f"基础权重合计必须为 1，当前 {dominant + generic_w + other:.3f}")
    if not 0.0 < cap <= 1.0:
        err(f"主导流派封顶必须在 (0,1]，当前 {cap:.3f}")
    if cap < dominant:
        err("主导流派封顶不得低于基础主导权重")
    if library_cap > library_hard or active_cap > active_hard:
        err("默认上限不得超过全局硬上限")
    if pity < 1:
        err("保底间隔必须 >= 1")
    return library_cap, library_hard


def check_states(rows, library_hard):
    covered = set()
    full_min_upgrade = None
    full_count = 0
    for row in rows:
        name = row["RowName"]
        free_min = as_int(row["SlotsFreeMin"], "DT_DraftStateWeights", name, "SlotsFreeMin")
        free_max = as_int(row["SlotsFreeMax"], "DT_DraftStateWeights", name, "SlotsFreeMax")
        new_w = as_float(row["NewUnlockWeight"], "DT_DraftStateWeights", name, "NewUnlockWeight")
        upgrade_w = as_float(row["UpgradeWeight"], "DT_DraftStateWeights", name, "UpgradeWeight")
        replace_w = as_float(row["ReplaceWeight"], "DT_DraftStateWeights", name, "ReplaceWeight")
        min_upgrade = as_int(row["MinUpgradeOptions"], "DT_DraftStateWeights", name, "MinUpgradeOptions")

        if abs(new_w + upgrade_w + replace_w - 1.0) > 0.001:
            err(f"三态行 {name} 权重合计必须为 1，当前 {new_w + upgrade_w + replace_w:.3f}")
        if free_min > free_max:
            err(f"三态行 {name} 的格子区间上下限颠倒")
        if free_max > 0 and new_w <= 0:
            err(f"三态行 {name} 仍有空位，但新解锁权重为 0")
        if free_min == 0:
            full_count += 1
            full_min_upgrade = min_upgrade
            if replace_w <= 0:
                err(f"三态行 {name} 为满库态，替换权重必须大于 0")
        for slot in range(free_min, min(free_max, library_hard) + 1):
            covered.add(slot)

    if len(rows) != 3:
        err(f"满库三态必须恰好 3 行，当前 {len(rows)}")
    if not full_min_upgrade:
        err("满库态至少要有 1 个升级选项")
    for slot in range(0, library_hard + 1):
        if slot not in covered:
            err(f"剩余空格 {slot} 没有被任何三态行覆盖")


def check_floor(rows, wave_rows):
    floors = {row["RowName"]: row for row in rows}
    if len(floors) != 5:
        err(f"楼层数必须是 5，当前 {len(floors)}")
    boss_count = 0
    for name, row in floors.items():
        wave_count = as_int(row["WaveCount"], "DT_Floor", name, "WaveCount")
        is_boss = as_bool(row["IsBossFloor"], "DT_Floor", name, "IsBossFloor")
        shop = as_bool(row["HasShopAfterWaves"], "DT_Floor", name, "HasShopAfterWaves")
        pre_shop = as_bool(row["HasPreEvacuationShop"], "DT_Floor", name, "HasPreEvacuationShop")
        evac = as_bool(row["HasEvacuationPoint"], "DT_Floor", name, "HasEvacuationPoint")
        as_int(row["GoldBase"], "DT_Floor", name, "GoldBase")
        if is_boss:
            boss_count += 1
            if wave_count != 1:
                err(f"Boss 层 {name} 的波数应为 1，当前 {wave_count}")
            if not pre_shop or not evac:
                err(f"Boss 层 {name} 必须开启撤离前商店与楼顶撤离点")
        elif wave_count != 3:
            err(f"普通层 {name} 的波数必须是 3，当前 {wave_count}")
        if not shop and not pre_shop:
            err(f"楼层 {name} 没有配置任何商店")
    if boss_count != 1:
        err(f"必须恰好有 1 个 Boss 层，当前 {boss_count}")

    per_floor = {name: [] for name in floors}
    for row in wave_rows:
        name = row["RowName"]
        floor_id = row["FloorId"].strip()
        index = as_int(row["WaveIndex"], "DT_Wave", name, "WaveIndex")
        enemy_count = as_int(row["EnemyCount"], "DT_Wave", name, "EnemyCount")
        as_int(row["EliteCount"], "DT_Wave", name, "EliteCount")
        as_float(row["EliteChance"], "DT_Wave", name, "EliteChance")
        as_float(row["GoldDropChance"], "DT_Wave", name, "GoldDropChance")
        if floor_id not in floors:
            err(f"波次 {name} 引用了不存在的楼层 {floor_id}")
            continue
        if enemy_count <= 0:
            err(f"波次 {name} 的敌人数量必须大于 0")
        per_floor[floor_id].append(index)

    for name, row in floors.items():
        expected = as_int(row["WaveCount"], "DT_Floor", name, "WaveCount")
        indexes = per_floor[name]
        if len(indexes) != expected:
            err(f"楼层 {name} 配置波数 {expected}，波次表实际 {len(indexes)} 条")
        if sorted(indexes) != list(range(1, expected + 1)):
            err(f"楼层 {name} 的 WaveIndex 应为 1—{expected} 连续，实际 {sorted(indexes)}")


def check_shop(rows):
    items = {}
    for row in rows:
        name = row["RowName"]
        category = row["Category"].strip()
        price = as_int(row["Price"], "DT_ShopItem", name, "Price")
        growth = as_int(row["PriceGrowthPerPurchase"], "DT_ShopItem", name, "PriceGrowthPerPurchase")
        max_buy = as_int(row["MaxPurchasesPerRun"], "DT_ShopItem", name, "MaxPurchasesPerRun")
        weight = as_float(row["StockWeight"], "DT_ShopItem", name, "StockWeight")
        as_bool(row["RequiresWeaponEquipped"], "DT_ShopItem", name, "RequiresWeaponEquipped")
        if category not in ENUMS["Category"]:
            err(f"商品 {name} Category 非法: {category}")
        if price < 0 or growth < 0 or max_buy < 0:
            err(f"商品 {name} 的价格/加价/限购不能为负")
        if weight <= 0:
            err(f"商品 {name} 的 StockWeight 必须大于 0")
        items[name] = category
    if not any(category == "PassiveSlot" for category in items.values()):
        err("商店缺少被动技能槽扩展商品")
    return items


def check_risk(rows, generic, non_generic, shop):
    for row in rows:
        name = row["RowName"]
        archetype = row["ArchetypeId"].strip()
        max_value = as_float(row["MaxValue"], "DT_RiskLine", name, "MaxValue")
        warning = as_float(row["WarningThreshold"], "DT_RiskLine", name, "WarningThreshold")
        fatal = as_float(row["FatalThreshold"], "DT_RiskLine", name, "FatalThreshold")
        mitigation = row["MitigationShopItemId"].strip()
        if archetype not in generic | non_generic:
            err(f"风险线 {name} 引用了不存在的流派 {archetype}")
        if not (0 < warning < fatal <= max_value):
            err(f"风险线 {name} 的阈值关系应为 0 < 警告阈值 < 致命阈值 <= 上限")
        if mitigation not in shop:
            err(f"风险线 {name} 的缓解品 {mitigation} 不在商店表中")
        elif shop[mitigation] != "RiskMitigation":
            err(f"风险线 {name} 的缓解品 {mitigation} 类别不是 RiskMitigation")


def check_greybox_tuning(rows):
    """灰盒占位调参表：必须单行 Default，长度类字段为正，台阶数 >= 1。"""
    if len(rows) != 1:
        err(f"DT_GreyboxTuning 必须恰好 1 行，当前 {len(rows)}")
        return
    row = rows[0]
    name = row["RowName"].strip()
    if name != "Default":
        err(f"DT_GreyboxTuning 的 RowName 必须是 Default，当前 {name}")
    positive_float = [
        "MainAreaSizeX", "MainAreaSizeY", "WallHeight", "WallThickness",
        "PrepZoneSize", "ShopZoneSize", "ShopDoorWidth", "EntryDoorWidth",
        "CoverLowHeight", "CoverHighHeight", "MinMainAisleWidth",
        "StairStepRise", "StairStepRun", "StairWidth",
        "PlayerWalkSpeed", "PlayerJumpZVelocity", "MouseSensitivity", "HintDuration",
        # M2 新增占位玩法数值
        "PlayerMaxHP", "PistolDamage", "PistolFireInterval", "PistolRange",
        "StatBoostPistolDamagePct", "XpPerKill", "XpLevelBase", "XpLevelGrowth",
        "EnemyMaxHP", "EnemyMoveSpeed", "EnemyContactDamage", "EnemyAttackInterval",
        "EnemyAttackRange", "EnemySpawnInterval", "EnemyCapsuleRadius",
        "EnemyCapsuleHalfHeight", "EnemyGoldDropAmount", "WaveIntermission",
        # M3 新增占位玩法数值
        "RiskGainPerSecond", "RiskGainOnAcquire", "RiskMitigationAmount",
        "AffixCommonStatPct", "AffixRareStatPct", "AffixEpicStatPct",
        "WeaponModPistolDamagePct", "WeaponModKnifeDamagePct", "KnifeDamage",
        "ReloadTime", "PistolSpread", "PistolKick", "SwapTime",
        "KnifeRange", "KnifeHalfAngle", "KnifeWindup", "KnifeRecovery",
        "AttackWindup", "HitStun", "DeathTime", "EliteHealthScale",
        "EliteDamageScale", "FeedbackTime",
        "MoveAcceleration", "MoveBrake", "StrideLength", "FlashSeconds",
        "ImpactPush", "EnemySpacing", "ChipLifetime", "MarkLifetime",
        "JumpGravityScale", "LandingDuration", "GroundGrip", "EnemyRepathTime",
        "FoundryMarkDuration", "FoundryMarkDurationUpgraded", "FoundryStarterCooldown", "FoundryPulseCooldown", "FoundryCoolCooldown", "FoundryBurstRadius", "FoundryBurstDamage", "FoundryStarterBonus", "FoundryHeatPerBurst", "FoundryManualCooling", "FoundryReloadCooling", "FoundryReloadCooldown", "FoundryQuietDelay", "FoundryQuietCoolingRate", "FoundryShopCooling", "FoundryChainRadius", "FoundryChainRadiusUpgraded", "FoundryFurnaceBonusDamage", "FoundryExternalBonusDamage", "FoundryFuseSuppression", "FoundryFuseSuppressionUpgraded", "FoundryPulseStun", "FoundryChainSpeedMultiplier", "FoundryChainCooldown", "FoundryChainSpeedDuration",
    ] + WIND_FLOAT_COLUMNS + THUNDER_FLOAT_COLUMNS
    for column in positive_float:
        value = as_float(row[column], "DT_GreyboxTuning", name, column)
        if value <= 0:
            err(f"DT_GreyboxTuning.{column}={value}，必须大于 0")
    non_negative_float = ["EnemySpawnScatter", "WalkBob", "CameraKick", "CombatVolume", "JumpAirControl", "LandingDip"]
    for column in non_negative_float:
        value = as_float(row[column], "DT_GreyboxTuning", name, column)
        if value < 0:
            err(f"DT_GreyboxTuning.{column}={value}，不能为负")
    steps = as_int(row["StairStepCount"], "DT_GreyboxTuning", name, "StairStepCount")
    if steps < 1:
        err(f"DT_GreyboxTuning.StairStepCount={steps}，必须 >= 1")
    if float(row["PistolSpread"]) >= 90 or float(row["KnifeHalfAngle"]) > 90:
        err("手枪散布须小于90度，刀半角至多90度")
    if min(float(row["EliteHealthScale"]), float(row["EliteDamageScale"])) <= 1:
        err("精英倍率须大于1")
    for column in ["ShopStockCount", "ShopLockCount", "MagazineSize", "SpawnRetryLimit", "MaxChips", "MaxMarks"]:
        value = as_int(row[column], "DT_GreyboxTuning", name, column)
        if value < 1:
            err(f"DT_GreyboxTuning.{column}={value}，必须 >= 1")

    for column in WIND_INT_COLUMNS:
        value = as_int(row[column], "DT_GreyboxTuning", name, column)
        if value < 1:
            err(f"DT_GreyboxTuning.{column}={value}，必须 >= 1")
    for column in THUNDER_FLOAT_COLUMNS:
        value = as_float(row[column], "DT_GreyboxTuning", name, column)
        if value <= 0:
            err(f"DT_GreyboxTuning.{column}={value}，必须大于 0")
    for column in THUNDER_INT_COLUMNS:
        value = as_int(row[column], "DT_GreyboxTuning", name, column)
        if value < 1:
            err(f"DT_GreyboxTuning.{column}={value}，必须 >= 1")
    if float(row["JumpAirControl"]) > 1:
        err("JumpAirControl 不能超过 1")
    if float(row["CombatVolume"]) > 1 or int(row["MaxChips"]) > 512 or int(row["MaxMarks"]) > 256:
        err("音量至多1，碎块至多512，弹孔至多256")
    low = as_float(row["CoverLowHeight"], "DT_GreyboxTuning", name, "CoverLowHeight")
    high = as_float(row["CoverHighHeight"], "DT_GreyboxTuning", name, "CoverHighHeight")
    if low >= high:
        err("矮掩体高度必须小于全高掩体高度")

    # ---- M3 新增占位字段校验 ----
    for column in ["PassiveCapDefault", "PassiveCapHard", "PassiveSlotIncrement", "AffixSlotsPerWeapon"]:
        value = as_int(row[column], "DT_GreyboxTuning", name, column)
        if value < 1:
            err(f"DT_GreyboxTuning.{column}={value}，必须 >= 1")
    passive_default = as_int(row["PassiveCapDefault"], "DT_GreyboxTuning", name, "PassiveCapDefault")
    passive_hard = as_int(row["PassiveCapHard"], "DT_GreyboxTuning", name, "PassiveCapHard")
    if passive_default > passive_hard:
        err("DT_GreyboxTuning.PassiveCapDefault 不得超过 PassiveCapHard")
    if as_int(row["AffixSlotsPerWeapon"], "DT_GreyboxTuning", name, "AffixSlotsPerWeapon") < 2:
        err("每把初始武器至少要有 2 条词条，才能「锁定另一条」")
    chances = [
        as_float(row["AffixCommonChance"], "DT_GreyboxTuning", name, "AffixCommonChance"),
        as_float(row["AffixRareChance"], "DT_GreyboxTuning", name, "AffixRareChance"),
        as_float(row["AffixEpicChance"], "DT_GreyboxTuning", name, "AffixEpicChance"),
    ]
    if any(value < 0 for value in chances):
        err("词条概率不能为负")
    if abs(sum(chances) - 1.0) > 0.001:
        err(f"普通/稀有/史诗词条概率合计必须为 1，当前 {sum(chances):.3f}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data-dir", default="Config/Data")
    args = parser.parse_args()

    data_dir = Path(args.data_dir)
    if not data_dir.is_dir():
        print(f"找不到数据目录: {data_dir}", file=sys.stderr)
        return 1

    tables = {}
    for table in EXPECTED_COLUMNS:
        path = data_dir / table
        if not path.is_file():
            err(f"缺少配置表 {table}")
            continue
        tables[table] = load(path, table)

    if errors:
        for message in errors:
            print(f"[错误] {message}")
        print(f"\n校验失败：{len(errors)} 项错误")
        return 1

    generic, non_generic = check_archetype(tables["DT_Archetype.csv"])
    check_skill(tables["DT_Skill.csv"], generic, non_generic)
    caps = check_growth(tables["DT_GrowthParams.csv"], tables["DT_DraftStateWeights.csv"])
    if caps:
        check_states(tables["DT_DraftStateWeights.csv"], caps[1])
    check_floor(tables["DT_Floor.csv"], tables["DT_Wave.csv"])
    shop = check_shop(tables["DT_ShopItem.csv"])
    check_risk(tables["DT_RiskLine.csv"], generic, non_generic, shop)
    check_greybox_tuning(tables["DT_GreyboxTuning.csv"])

    if errors:
        for message in errors:
            print(f"[错误] {message}")
        print(f"\n校验失败：{len(errors)} 项错误")
        return 1

    counts = ", ".join(f"{name}={len(rows)}" for name, rows in tables.items())
    print(f"校验通过：{counts}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
