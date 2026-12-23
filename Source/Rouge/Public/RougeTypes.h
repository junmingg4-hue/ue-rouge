#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "RougeTypes.generated.h"

/** 技能类型：主动 / 被动 */
UENUM(BlueprintType)
enum class ESkillType : uint8
{
	Active UMETA(DisplayName = "主动"),
	Passive UMETA(DisplayName = "被动")
};

/** 改造/词条作用对象。None 表示不针对具体武器 */
UENUM(BlueprintType)
enum class EWeaponTarget : uint8
{
	None UMETA(DisplayName = "无"),
	Pistol UMETA(DisplayName = "初始手枪"),
	Knife UMETA(DisplayName = "小刀"),
	Secondary UMETA(DisplayName = "副武器"),
	Consumable UMETA(DisplayName = "道具栏")
};

/** 商店商品类别 */
UENUM(BlueprintType)
enum class EShopCategory : uint8
{
	RiskMitigation UMETA(DisplayName = "风险缓解品"),
	RefreshTicket UMETA(DisplayName = "技能刷新券"),
	PassiveSlot UMETA(DisplayName = "被动技能槽扩展"),
	AffixReroll UMETA(DisplayName = "武器词条重塑"),
	StatBoost UMETA(DisplayName = "基础数值提升"),
	RefreshBoost UMETA(DisplayName = "刷新倾向增幅器"),
	Revive UMETA(DisplayName = "重生机会")
};

/** 技能库三态 */
UENUM(BlueprintType)
enum class ESkillLibraryState : uint8
{
	NotFull UMETA(DisplayName = "未满"),
	NearFull UMETA(DisplayName = "接近满"),
	Full UMETA(DisplayName = "已满")
};

/** DT_Archetype：流派表 */
USTRUCT(BlueprintType)
struct FArchetypeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	/** 通用流派只做独立统计，不参与开局六选一与主导权重 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool IsGeneric = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SortOrder = 0;
};

/** DT_Skill：技能表 */
USTRUCT(BlueprintType)
struct FSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	/** 对应 DT_Archetype 的 RowName */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ArchetypeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ESkillType SkillType = ESkillType::Active;

	/** 1—4 级；技能库计数 1级=1 … 4级=4 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxLevel = 4;

	/** 是否为该流派的默认开局启动技能 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool IsStarter = false;

	/** 是否可进入普通三选一的新解锁池；启动技能必须为 false */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool InNormalPool = true;

	/** 是否开启致命风险线；启动技能必须为 false */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool GrantsLethalRisk = false;

	/** 外援版（其他流派致命技能的非致命版本） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool IsExternalVersion = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWeaponTarget WeaponTarget = EWeaponTarget::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Description;

	/** 已拥有任一技能即可进入新解锁池，使用 | 分隔技能 ID。空表示无前置。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RequiredAnySkills;

	/** 必须已经激活指定流派的风险线。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName RequiredRiskArchetype;

	/** 同组技能互斥，空值表示无互斥组。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ExclusiveGroup;

	/** 是否可作为流派专属保底候选。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool PityEligible = true;
};

/** DT_GrowthParams：成长/权重全局参数（单行） */
USTRUCT(BlueprintType)
struct FGrowthParamsRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 技能库默认上限（占格） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LibraryCapDefault = 8;

	/** 主动技能默认上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ActiveCapDefault = 3;

	/** 全局硬上限，商店被动槽扩展也不得突破 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LibraryCapHard = 11;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ActiveCapHard = 4;

	/** 2/3 号位基础权重：主导 / 通用 / 其他，总和为 1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float BaseWeightDominant = 0.50f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float BaseWeightGeneric = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float BaseWeightOther = 0.25f;

	/** 主导流派归一化封顶 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DominantWeightCap = 0.70f;

	/** 每 N 次升级至少出现 1 个主导流派专属技能 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PityInterval = 3;

	/** 每次升级免费刷新次数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FreeRefreshCount = 1;

	/** 刷新倾向增幅器：下一次刷新主导流派权重相对增幅 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float RefreshDominantBonus = 0.15f;
};

/** DT_DraftStateWeights：满库三态权重 */
USTRUCT(BlueprintType)
struct FDraftStateWeightRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 适用该行的剩余空格区间（含端点） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SlotsFreeMin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SlotsFreeMax = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float NewUnlockWeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float UpgradeWeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ReplaceWeight = 0.f;

	/** 该状态下三选一至少包含的升级选项数量 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MinUpgradeOptions = 0;
};

/** DT_Floor：5 层楼层配置 */
USTRUCT(BlueprintType)
struct FFloorRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	/** 普通层固定 3 波；Boss 层允许覆盖 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WaveCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool IsBossFloor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool HasShopAfterWaves = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool HasPreEvacuationShop = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool HasEvacuationPoint = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName EnemyPoolId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName LightingTheme;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName RiskCurveId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 GoldBase = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ShopPoolId;
};

/** DT_Wave：每层波次配置 */
USTRUCT(BlueprintType)
struct FWaveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName FloorId;

	/** 从 1 开始连续编号 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WaveIndex = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 EnemyCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 EliteCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EliteChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SpawnGroup;

	/** 击杀掉金币概率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float GoldDropChance = 0.f;
};

/** DT_ShopItem：楼梯间商店商品 */
USTRUCT(BlueprintType)
struct FShopItemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EShopCategory Category = EShopCategory::StatBoost;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Price = 0;

	/** 每次购买后的加价 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PriceGrowthPerPurchase = 0;

	/** 每局最多购买次数；0 表示不限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxPurchasesPerRun = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StockWeight = 1.f;

	/** 副武器/道具栏为空时不得作为可选商品出现 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool RequiresWeaponEquipped = false;
};

/**
 * DT_GreyboxTuning：灰盒阶段占位调参表（单行，RowName=Default）
 * 只放正式 8 张表里没有的数值。长度单位一律厘米。
 * 全部为「占位待策划确认」。
 */
