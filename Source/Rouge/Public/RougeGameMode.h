#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RougeCore.h"
#include "RougeGameMode.generated.h"

class ARougeEnemy;

enum class ECombatAction { Ready, Shot, Reload, Swap, Swing, Recover };
class URougeUIWidget;

/** 公共战斗事件。Derived 为派生效果时，监听者必须自行限制连锁。 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FRougeCombatEvent, FName, Event, AActor*, Target, float, Amount, bool, Derived);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRougeSkillChanged, FName, SkillId, int32, Level);

/** 一局内的流程阶段（M2 最小闭环） */
UENUM()
enum class ERougePhase : uint8
{
	NotStarted,    // 开局六选一
	Combat,        // 刷怪与战斗
	Intermission,  // 波次间隔
	ShopUnlocked,  // 清场后可购物或乘梯
	LiftArrival,   // 等待开门和走出轿厢
	GameOver       // 玩家阵亡
};

/** 当前暂停弹窗（与暂停、鼠标/输入模式一一对应） */
UENUM()
enum class ERougeOverlay : uint8
{
	None,
	StarterChooser, // 开局六选一
	Draft,          // 升级三选一
	Shop,           // 层末商店
	AffixReroll,    // M3：武器词条重塑子界面（选一条重塑 / 锁定另一条）
	Death           // 失败结算
};

/**
 * 《余烬回路》M2 灰盒游戏模式：
 *  - 规则状态全部在 FRougeRun（纯 C++），本类只负责世界层流程（刷怪、敌人、暂停、输入模式、界面刷新）与调试指令；
 *  - 界面 URougeUIWidget 只负责展示与把点击转发回本类的 UI_* 方法；
 *  - 所有数值来自 8 张配置表 + DT_GreyboxTuning（经 FRougeCore 读取）。
 */