USTRUCT(BlueprintType)
struct FGreyboxTuningRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 主战区 X 向长度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MainAreaSizeX = 1600.f;

	/** 主战区 Y 向宽度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MainAreaSizeY = 1200.f;

	/** 墙高（层高） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WallHeight = 400.f;

	/** 墙厚 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WallThickness = 20.f;

	/** 准备区边长（正方形） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PrepZoneSize = 400.f;

	/** 商店区边长（正方形） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShopZoneSize = 500.f;

	/** 商店区入口净宽 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShopDoorWidth = 150.f;

	/** 准备区通往主战区的入口净宽 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EntryDoorWidth = 200.f;

	/** 半身矮掩体高度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CoverLowHeight = 110.f;

	/** 全高掩体高度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CoverHighHeight = 280.f;

	/** 主通道最小净宽 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MinMainAisleWidth = 200.f;

	/** 楼梯台阶数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 StairStepCount = 16;

	/** 单级台阶高度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StairStepRise = 20.f;

	/** 单级台阶进深 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StairStepRun = 25.f;

	/** 楼梯宽度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StairWidth = 200.f;

	/** 玩家行走速度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PlayerWalkSpeed = 600.f;

	/** 玩家跳跃初速度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PlayerJumpZVelocity = 364.f;

	/** 鼠标灵敏度倍率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MouseSensitivity = 1.0f;

	/** 屏幕占位提示文字停留秒数（上楼触发区提示等） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HintDuration = 8.f;

	// ---------- 以下为 M2 新增：占位玩法数值（全部「占位待策划确认」） ----------

	/** 玩家生命上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PlayerMaxHP = 100.f;

	/** 占位手枪单发伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PistolDamage = 25.f;

	/** 占位手枪射击间隔（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PistolFireInterval = 0.25f;

	/** 占位手枪射程（厘米） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PistolRange = 3000.f;

	/** 商店「基础数值提升」每次购买：手枪伤害 +该比例（加算；M2 占位效果） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StatBoostPistolDamagePct = 0.05f;

	/** 击杀 1 只敌人获得的经验 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float XpPerKill = 20.f;

	/** 1 级升 2 级所需经验 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float XpLevelBase = 60.f;

	/** 每升 1 级，升级所需经验的增量 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float XpLevelGrowth = 20.f;

	/** 占位敌人生命 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyMaxHP = 50.f;

	/** 占位敌人移动速度（厘米/秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyMoveSpeed = 220.f;

	/** 占位敌人接触伤害（每次攻击） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyContactDamage = 8.f;

	/** 占位敌人攻击间隔（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyAttackInterval = 1.f;

	/** 占位敌人攻击距离（厘米，与玩家中心水平距离） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyAttackRange = 120.f;

	/** 同一波相邻两只敌人的出生间隔（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemySpawnInterval = 0.4f;

	/** 占位敌人胶囊半径（厘米） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyCapsuleRadius = 35.f;

	/** 占位敌人胶囊半高（厘米） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyCapsuleHalfHeight = 90.f;

	/** 敌人在刷怪点周围的随机散布半径（厘米） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemySpawnScatter = 70.f;

	/** 击杀掉落判定成功时给的金币 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyGoldDropAmount = 5.f;

	/** 波次之间、以及清完一波到下一波开始的间隔（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WaveIntermission = 2.f;

	/** 商店每次进店展示的商品件数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShopStockCount = 5;

	/** 商店同时可锁定的商品件数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShopLockCount = 1;

	// ---------- 以下为 M3 新增：占位玩法数值（全部「占位待策划确认」） ----------

	/** 被动技能默认容量（个数上限，与主动上限分开统计） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PassiveCapDefault = 5;

	/** 被动技能容量硬上限（被动槽扩展不得突破） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PassiveCapHard = 8;

	/** 每购买一次被动技能槽扩展增加的容量 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 PassiveSlotIncrement = 1;

	/** 风险线激活后每秒风险值增长（占位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float RiskGainPerSecond = 1.5f;

	/** 获得首个致命技能时附加的初始风险值（占位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float RiskGainOnAcquire = 5.f;

	/** 每次购买风险缓解品降低的风险值（占位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float RiskMitigationAmount = 25.f;

	/** 初始手枪 / 小刀各有的词条槽数（占位；>=2 才能「锁定另一条」） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 AffixSlotsPerWeapon = 2;

	/** 词条重塑概率（占位概率表，三者合计 1）：普通 / 稀有 / 史诗 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixCommonChance = 0.70f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixRareChance = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixEpicChance = 0.05f;

	/** 各稀有度词条效果强度（占位，按手枪/小刀伤害加算比例） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixCommonStatPct = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixRareStatPct = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AffixEpicStatPct = 0.20f;

	/** 每个 WeaponTarget=Pistol 技能等级提供的手枪伤害加成（占位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WeaponModPistolDamagePct = 0.10f;

	/** 每个 WeaponTarget=Knife 技能等级提供的小刀伤害加成（占位，M4 挥砍接入后生效） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WeaponModKnifeDamagePct = 0.10f;

	/** 占位小刀基础伤害（M4 挥砍接入后使用） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnifeDamage = 20.f;

	/** 弹匣容量，发 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MagazineSize = 12;

	/** 换弹秒数，备用弹不限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ReloadTime = 1.3f;

	/** 散布半角，度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PistolSpread = 0.65f;

	/** 枪口回弹角度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PistolKick = 9.f;

	/** 切换秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SwapTime = 0.32f;

	/** 刀的触及距离，厘米 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnifeRange = 185.f;

	/** 挥砍半角，度 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnifeHalfAngle = 48.f;

	/** 挥刀至命中秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnifeWindup = 0.16f;

	/** 挥刀后恢复秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnifeRecovery = 0.32f;

	/** 敌人出手预警秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AttackWindup = 0.65f;

	/** 受击硬直秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HitStun = 0.14f;

	/** 血花和墙屑消失秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DeathTime = 0.35f;

	/** 精英生命倍率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EliteHealthScale = 2.5f;

	/** 精英伤害倍率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EliteDamageScale = 1.75f;

	/** 命中与受伤提示秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FeedbackTime = 0.32f;

	/** 连续生成失败上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SpawnRetryLimit = 5;

	/** 起步加速度 cm/s² */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MoveAcceleration = 3800.f;

	/** 地面刹车 cm/s² */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MoveBrake = 2900.f;

	/** 镜头起伏 cm，0 关闭 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WalkBob = 0.65f;

	/** 左右脚一周期距离 cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StrideLength = 310.f;

	/** 开火镜头上扬度数，0 关闭 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CameraKick = 0.85f;

	/** 枪口闪光秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FlashSeconds = 0.065f;

	/** 受击位移 cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ImpactPush = 16.f;

	/** 敌人中心间距 cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemySpacing = 76.f;

	/** 碎块寿命秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ChipLifetime = 1.1f;

	/** 弹孔寿命秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MarkLifetime = 24.f;

	/** 同屏碎块上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxChips = 96;

	/** 弹孔上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxMarks = 40;

	/** 战斗音量，0 静音 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CombatVolume = 0.65f;

	/** 角色重力倍率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float JumpGravityScale = 1.35f;

	/** 空中转向系数，0 到 1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float JumpAirControl = 0.32f;

	/** 落地镜头下沉上限 cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float LandingDip = 2.4f;

	/** 落地缓冲秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float LandingDuration = 0.18f;

	/** 地面转向摩擦 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float GroundGrip = 5.f;

	/** 追击路线复查间隔秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyRepathTime = 0.45f;

	// M5.5 Foundry tuning (CSV).
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryMarkDuration = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryMarkDurationUpgraded = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryStarterCooldown = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryPulseCooldown = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryCoolCooldown = 15.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryBurstRadius = 180.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryBurstDamage = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryStarterBonus = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryHeatPerBurst = 15.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryManualCooling = 30.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryReloadCooling = 15.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryReloadCooldown = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryQuietDelay = 4.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryQuietCoolingRate = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryShopCooling = 35.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryChainRadius = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryChainRadiusUpgraded = 320.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryFurnaceBonusDamage = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryExternalBonusDamage = 6.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryFuseSuppression = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryFuseSuppressionUpgraded = 4.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryPulseStun = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryChainSpeedMultiplier = 1.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryChainCooldown = 6.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FoundryChainSpeedDuration = 1.5f;

	// M5.5 WindSwordsman (ARCH_01) tuning (CSV).
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindMax = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindOnKnifeHit = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindOnKill = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindDecayDelay = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindDecayRate = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindKnifeDamagePer10Pct = 0.03f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashDamagePct = 0.70f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashDamagePctUp = 1.00f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashLength = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashLengthUp = 720.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWidth = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWidthUp = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashKnockback = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashCooldown = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWindPerHit = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWindPerHitUp = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWindCap = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashWindCapUp = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSlashKillHeal = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepDistance = 450.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepDistanceUp = 550.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepDamagePct = 0.60f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepDamagePctUp = 0.90f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepCooldown = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepWindPerEnemy = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepWindCap = 16.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepHasteWindow = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepRecoveryCut = 0.40f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepRefund = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepRefundCap = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindStepDuration = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestRadius = 250.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestRadiusUp = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestDamagePct = 0.80f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestDamagePctUp = 1.00f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestBonusPer10Pct = 0.06f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestCooldown = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestKnockback = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestKnockbackUp = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestSecondPct = 0.60f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestSecondDelay = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestStun = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindTempestSecondThreshold = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapDuration = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapDurationUp = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapDamagePerStack = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapDamagePerStackUp = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapWindPerStack = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapWindPerStackUp = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapSplashRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGapSplashPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyMaxHpPct1 = 0.20f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyMaxHpPct2 = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyMaxHpPct3 = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKnifePct1 = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKnifePct2 = 0.24f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKnifePct3 = 0.36f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKillHeal1 = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKillHeal2 = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKillHeal3 = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKillHastePct = 0.10f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindBodyKillHasteTime = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboDamagePct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboWind = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboRecoveryCut = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboSplashRadius = 180.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboSplashPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboHeal = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindComboRefund = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardRadius = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardPerEnemyPct = 0.04f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardCapPct1 = 0.16f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardCapPct2 = 0.24f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardWindPerProc = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindGuardWindProcPerSec = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindRetaliateRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindRetaliatePct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindRetaliateKnockback = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindRetaliateCooldown = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritThreshold = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritHastePct = 0.10f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritRecoveryCut = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritDecayDelay = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritGainPct = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritKnifePct = 0.10f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindSpiritAttackSpeedPct = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WindComboEvery = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WindGapMaxStacks = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 WindReloadDoubleStack = 2;
	/** 太刀（ARCH_01 流派特有近战）范围攻击：判定距离与半角（度） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindKatanaRange = 240.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindKatanaHalfAngle = 60.f;

	// M5.5 ThunderCaller (ARCH_02) tuning (CSV). 顺序与 DT_GreyboxTuning.csv 追加顺序一致。
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderChargeDuration = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDetonatePerStackPct = 0.20f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderChainRange = 250.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderChainDecay = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeDamagePct = 0.60f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeDamagePctUp = 0.80f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeDamagePctMax = 1.00f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeRange = 1200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeCooldown = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeSplashRadius = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeSplashPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeFullSplashRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStrikeFullSplashPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingRadius = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingRadiusUp = 450.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingDamagePct = 0.80f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingDamagePctUp = 1.00f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingCooldown = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingOrbRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingOrbPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRingChainRangeUp = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormDamagePct = 0.90f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormDamagePctUp = 1.10f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormCooldown = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormWeakPct = 0.40f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormKillRefund = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderStormRefundCap = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderPistolMarkedBonusPct = 0.20f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderChainDecayUp = 0.75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderScatterRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderScatterPct1 = 0.40f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderScatterPct2 = 0.60f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardRadius = 250.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardPct1 = 0.30f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardPct2 = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardCooldown1 = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardCooldown2 = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGuardSlow = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadPerStrike = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadPerRing = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadPerStormBolt = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadStormCap = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadPerDetonate = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadDecayDelay = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadDecayRate = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadBonusPer20Pct1 = 0.08f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadBonusPer20Pct2 = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderOverloadGainCut = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderFatalSelfDamage = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderFatalParalyzeTime = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderFatalAftermath = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderFatalBonusMult = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGroundVent1 = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGroundVent2 = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGroundVent3 = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGroundCooldown = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderGroundRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDrainVent1 = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDrainVent2 = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDrainVent3 = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDrainCooldown = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderDrainRadius = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodDrop1 = 50.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodDrop2 = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodDrop3 = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodPause1 = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodPause2 = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodPause3 = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodTrigger = 95.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderRodStormBonusPct = 0.50f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderExtCooldown = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderExtCooldownUp = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderExtBonusPct = 0.60f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderExtStun = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ThunderShopVent = 35.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderChargeMax = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderPistolCharge = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderChainCount = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderPistolExtraStack = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderPistolReloadFullStack = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderChainExtraLink = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderScatterTargets2 = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderGroundTargets3 = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderDrainTargets3 = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ThunderExtExtraBounce = 1;
};

/** DT_RiskLine：风险资源/致命线 */
USTRUCT(BlueprintType)
struct FRiskLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ArchetypeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxValue = 100.f;

	/** 接近阈值：触发刻度脉冲、急促音效、屏幕边缘特效 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WarningThreshold = 70.f;

	/** 达到即死亡/失控/强制转换 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FatalThreshold = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MitigationShopItemId;
};