UCLASS()
class ROUGE_API ARougeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARougeGameMode();

	UPROPERTY(BlueprintAssignable, Category = "Rouge|Skills")
	FRougeCombatEvent OnSkillCombatEvent;
	UPROPERTY(BlueprintAssignable, Category = "Rouge|Skills")
	FRougeSkillChanged OnSkillChanged;

	UFUNCTION(BlueprintPure, Category = "Rouge|Skills")
	int32 GetOwnedSkillLevel(FName SkillId) const { return Run.GetSkillLevel(SkillId); }

	UFUNCTION(BlueprintCallable, Category = "Rouge|Skills")
	void PublishSkillEvent(FName Event, AActor* Target, float Amount = 0.f, bool Derived = false)
	{
		OnSkillCombatEvent.Broadcast(Event, Target, Amount, Derived);
	}

	/** 派生伤害经此入口结算，事件标记为 Derived，避免重复触发普通命中。 */
	UFUNCTION(BlueprintCallable, Category = "Rouge|Skills")
	void ApplySkillDamage(AActor* Target, int32 Damage);

	UFUNCTION(BlueprintCallable, Category = "Rouge|Skills")
	void DispatchSkillInput(int32 Slot, const FVector& Start, const FVector& Direction);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- 查询（界面 / 调试用） ----
	const FRougeRun& GetRun() const { return Run; }
	const FRougeCore& GetCore() const { return Core; }
	ERougePhase GetPhase() const { return Phase; }
	ERougeOverlay GetOverlay() const { return Overlay; }
	bool IsReplacePickPending() const { return bReplacePickPending; }
	FName GetPendingReplaceSkillId() const { return PendingReplaceSkillId; }
	const FString& GetHintMessage() const { return InteractionPrompt.IsEmpty() ? HintMessage : InteractionPrompt; }
	bool HasLift() const { return LiftCab.IsValid(); }
	const FString& GetShopMessage() const { return ShopMessage; }
	const FString& GetAffixMessage() const { return AffixMessage; }
	bool IsRiskFatalDeath() const { return bRiskFatalDeath; }
	bool IsRiskWarningActive() const { return Run.IsRiskWarning(); }
	EWeaponTarget GetPendingAffixWeapon() const { return Run.PendingAffixWeapon; }
	int32 GetWaveEnemiesToSpawn() const { return WaveEnemiesToSpawn; }
	int32 GetWaveEnemiesSpawned() const { return WaveEnemiesSpawned; }
	int32 GetAliveEnemyCount() const { return ActiveEnemies.Num(); }
	float GetIntermissionRemaining() const { return IntermissionTimer; }
	int32 GetKillsThisRun() const { return KillsThisRun; }
	int32 GetCurrentWaveNumber() const { return Run.WaveIndex; }
	int32 GetCurrentWaveCount() const { return Run.GetWaveCount(); }

	// ---- 界面回调（按钮点击转发到这里；所有状态校验都在这里再做一次，防连点重复生效） ----
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_SelectStarter(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftPick(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftPickDiscard(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftCancelReplace();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftRefresh();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_DraftSkip();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopBuy(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopToggleLock(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopLeave();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopRequestAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopConfirmAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_ShopCancelAscend();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollPick(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollToggleLock(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_AffixRerollBack();
	UFUNCTION(BlueprintCallable, Category = "Rouge|UI") void UI_RestartRun();

	// ---- 玩法入口（角色 / 敌人调用） ----
	FVector ApproachPoint(const ARougeEnemy* Self, const FVector& TargetFeet) const;
	UPROPERTY() TObjectPtr<class ARougeFeedback> Feedback;
	void UpdateWeapon(float Dt, const FVector& Start, const FVector& Dir, EWeaponTarget Select, bool bReload, bool bAttack);
	void UseFoundrySkill(int32 Slot, const FVector& Start, const FVector& Direction);
	FString GetFoundryStatus() const;
	// ---- M5.5 ARCH_01 疾风剑豪（实现见 RougeWind.cpp） ----
	void UseWindSkill(int32 Slot, const FVector& Start, const FVector& Direction);
	FString GetWindStatus() const;
	// ---- M5.5 ARCH_02 惊雷使（实现见 RougeThunder.cpp） ----
	void UseThunderSkill(int32 Slot, const FVector& Start, const FVector& Direction);
	FString GetThunderStatus() const;
	bool HasThunderSkill() const;
	float GetThunderParalyzeTime() const { return ThunderParalyzeTime; }
	float GetThunderOverloadMult() const;
	/** 当前生效的小刀伤害（含剑豪体魄、剑意、风起加成） */
	int32 GetWindKnifeDamage() const;
	float GetWindIntent() const { return WindIntent; }
	bool IsWindSpiritActive() const { return bWindSpiritActive; }
	ECombatAction GetAction() const { return Action; }
	bool HasKnife() const { return EquippedWeapon == EWeaponTarget::Knife; }
	/** 是否持有疾风剑豪技能：持有期间小刀外观换成太刀、普通挥砍改为范围攻击 */
	bool HasWindSkill() const;
	float ActionProgress() const { return ActionDuration > 0 ? 1.f - Remaining / ActionDuration : 0.f; }
	int32 GetAmmo() const { return Ammo; }
	bool TookDamage() const { return DamageFlash > 0; }
	bool HitTarget() const { return HitFlash > 0; }
	bool KilledTarget() const { return bKill && HitTarget(); }
	void NotifyEnemyKilled(ARougeEnemy* Enemy);
	void DamagePlayer(int32 Amount);
	void ToggleLibraryPanel();

	// ---- 调试指令（PIE 控制台按 ` 输入，详见 M2.md 调试指令一节） ----
	UFUNCTION(Exec) void RougeHelp();
	UFUNCTION(Exec) void RougeAddGold(int32 Amount);
	UFUNCTION(Exec) void RougeAddXP(int32 Amount);
	UFUNCTION(Exec) void RougeDraft();
	UFUNCTION(Exec) void RougeShop();
	UFUNCTION(Exec) void RougeFloor(int32 FloorNumber);
	UFUNCTION(Exec) void RougeClearWave();
	UFUNCTION(Exec) void RougeLib();
	UFUNCTION(Exec) void RougeSelect(int32 Index);
	UFUNCTION(Exec) void RougeRefresh();
	UFUNCTION(Exec) void RougeBuy(int32 Index);
	UFUNCTION(Exec) void RougeLock(int32 Index);
	UFUNCTION(Exec) void RougeLeaveShop();
	UFUNCTION(Exec) void RougeAscend();
	UFUNCTION(Exec) void RougeHurt(int32 Amount);
	UFUNCTION(Exec) void RougeRestart();
	// ---- M3 新增调试指令 ----
	UFUNCTION(Exec) void RougeRisk();                       // 打印风险线 / 风险值 / 阈值
	UFUNCTION(Exec) void RougeSetRisk(float Value);         // 设置风险值（可触发警告/致命反馈）
	UFUNCTION(Exec) void RougeBoost();                      // 直接给 1 个刷新倾向增幅器
	UFUNCTION(Exec) void RougePity();                       // 把保底计数设为间隔，下次升级必触发保底
	UFUNCTION(Exec) void RougeAffix();                      // 打印初始手枪 / 小刀词条与伤害
	UFUNCTION(Exec) void RougeReroll(int32 Weapon, int32 Slot); // 1=手枪 2=小刀；词条槽从 1 起
	// ---- M5.5 新增调试指令 ----
	UFUNCTION(Exec) void RougeAddSkill(const FString& SkillId, int32 Level = 1); // 直接获得/设置技能等级，例：RougeAddSkill WS_BODY 3
	UFUNCTION(Exec) void RougeWind();                        // 打印剑意 / 风起 / 冷却 / 断风连击 / 风隙
	UFUNCTION(Exec) void RougeSetWind(float Value);          // 设置剑意（0—100）
	UFUNCTION(Exec) void RougeCast(int32 Slot);              // 以当前视角施放剑豪技能：0=Q 起风斩 1=F 踏风步 2=G 旋风斩
	UFUNCTION(Exec) void RougeWeapon(int32 Which);           // 切换武器：1=手枪 2=小刀/太刀
	UFUNCTION(Exec) void RougeAttack();                      // 以当前视角按一次左键攻击（近战挥砍/手枪射击）
	// ---- M5.5 ARCH_02 惊雷使调试 ----
	UFUNCTION(Exec) void RougeThunder();                     // 打印电荷 / 过载 / 冷却 / 雷殛状态
	UFUNCTION(Exec) void RougeSetThunder(float Value);       // 设置过载并走避雷针/雷殛判定

private:
	// ---- 流程 ----
	void ResolveLevelAnchors();
	FVector ResolveSpawnLocation(FName SpawnGroup) const;
	bool IsPlayerInShopZone() const;
	void SetOverlay(ERougeOverlay NewOverlay);
	void ApplyInputMode();
	void RefreshUI();
	void SetHint(const FString& Text, float Duration = 0.f);
	void LogLine(const FString& Text);
	void StartWave(int32 InWaveIndex);
	void HandleWaveCleared();
	bool SpawnOneEnemy();
	void ClearAllEnemies();
	void OpenDraftFromPending();
	void OnDraftFinished();
	void OpenShopOverlay();
	void OpenAffixRerollOverlay();
	void HandleRiskTick(float DeltaSeconds);
	void HandlePlayerDeath(bool bFromRisk);
	void SaveFloorCheckpoint();
	void ReloadLevel();

	// ---- 数据 ----
	FRougeCore Core;
	FRougeRun Run;

	struct FFloorCheckpoint
	{
		FRougeRun RunState;
		int32 Kills = 0;
		int32 Ammo = 0;
		EWeaponTarget EquippedWeapon = EWeaponTarget::Pistol;
		EWeaponTarget PendingWeapon = EWeaponTarget::None;
		ECombatAction Action = ECombatAction::Ready;
		float ActionDuration = 0.f;
		float ActionRemaining = 0.f;
	};
	TOptional<FFloorCheckpoint> FloorCheckpoint;

	ERougePhase Phase = ERougePhase::NotStarted;
	ERougeOverlay Overlay = ERougeOverlay::None;

	UPROPERTY() TObjectPtr<URougeUIWidget> UIWidget;
	UPROPERTY() TArray<TObjectPtr<ARougeEnemy>> ActiveEnemies;

	// ---- 波次运行态 ----
	int32 WaveEnemiesToSpawn = 0;
	int32 WaveEnemiesSpawned = 0;
	int32 KillsThisRun = 0;
	float SpawnTimer = 0.f;
	float IntermissionTimer = 0.f;
	int32 FailedSpawns = 0;
	TArray<bool> ElitePlan;
	ECombatAction Action = ECombatAction::Ready;
	EWeaponTarget EquippedWeapon = EWeaponTarget::Pistol;
	EWeaponTarget PendingWeapon = EWeaponTarget::None;
	float ActionDuration = 0;
	float Remaining = 0;
	float DamageFlash = 0;
	float HitFlash = 0;
	bool bKill = false;
	int32 Ammo = 0;
	void BeginAction(ECombatAction NewAction, float Seconds);
	void Strike(const FVector& Start, const FVector& Dir);
	struct FHeatTarget
	{
		float MarkTime = 0.f;
		int32 PistolHits = 0;
		bool bTransferred = false;
	};
	TMap<TWeakObjectPtr<ARougeEnemy>, FHeatTarget> HeatTargets;
	float HeatMarkerTimer = 0.f;
	float FoundryCooldowns[3] = {};
	float FoundryReloadCooldown = 0.f;
	float FoundryQuietTime = 0.f;
	float FoundrySuppression = 0.f;
	bool bFoundryFuseUsed = false;
	bool bFoundryFirstShot = true;
	bool bFoundryCoolingBonus = false;
	bool bFoundryReloadReset = false;
	bool bApplyingSkillDamage = false;
	UPROPERTY() TArray<TObjectPtr<AActor>> SkillModules;
	int32 FoundryCoolingChargesUsed = 0;
	float FoundryChainCooldown = 0.f;
	float FoundryExternalCooldown = 0.f;
	void TickFoundry(float DeltaSeconds);
	void MarkForHeat(ARougeEnemy* Enemy, float Duration, bool bTransferred = false);
	bool HasHeatMark(ARougeEnemy* Enemy) const;
	TArray<ARougeEnemy*> FindHeatNeighbors(const ARougeEnemy* Origin, float Radius) const;
	bool DetonateHeat(ARougeEnemy* Enemy, bool bFromKnife, int32 DirectDamage = 0);
	void FoundryOnReload();
	void ResetFoundryEncounter();

	// ---- M5.5 ARCH_01 疾风剑豪状态（实现见 RougeWind.cpp） ----
	struct FWindGap
	{
		float Time = 0.f;
		int32 Stacks = 0;
	};
	TMap<TWeakObjectPtr<ARougeEnemy>, FWindGap> WindGaps;
	float WindIntent = 0.f;
	float WindCooldowns[3] = {};
	/** 脱战计时：小刀命中或施放剑豪技能后清零 */
	float WindCombatTime = 0.f;
	bool bWindSpiritActive = false;
	// 踏风步
	bool bWindDashing = false;
	float WindDashRemaining = 0.f;
	float WindDashSpeed = 0.f;
	FVector WindDashDir = FVector::ForwardVector;
	TSet<TWeakObjectPtr<ARougeEnemy>> WindDashHitEnemies;
	int32 WindDashHits = 0;
	int32 WindDashWindGiven = 0;
	float WindStepWindow = 0.f;
	bool bWindNextSwingHaste = false;
	float WindPendingRecovery = 0.f;
	// 断风刀
	int32 WindComboHits = 0;
	/** 本次挥砍是否触发断风（太刀范围挥砍时同一刀内所有命中目标共享） */
	bool bWindSwingCombo = false;
	/** 上一次近战挥砍的命中目标数（调试信息） */
	int32 WindLastSwingTargets = 0;
	// 旋风斩二段
	bool bWindSecondPending = false;
	float WindSecondDelay = 0.f;
	int32 WindSecondDamage = 0;
	float WindSecondRadius = 0.f;
	// 回风 / 剑豪体魄
	float WindRetaliateTime = 0.f;
	float WindKillHasteTime = 0.f;
	float WindGuardSecondTime = 0.f;
	int32 WindGuardWindGiven = 0;
	// 枪斗术
	bool bWindReloadFirstHit = false;

	// ---- M5.5 ARCH_02 惊雷使状态（实现见 RougeThunder.cpp） ----
	struct FThunderCharge
	{
		int32 Stacks = 0;
		float Time = 0.f;
	};
	struct FThunderBolt
	{
		ARougeEnemy* Enemy = nullptr;
		FVector Location = FVector::ZeroVector;
		int32 BaseDamage = 0;
		bool bAddChargeIfUncharged = false;
		// ExecuteThunderBolts 回填
		bool bCharged = false;
		int32 Charges = 0;
		bool bKilledByPrimary = false;
	};
	struct FThunderStrikeCtx
	{
		float OneTimeMult = 1.f;
		float OverloadMult = 1.f;
		float ChainRange = 250.f;
		bool bNoOverloadGain = false;
		bool bStormCast = false;
		int32 ScatterDepth = 0;
		int32 ExtExtraBounce = 0;
		float BounceStun = 0.f;
		int32 Detonations = 0;
		int32 StormKills = 0;
		TSet<TWeakObjectPtr<ARougeEnemy>> Charged;
		TSet<TWeakObjectPtr<ARougeEnemy>> Detonated;
		TSet<TWeakObjectPtr<ARougeEnemy>> Bounced;
	};
	TMap<TWeakObjectPtr<ARougeEnemy>, FThunderCharge> ThunderCharges;
	float ThunderCooldowns[3] = {};
	float ThunderCombatTime = 0.f;
	float ThunderParalyzeTime = 0.f;
	float ThunderAftermathTime = 0.f;
	float ThunderRodPause = 0.f;
	float ThunderExtTimer = 0.f;
	float ThunderGroundTimer = 0.f;
	float ThunderDrainTimer = 0.f;
	float ThunderGuardTimer = 0.f;
	float ThunderMarkerTimer = 0.f;
	bool bThunderRodUsed = false;
	bool bThunderRodStormBonus = false;
	bool bThunderOverloadBonus = false;
	bool bThunderReloadFirstShot = false;
	bool bThunderWasWarning = false;

	bool IsThunderSkillId(FName SkillId) const;
	int32 ThunderLevel(FName SkillId) const { return Run.GetSkillLevel(SkillId); }
	void ResetThunderEncounter();
	void TickThunder(float DeltaSeconds);
	int32 GetThunderCharges(const ARougeEnemy* Enemy) const;
	void AddThunderCharge(ARougeEnemy* Enemy, int32 Amount);
	void ConsumeThunderCharge(ARougeEnemy* Enemy);
	int32 CalcThunderDamage(float Pct, float OverloadMult, float OneTimeMult) const;
	TArray<ARougeEnemy*> FindThunderEnemiesInRadius(const FVector& Center, float Radius, bool bRequireLineOfSight) const;
	ARougeEnemy* PickThunderBounce(const ARougeEnemy* From, float Range, const FThunderStrikeCtx& Ctx) const;
	void PrepareThunderEvent(FThunderStrikeCtx& Ctx, bool bAllowExt);
	bool DealThunderDamage(ARougeEnemy* Enemy, int32 Damage, bool bDerived, FThunderStrikeCtx& Ctx, bool bHadChargeBefore = false);
	void DetonateThunder(ARougeEnemy* Enemy, int32 Charges, FThunderStrikeCtx& Ctx);
	void ExecuteThunderBolts(TArray<FThunderBolt>& Bolts, FThunderStrikeCtx& Ctx);
	void FinishThunderEvent(FThunderStrikeCtx& Ctx, float BaseOverload);
	void ThunderOnDirectKill(const FVector& DeathLoc, bool bHadCharge, int32 ScatterDepth);
	void ThunderTriggerScatter(const FVector& From, int32 Depth);
	void ThunderOnPistolHit(ARougeEnemy* Enemy, int32& Damage);
	void ThunderOnReload();
	void ThunderOnPlayerDamaged(int32& Amount);
	void AddThunderOverload(float Delta);
	void ResolveThunderOverload();
	void TriggerThunderFatal();
	bool ThunderVentOverload(float Amount);
	void CastThunderStrike(int32 Lv, const FVector& Start, const FVector& Direction);
	void CastThunderRing(int32 Lv);
	void CastThunderStorm(int32 Lv);

	bool IsWindSkillId(FName SkillId) const;
	int32 WindLevel(FName SkillId) const { return Run.GetSkillLevel(SkillId); }
	void ResetWindEncounter();
	void TickWind(float DeltaSeconds);
	void ApplyWindKnifeOnHit(ARougeEnemy* Enemy, int32& Damage, const FVector& Dir, bool bSwingPrimary = true);
	void WindOnKnifeKill();
	void WindOnPistolHit(ARougeEnemy* Enemy);
	void WindOnReload();
	void WindOnPlayerDamaged(int32& Amount);
	void DealWindDamage(ARougeEnemy* Enemy, int32 Damage, const FVector& Direction, float KnockbackOverride, float KillHeal = 0.f, bool bCountsAsBodyKill = false);
	void HealPlayer(float Amount);
	int32 GetWindBodyKillHeal() const;
	void AddWindIntent(float Amount);
	void UpdatePlayerMaxWalkSpeed();
	float GetWindWindupFactor() const;
	float ComputeWindRecovery(float Base) const;
	void FinishWindDash();
	/** 踏风步期间关闭/恢复玩家胶囊对 Pawn（敌人）的阻挡，使冲刺可穿过敌群 */
	void SetWindDashPassThrough(bool bPass);
	TArray<ARougeEnemy*> FindWindEnemiesInRadius(const FVector& Center, float Radius, bool bRequireLineOfSight) const;
	// Lift markers in the playable lobby define the two independent E zones.
	TWeakObjectPtr<class AGreyboxBlock> LiftCab;
	TWeakObjectPtr<class AGreyboxBlock> LiftCall;
	TWeakObjectPtr<AActor> LiftDoors[2];
	FVector ClosedDoorCenters[2];
	float DoorProgress = 0.f;
	bool bOpenLift = false;
	bool bLeavingCab = false;
	bool bDeparting = false;
	void TickInteraction(float DeltaSeconds);
	void UpdateLiftDoors(float DeltaSeconds);
	void EnterLiftArrival();
	void AdvanceFloor();
	FString InteractionPrompt;

	// ---- 三选一 · 替换选丢弃 ----
	bool bReplacePickPending = false;
	FName PendingReplaceSkillId;

	// ---- 提示文字 ----
	FString HintMessage;
	float HintTimeLeft = 0.f;
	FString ShopMessage;
	FString AffixMessage;
	/** 本次阵亡是否由风险达到致命值触发（用于结算界面区分标题） */
	bool bRiskFatalDeath = false;
	/** 警告反馈只提示一次，避免每帧刷屏 */
	bool bRiskWarningNotified = false;

	// ---- 场地锚点（优先从关卡中带标签的方块读取；读不到用 M1 布局默认值） ----
	FVector SpawnPoints[3] = { FVector(650.f, 380.f, 0.f), FVector(-100.f, -500.f, 0.f), FVector(-450.f, 470.f, 0.f) };
	FVector2D ShopZoneCenter = FVector2D(1050.f, 0.f);
	FVector2D ShopZoneHalf = FVector2D(250.f, 250.f);
};
