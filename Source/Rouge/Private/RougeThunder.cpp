// 《余烬回路》M5.5 ARCH_02 惊雷使：电荷 / 感电引爆 / 过载风险线（雷殛）的原生实现。
#include "RougeGameMode.h"

#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "RougeEnemy.h"
#include "RougeFeedback.h"

namespace
{
	const FName StrikeSkill(TEXT("SKILL_02_00"));
	const FName RingSkill(TEXT("SKILL_02_01"));
	const FName StormSkill(TEXT("SKILL_02_02"));
	const FName PistolSkill(TEXT("WS_PISTOL"));
	const FName ChainSkill(TEXT("WS_CHAIN"));
	const FName ScatterSkill(TEXT("WS_SCATTER"));
	const FName GuardSkill(TEXT("WS_THUNDER_GUARD"));
	const FName OverloadSkill(TEXT("WS_OVERLOAD"));
	const FName ExtSkill(TEXT("WS_OVERLOAD_EXT"));
	const FName GroundSkill(TEXT("WS_GROUND"));
	const FName DrainSkill(TEXT("WS_DRAIN"));
	const FName RodSkill(TEXT("WS_ROD"));
	const FName ThunderArch(TEXT("ARCH_02"));
	const FName RiskId(TEXT("RISK_02"));
}

bool ARougeGameMode::IsThunderSkillId(FName SkillId) const
{
	const FSkillRow* Row = Core.FindSkill(SkillId);
	return Row && Row->ArchetypeId == ThunderArch;
}

bool ARougeGameMode::HasThunderSkill() const
{
	for (const FRougeOwnedSkill& Owned : Run.Library)
	{
		if (IsThunderSkillId(Owned.SkillId))
		{
			return true;
		}
	}
	return false;
}

void ARougeGameMode::ResetThunderEncounter()
{
	ThunderCharges.Reset();
	for (float& Cooldown : ThunderCooldowns)
	{
		Cooldown = 0.f;
	}
	ThunderCombatTime = 0.f;
	ThunderParalyzeTime = 0.f;
	ThunderAftermathTime = 0.f;
	ThunderRodPause = 0.f;
	ThunderExtTimer = 0.f;
	ThunderGroundTimer = 0.f;
	ThunderDrainTimer = 0.f;
	ThunderGuardTimer = 0.f;
	ThunderMarkerTimer = 0.f;
	bThunderRodUsed = false;
	bThunderRodStormBonus = false;
	bThunderOverloadBonus = false;
	bThunderReloadFirstShot = false;
	bThunderWasWarning = false;
}

int32 ARougeGameMode::GetThunderCharges(const ARougeEnemy* Enemy) const
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
	{
		return 0;
	}
	const FThunderCharge* Charge = ThunderCharges.Find(const_cast<ARougeEnemy*>(Enemy));
	if (!Charge || Charge->Time <= 0.f)
	{
		return 0;
	}
	return FMath::Clamp(Charge->Stacks, 0, FMath::Max(1, Core.Tuning.ThunderChargeMax));
}

void ARougeGameMode::AddThunderCharge(ARougeEnemy* Enemy, int32 Amount)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Amount <= 0)
	{
		return;
	}
	FThunderCharge& Charge = ThunderCharges.FindOrAdd(Enemy);
	Charge.Stacks = FMath::Min(Charge.Stacks + Amount, FMath::Max(1, Core.Tuning.ThunderChargeMax));
	Charge.Time = Core.Tuning.ThunderChargeDuration;
}

void ARougeGameMode::ConsumeThunderCharge(ARougeEnemy* Enemy)
{
	ThunderCharges.Remove(Enemy);
}

float ARougeGameMode::GetThunderOverloadMult() const
{
	const int32 Lv = Run.GetSkillLevel(OverloadSkill);
	if (Lv <= 0 || ThunderAftermathTime > 0.f)
	{
		return 1.f;
	}
	const auto& T = Core.Tuning;
	const int32 Tier = FMath::Clamp(FMath::FloorToInt(Run.RiskValue / 20.f), 0, 5);
	const float Per = Lv >= 2 ? T.ThunderOverloadBonusPer20Pct2 : T.ThunderOverloadBonusPer20Pct1;
	return 1.f + Tier * Per;
}

int32 ARougeGameMode::CalcThunderDamage(float Pct, float OverloadMult, float OneTimeMult) const
{
	const float Raw = Run.GetPistolDamage() * Pct * OverloadMult * OneTimeMult;
	return FMath::Max(1, FMath::RoundToInt(Raw));
}

TArray<ARougeEnemy*> ARougeGameMode::FindThunderEnemiesInRadius(const FVector& Center, float Radius, bool bRequireLineOfSight) const
{
	TArray<ARougeEnemy*> Result;
	if (!GetWorld())
	{
		return Result;
	}
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	const float Reach = Radius + Core.Tuning.EnemyCapsuleRadius;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			continue;
		}
		if (FVector::Dist2D(Center, Enemy->GetActorLocation()) > Reach)
		{
			continue;
		}
		if (bRequireLineOfSight)
		{
			FHitResult Block;
			if (GetWorld()->LineTraceSingleByChannel(Block, Center, Enemy->GetActorLocation(), ECC_Visibility, Params) && Block.GetActor() != Enemy)
			{
				continue;
			}
		}
		Result.Add(Enemy);
	}
	return Result;
}

ARougeEnemy* ARougeGameMode::PickThunderBounce(const ARougeEnemy* From, float Range, const FThunderStrikeCtx& Ctx) const
{
	if (!IsValid(From) || From->GetHP() <= 0)
	{
		return nullptr;
	}
	ARougeEnemy* Best = nullptr;
	float BestDist = Range + Core.Tuning.EnemyCapsuleRadius + 1.f;
	const FVector FromLoc = From->GetActorLocation();
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Enemy == From)
		{
			continue;
		}
		if (Ctx.Bounced.Contains(Enemy) || Ctx.Detonated.Contains(Enemy))
		{
			continue;
		}
		if (GetThunderCharges(Enemy) <= 0)
		{
			continue;
		}
		const float Dist = FVector::Dist2D(FromLoc, Enemy->GetActorLocation());
		if (Dist > Range + Core.Tuning.EnemyCapsuleRadius)
		{
			continue;
		}
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Enemy;
		}
	}
	return Best;
}

void ARougeGameMode::PrepareThunderEvent(FThunderStrikeCtx& Ctx, bool bAllowExt)
{
	const auto& T = Core.Tuning;
	Ctx = FThunderStrikeCtx();
	Ctx.OverloadMult = GetThunderOverloadMult();
	Ctx.ChainRange = T.ThunderChainRange;
	const int32 ExtLv = ThunderLevel(ExtSkill);
	if (bAllowExt && ExtLv > 0 && ThunderExtTimer <= 0.f)
	{
		Ctx.OneTimeMult = 1.f + T.ThunderExtBonusPct;
		Ctx.ExtExtraBounce = FMath::Max(0, T.ThunderExtExtraBounce);
		Ctx.BounceStun = ExtLv >= 3 ? T.ThunderExtStun : 0.f;
		ThunderExtTimer = ExtLv >= 2 ? T.ThunderExtCooldownUp : T.ThunderExtCooldown;
	}
}

bool ARougeGameMode::DealThunderDamage(ARougeEnemy* Enemy, int32 Damage, bool bDerived, FThunderStrikeCtx& Ctx, bool bHadChargeBefore)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Damage <= 0)
	{
		return false;
	}
	const bool bWillKill = Enemy->GetHP() <= Damage;
	const bool bWasChargedInEvent = Ctx.Charged.Contains(Enemy);
	const FVector DeathLoc = Enemy->GetActorLocation();
	{
		TGuardValue<bool> Guard(bApplyingSkillDamage, true);
		// 雷伤不产生击退（派生伤害 Direction 给零向量，击退覆盖 0）
		Enemy->ApplyHit(Damage, FVector::ZeroVector, 0.f);
	}
	if (IsValid(Enemy) && Enemy->GetHP() > 0)
	{
		Enemy->PauseFromHeat(Core.Tuning.HitStun);
	}
	if (bWillKill)
	{
		if (Ctx.bStormCast && bWasChargedInEvent)
		{
			++Ctx.StormKills;
		}
		if (!bDerived)
		{
			ThunderOnDirectKill(DeathLoc, bHadChargeBefore, Ctx.ScatterDepth);
		}
	}
	return bWillKill;
}

void ARougeGameMode::DetonateThunder(ARougeEnemy* Enemy, int32 Charges, FThunderStrikeCtx& Ctx)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Charges <= 0 || Ctx.Detonated.Contains(Enemy))
	{
		return;
	}
	const auto& T = Core.Tuning;
	Ctx.Detonated.Add(Enemy);
	++Ctx.Detonations;

	// 结算：消耗全部电荷 → 每层追加手枪伤害 20% × N，本次引爆基数 B
	const float BaseB = Run.GetPistolDamage() * T.ThunderDetonatePerStackPct * Charges * Ctx.OverloadMult * Ctx.OneTimeMult;
	const int32 AddDamage = FMath::Max(1, FMath::RoundToInt(BaseB));
	if (Feedback)
	{
		Feedback->ThunderArc(Enemy->GetActorLocation(), Enemy->GetActorLocation(), true);
	}
	DealThunderDamage(Enemy, AddDamage, true, Ctx, true);

	// 弹射：1 段基础 + 连锁导体 1 段 + 外援额外目标；弹射不消耗目标电荷，每名敌人每次事件至多被弹射一次，不成环
	const int32 ChainLv = ThunderLevel(ChainSkill);
	const float Decay = ChainLv >= 2 ? T.ThunderChainDecayUp : T.ThunderChainDecay;
	const int32 Segments = FMath::Max(0, T.ThunderChainCount) + (ChainLv >= 1 ? FMath::Max(0, T.ThunderChainExtraLink) : 0) + Ctx.ExtExtraBounce;
	ARougeEnemy* Prev = Enemy;
	float SegBase = BaseB;
	for (int32 Segment = 0; Segment < Segments; ++Segment)
	{
		if (!IsValid(Prev) || Prev->GetHP() <= 0)
		{
			break;
		}
		const float Range = Segment == 0 ? Ctx.ChainRange : T.ThunderChainRange;
		ARougeEnemy* Target = PickThunderBounce(Prev, Range, Ctx);
		if (!Target)
		{
			break;
		}
		Ctx.Bounced.Add(Target);
		const int32 BounceDamage = FMath::Max(1, FMath::RoundToInt(SegBase * Decay));
		const FVector PrevLoc = Prev->GetActorLocation();
		const FVector TargetLoc = Target->GetActorLocation();
		if (Feedback)
		{
			Feedback->ThunderArc(PrevLoc, TargetLoc, false);
		}
		const bool bBounceKilled = DealThunderDamage(Target, BounceDamage, true, Ctx, false);
		if (!bBounceKilled && IsValid(Target) && Target->GetHP() > 0)
		{
			if (ChainLv >= 3)
			{
				AddThunderCharge(Target, 1);
			}
			if (Ctx.BounceStun > 0.f)
			{
				Target->PauseFromHeat(Ctx.BounceStun);
			}
		}
		Prev = Target;
		SegBase *= Decay;
	}
}

void ARougeGameMode::ExecuteThunderBolts(TArray<FThunderBolt>& Bolts, FThunderStrikeCtx& Ctx)
{
	// Phase A：快照命中前电荷；带电者登记并清空，未带电者按文本 +1 层（全部清空/加层完成后再结算）
	for (FThunderBolt& Bolt : Bolts)
	{
		Bolt.bCharged = false;
		Bolt.Charges = 0;
		Bolt.bKilledByPrimary = false;
		if (!IsValid(Bolt.Enemy) || Bolt.Enemy->GetHP() <= 0)
		{
			continue;
		}
		Bolt.Location = Bolt.Enemy->GetActorLocation();
		const int32 Charges = GetThunderCharges(Bolt.Enemy);
		if (Charges > 0)
		{
			Bolt.bCharged = true;
			Bolt.Charges = Charges;
			Ctx.Charged.Add(Bolt.Enemy);
			ConsumeThunderCharge(Bolt.Enemy);
		}
		else if (Bolt.bAddChargeIfUncharged)
		{
			AddThunderCharge(Bolt.Enemy, 1);
		}
	}
	// Phase B：主雷伤害
	for (FThunderBolt& Bolt : Bolts)
	{
		if (!IsValid(Bolt.Enemy) || Bolt.Enemy->GetHP() <= 0)
		{
			continue;
		}
		if (Feedback)
		{
			Feedback->ThunderBolt(Bolt.Location);
		}
		Bolt.bKilledByPrimary = DealThunderDamage(Bolt.Enemy, Bolt.BaseDamage, false, Ctx, Bolt.bCharged);
	}
	// Phase C：引爆（只对仍存活且命中前带电的目标）
	for (FThunderBolt& Bolt : Bolts)
	{
		if (Bolt.bCharged && Bolt.Charges > 0 && IsValid(Bolt.Enemy) && Bolt.Enemy->GetHP() > 0)
		{
			DetonateThunder(Bolt.Enemy, Bolt.Charges, Ctx);
		}
	}
}

void ARougeGameMode::FinishThunderEvent(FThunderStrikeCtx& Ctx, float BaseOverload)
{
	if (Ctx.bNoOverloadGain || ThunderLevel(OverloadSkill) <= 0)
	{
		return;
	}
	const float Gain = BaseOverload + Ctx.Detonations * Core.Tuning.ThunderOverloadPerDetonate;
	AddThunderOverload(Gain);
}

void ARougeGameMode::ThunderOnDirectKill(const FVector& DeathLoc, bool bHadCharge, int32 ScatterDepth)
{
	if (!bHadCharge)
	{
		return;
	}
	const auto& T = Core.Tuning;

	// 静电引流：亲手击杀带电敌人泄放过载（内部冷却 1 秒）
	const int32 DrainLv = ThunderLevel(DrainSkill);
	if (DrainLv > 0 && ThunderDrainTimer <= 0.f)
	{
		ThunderDrainTimer = T.ThunderDrainCooldown;
		ThunderVentOverload(DrainLv >= 2 ? T.ThunderDrainVent2 : T.ThunderDrainVent1);
		if (DrainLv >= 3)
		{
			ARougeEnemy* Nearest = nullptr;
			float BestDist = T.ThunderDrainRadius + T.EnemyCapsuleRadius + 1.f;
			for (ARougeEnemy* Enemy : ActiveEnemies)
			{
				if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || GetThunderCharges(Enemy) > 0)
				{
					continue;
				}
				const float Dist = FVector::Dist2D(DeathLoc, Enemy->GetActorLocation());
				if (Dist <= T.ThunderDrainRadius + T.EnemyCapsuleRadius && Dist < BestDist)
				{
					BestDist = Dist;
					Nearest = Enemy;
				}
			}
			if (Nearest)
			{
				AddThunderCharge(Nearest, 1);
			}
		}
	}

	// 散雷：亲手击杀带电敌人时向附近敌人落小雷；3 级允许被散雷击杀者再触发 1 次（不递归）
	const int32 ScatterLv = ThunderLevel(ScatterSkill);
	if (ScatterLv > 0)
	{
		const bool bDepthAllowed = ScatterLv >= 3 ? (ScatterDepth < 1) : (ScatterDepth == 0);
		if (bDepthAllowed)
		{
			ThunderTriggerScatter(DeathLoc, ScatterDepth + 1);
		}
	}
}

void ARougeGameMode::ThunderTriggerScatter(const FVector& From, int32 Depth)
{
	const int32 Lv = ThunderLevel(ScatterSkill);
	if (Lv <= 0)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const int32 MaxTargets = Lv >= 2 ? FMath::Max(1, T.ThunderScatterTargets2) : 1;
	TArray<ARougeEnemy*> Pool;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			continue;
		}
		if (FVector::Dist2D(From, Enemy->GetActorLocation()) <= T.ThunderScatterRadius + T.EnemyCapsuleRadius)
		{
			Pool.Add(Enemy);
		}
	}
	if (Pool.Num() == 0)
	{
		return;
	}
	Pool.Sort([&From](const ARougeEnemy& A, const ARougeEnemy& B)
	{
		return FVector::DistSquared2D(From, A.GetActorLocation()) < FVector::DistSquared2D(From, B.GetActorLocation());
	});
	FThunderStrikeCtx Ctx;
	PrepareThunderEvent(Ctx, false);
	Ctx.ScatterDepth = Depth;
	const float Pct = Lv >= 2 ? T.ThunderScatterPct2 : T.ThunderScatterPct1;
	const int32 Damage = CalcThunderDamage(Pct, Ctx.OverloadMult, Ctx.OneTimeMult);
	TArray<FThunderBolt> Bolts;
	for (int32 i = 0; i < Pool.Num() && i < MaxTargets; ++i)
	{
		FThunderBolt Bolt;
		Bolt.Enemy = Pool[i];
		Bolt.BaseDamage = Damage;
		Bolt.bAddChargeIfUncharged = true;
		Bolts.Add(Bolt);
	}
	ExecuteThunderBolts(Bolts, Ctx);
	FinishThunderEvent(Ctx, 0.f);
}

void ARougeGameMode::AddThunderOverload(float Delta)
{
	if (Delta <= 0.f || ThunderLevel(OverloadSkill) <= 0 || Run.ActiveRiskLineId != RiskId)
	{
		return;
	}
	if (ThunderAftermathTime > 0.f || ThunderRodPause > 0.f)
	{
		return;
	}
	const auto& T = Core.Tuning;
	float Gain = Delta;
	if (ThunderLevel(OverloadSkill) >= 2)
	{
		Gain *= 1.f - T.ThunderOverloadGainCut;
	}
	Run.AddRisk(Gain);
	ThunderCombatTime = 0.f;
	ResolveThunderOverload();
}

void ARougeGameMode::ResolveThunderOverload()
{
	if (Run.ActiveRiskLineId != RiskId)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const int32 RodLv = ThunderLevel(RodSkill);
	if (RodLv > 0 && !bThunderRodUsed && Run.RiskValue >= T.ThunderRodTrigger)
	{
		bThunderRodUsed = true;
		Run.RiskValue = RodLv >= 3 ? T.ThunderRodDrop3 : (RodLv >= 2 ? T.ThunderRodDrop2 : T.ThunderRodDrop1);
		ThunderRodPause = RodLv >= 3 ? T.ThunderRodPause3 : (RodLv >= 2 ? T.ThunderRodPause2 : T.ThunderRodPause1);
		if (RodLv >= 3)
		{
			bThunderRodStormBonus = true;
		}
		bThunderWasWarning = false;
		SetHint(TEXT("避雷针引雷入地：过载泄放，暂时不再增长"), 2.5f);
		if (Feedback)
		{
			if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				Feedback->ThunderFatal(Player->GetActorLocation());
			}
		}
		return;
	}
	if (Run.IsRiskFatal())
	{
		TriggerThunderFatal();
	}
}

void ARougeGameMode::TriggerThunderFatal()
{
	if (Phase == ERougePhase::GameOver)
	{
		return;
	}
	const auto& T = Core.Tuning;
	ThunderParalyzeTime = T.ThunderFatalParalyzeTime;
	ThunderAftermathTime = T.ThunderFatalAftermath;
	Run.RiskValue = 0.f;
	bThunderWasWarning = false;
	SetHint(TEXT("雷殛！麻痹 2 秒、自伤 20、过载清零（不回档）"), 3.f);
	if (Feedback)
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Feedback->ThunderFatal(Player->GetActorLocation());
		}
		Feedback->Sound(TEXT("Impact"), 0.7f);
	}
	if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		if (UCharacterMovementComponent* Movement = Player->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
			Movement->MaxWalkSpeed = 0.f;
		}
	}
	const int32 SelfDamage = FMath::Max(1, FMath::RoundToInt(T.ThunderFatalSelfDamage));
	DamageFlash = T.FeedbackTime;
	Run.TakePlayerDamage(SelfDamage);
	if (Run.IsPlayerDead())
	{
		// 自伤致死不额外触发风险回档：走常规死亡/重生流程
		HandlePlayerDeath(false);
		return;
	}
	RefreshUI();
}

bool ARougeGameMode::ThunderVentOverload(float Amount)
{
	if (Amount <= 0.f || ThunderLevel(OverloadSkill) <= 0)
	{
		return false;
	}
	const float Before = Run.RiskValue;
	const FRiskLineRow* Line = Run.GetActiveRiskLine();
	const float Warn = Line ? Line->WarningThreshold : 70.f;
	const bool bWasWarn = Before >= Warn;
	Run.RiskValue = FMath::Max(0.f, Before - Amount);
	if (Run.RiskValue < Before)
	{
		if (bWasWarn && Run.RiskValue < Warn)
		{
			if (ThunderLevel(OverloadSkill) >= 3 && ThunderAftermathTime <= 0.f)
			{
				bThunderOverloadBonus = true;
			}
			bThunderWasWarning = false;
		}
		return true;
	}
	return false;
}

// =====================================================================
// 命中钩子
// =====================================================================

void ARougeGameMode::ThunderOnPistolHit(ARougeEnemy* Enemy, int32& Damage)
{
	if (!HasThunderSkill() || !IsValid(Enemy) || Enemy->GetHP() <= 0)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const int32 PistolLv = ThunderLevel(PistolSkill);
	const int32 Before = GetThunderCharges(Enemy);
	if (PistolLv >= 2 && Before >= T.ThunderChargeMax)
	{
		Damage = FMath::Max(1, FMath::RoundToInt(Damage * (1.f + T.ThunderPistolMarkedBonusPct)));
	}
	int32 Add = FMath::Max(1, T.ThunderPistolCharge) + (PistolLv >= 1 ? FMath::Max(0, T.ThunderPistolExtraStack) : 0);
	if (bThunderReloadFirstShot && PistolLv >= 3)
	{
		// 换弹后首发命中：直接把目标电荷叠至满层（随后恢复普通 +2）
		ThunderCharges.Remove(Enemy);
		Add = FMath::Max(1, T.ThunderPistolReloadFullStack);
	}
	bThunderReloadFirstShot = false;
	AddThunderCharge(Enemy, Add);
	ThunderCombatTime = 0.f;
}

void ARougeGameMode::ThunderOnReload()
{
	if (!HasThunderSkill())
	{
		return;
	}
	const auto& T = Core.Tuning;
	if (ThunderLevel(PistolSkill) > 0)
	{
		bThunderReloadFirstShot = true;
	}
	// 接地线：完整换弹泄放过载（内部冷却 6 秒）
	const int32 GroundLv = ThunderLevel(GroundSkill);
	if (GroundLv > 0 && ThunderGroundTimer <= 0.f)
	{
		ThunderGroundTimer = T.ThunderGroundCooldown;
		ThunderVentOverload(GroundLv >= 2 ? T.ThunderGroundVent2 : T.ThunderGroundVent1);
		if (GroundLv >= 3)
		{
			if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				TArray<ARougeEnemy*> Visible = FindThunderEnemiesInRadius(Player->GetActorLocation(), T.ThunderGroundRadius, true);
				const FVector Loc = Player->GetActorLocation();
				Visible.Sort([&Loc](const ARougeEnemy& A, const ARougeEnemy& B)
				{
					return FVector::DistSquared2D(Loc, A.GetActorLocation()) < FVector::DistSquared2D(Loc, B.GetActorLocation());
				});
				const int32 Count = FMath::Min(Visible.Num(), FMath::Max(1, T.ThunderGroundTargets3));
				for (int32 i = 0; i < Count; ++i)
				{
					AddThunderCharge(Visible[i], 1);
				}
			}
		}
	}
}

void ARougeGameMode::ThunderOnPlayerDamaged(int32& Amount)
{
	if (Amount <= 0 || ThunderLevel(GuardSkill) <= 0 || ThunderGuardTimer > 0.f)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const int32 GuardLv = ThunderLevel(GuardSkill);
	const FVector Loc = Player->GetActorLocation();
	TArray<ARougeEnemy*> ChargedTargets;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && Enemy->GetHP() > 0 && GetThunderCharges(Enemy) > 0
			&& FVector::Dist2D(Loc, Enemy->GetActorLocation()) <= T.ThunderGuardRadius + T.EnemyCapsuleRadius)
		{
			ChargedTargets.Add(Enemy);
		}
	}
	if (ChargedTargets.Num() == 0)
	{
		if (GuardLv >= 3)
		{
			// 300 内没有带电敌人：给最近敌人 +1 层电荷并停顿 0.3 秒（仍占本次冷却）
			ARougeEnemy* Nearest = nullptr;
			float BestDist = 300.f + T.EnemyCapsuleRadius + 1.f;
			for (ARougeEnemy* Enemy : ActiveEnemies)
			{
				if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
				{
					continue;
				}
				const float Dist = FVector::Dist2D(Loc, Enemy->GetActorLocation());
				if (Dist <= 300.f + T.EnemyCapsuleRadius && Dist < BestDist)
				{
					BestDist = Dist;
					Nearest = Enemy;
				}
			}
			if (Nearest)
			{
				ThunderGuardTimer = T.ThunderGuardCooldown2;
				AddThunderCharge(Nearest, 1);
				Nearest->PauseFromHeat(T.ThunderGuardSlow);
			}
		}
		return;
	}
	ThunderGuardTimer = GuardLv >= 2 ? T.ThunderGuardCooldown2 : T.ThunderGuardCooldown1;
	FThunderStrikeCtx Ctx;
	PrepareThunderEvent(Ctx, false);
	const float Pct = GuardLv >= 2 ? T.ThunderGuardPct2 : T.ThunderGuardPct1;
	const int32 Damage = CalcThunderDamage(Pct, Ctx.OverloadMult, Ctx.OneTimeMult);
	TArray<FThunderBolt> Bolts;
	for (ARougeEnemy* Enemy : ChargedTargets)
	{
		FThunderBolt Bolt;
		Bolt.Enemy = Enemy;
		Bolt.BaseDamage = Damage;
		Bolts.Add(Bolt);
	}
	ExecuteThunderBolts(Bolts, Ctx);
	FinishThunderEvent(Ctx, 0.f);
}

// =====================================================================
// 三个主动：Q 引雷 / F 雷环 / G 万雷
// =====================================================================

void ARougeGameMode::UseThunderSkill(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot >= 3 || !Core.bValid)
	{
		return;
	}
	if (ThunderParalyzeTime > 0.f)
	{
		return;
	}
	const FName Ids[] = {StrikeSkill, RingSkill, StormSkill};
	const int32 Lv = ThunderLevel(Ids[Slot]);
	if (Lv <= 0 || ThunderCooldowns[Slot] > 0.f)
	{
		return;
	}
	if (Slot == 0)
	{
		CastThunderStrike(Lv, Start, Direction);
	}
	else if (Slot == 1)
	{
		CastThunderRing(Lv);
	}
	else
	{
		CastThunderStorm(Lv);
	}
}

void ARougeGameMode::CastThunderStrike(int32 Lv, const FVector& Start, const FVector& Direction)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	FVector Fwd = Direction;
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	if (Fwd.IsNearlyZero())
	{
		return;
	}
	const auto& T = Core.Tuning;
	const FVector Origin = Player->GetActorLocation();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Player);
	// 对 1200 内瞄准方向（±50°）最近且无遮挡的敌人落雷
	ARougeEnemy* Target = nullptr;
	float BestDist = T.ThunderStrikeRange + 1.f;
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(50.f));
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			continue;
		}
		const FVector EnemyLoc = Enemy->GetActorLocation();
		const FVector To2D = FVector(EnemyLoc.X - Origin.X, EnemyLoc.Y - Origin.Y, 0.f);
		const float Dist = To2D.Size();
		if (Dist > T.ThunderStrikeRange || Dist > BestDist || Dist <= 1.f)
		{
			continue;
		}
		if (FVector::DotProduct(To2D / Dist, Fwd) < MinDot)
		{
			continue;
		}
		FHitResult Block;
		if (GetWorld()->LineTraceSingleByChannel(Block, Start, EnemyLoc, ECC_Visibility, Params) && Block.GetActor() != Enemy)
		{
			continue;
		}
		BestDist = Dist;
		Target = Enemy;
	}
	if (!Target)
	{
		SetHint(TEXT("引雷：没有合法目标"), 1.2f);
		return;
	}
	ThunderCooldowns[0] = T.ThunderStrikeCooldown;
	ThunderCombatTime = 0.f;

	FThunderStrikeCtx Ctx;
	PrepareThunderEvent(Ctx, true);
	if (bThunderOverloadBonus && ThunderAftermathTime <= 0.f)
	{
		bThunderOverloadBonus = false;
		Ctx.OneTimeMult *= T.ThunderFatalBonusMult;
		Ctx.bNoOverloadGain = true;
	}
	const float Pct = Lv >= 3 ? T.ThunderStrikeDamagePctMax : (Lv >= 2 ? T.ThunderStrikeDamagePctUp : T.ThunderStrikeDamagePct);
	const int32 MainDamage = CalcThunderDamage(Pct, Ctx.OverloadMult, Ctx.OneTimeMult);
	const int32 TargetPreCharges = GetThunderCharges(Target);
	const FVector TargetLoc = Target->GetActorLocation();
	if (Feedback)
	{
		Feedback->Sound(TEXT("Slash"), 0.62f);
	}
	TArray<FThunderBolt> Bolts;
	{
		FThunderBolt Bolt;
		Bolt.Enemy = Target;
		Bolt.BaseDamage = MainDamage;
		Bolt.bAddChargeIfUncharged = true;
		Bolts.Add(Bolt);
	}
	ExecuteThunderBolts(Bolts, Ctx);

	// 2 级：主雷落点 150 内另一名敌人受 50% 派生小雷并 +1 层电荷（优先未带电；小雷不引爆）
	if (Lv >= 2)
	{
		TArray<ARougeEnemy*> Others = FindThunderEnemiesInRadius(TargetLoc, T.ThunderStrikeSplashRadius, true);
		Others.Remove(Target);
		ARougeEnemy* Chosen = nullptr;
		for (ARougeEnemy* Other : Others)
		{
			if (GetThunderCharges(Other) <= 0)
			{
				Chosen = Other;
				break;
			}
		}
		if (!Chosen && Others.Num() > 0)
		{
			Chosen = Others[0];
		}
		if (Chosen)
		{
			const int32 Splash = FMath::Max(1, FMath::RoundToInt(MainDamage * T.ThunderStrikeSplashPct));
			DealThunderDamage(Chosen, Splash, true, Ctx, false);
			if (IsValid(Chosen) && Chosen->GetHP() > 0)
			{
				AddThunderCharge(Chosen, 1);
			}
		}
	}
	// 3 级：主雷引爆 3 层目标时，向 200 内所有其他带电敌人各弹射一道 50% 派生小雷
	if (Lv >= 3 && TargetPreCharges >= T.ThunderChargeMax)
	{
		const int32 Splash = FMath::Max(1, FMath::RoundToInt(MainDamage * T.ThunderStrikeFullSplashPct));
		for (ARougeEnemy* Other : FindThunderEnemiesInRadius(TargetLoc, T.ThunderStrikeFullSplashRadius, true))
		{
			if (Other == Target || GetThunderCharges(Other) <= 0)
			{
				continue;
			}
			if (Feedback)
			{
				Feedback->ThunderArc(TargetLoc, Other->GetActorLocation(), false);
			}
			DealThunderDamage(Other, Splash, true, Ctx, false);
		}
	}
	FinishThunderEvent(Ctx, T.ThunderOverloadPerStrike);
}

void ARougeGameMode::CastThunderRing(int32 Lv)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const FVector Origin = Player->GetActorLocation();
	const float Radius = Lv >= 2 ? T.ThunderRingRadiusUp : T.ThunderRingRadius;
	const TArray<ARougeEnemy*> Targets = FindThunderEnemiesInRadius(Origin, Radius, false);
	if (Targets.Num() == 0)
	{
		SetHint(TEXT("雷环：范围内没有敌人"), 1.2f);
		return;
	}
	ThunderCooldowns[1] = T.ThunderRingCooldown;
	ThunderCombatTime = 0.f;
	FThunderStrikeCtx Ctx;
	PrepareThunderEvent(Ctx, true);
	if (Lv >= 2)
	{
		Ctx.ChainRange = T.ThunderRingChainRangeUp;
	}
	const float Pct = Lv >= 2 ? T.ThunderRingDamagePctUp : T.ThunderRingDamagePct;
	const int32 BaseDamage = CalcThunderDamage(Pct, Ctx.OverloadMult, Ctx.OneTimeMult);
	TArray<FThunderBolt> Bolts;
	for (ARougeEnemy* Enemy : Targets)
	{
		FThunderBolt Bolt;
		Bolt.Enemy = Enemy;
		Bolt.BaseDamage = BaseDamage;
		Bolt.bAddChargeIfUncharged = true;
		Bolts.Add(Bolt);
	}
	if (Feedback)
	{
		Feedback->Sound(TEXT("Slash"), 0.55f);
		Feedback->ThunderRing(Origin, Radius);
	}
	ExecuteThunderBolts(Bolts, Ctx);
	// 3 级：被雷环直接击杀的带电敌人爆成雷球，对 200 内其他敌人再放电 50% 派生雷伤（不引爆、不叠层）
	if (Lv >= 3)
	{
		const int32 OrbDamage = FMath::Max(1, FMath::RoundToInt(BaseDamage * T.ThunderRingOrbPct));
		for (const FThunderBolt& Bolt : Bolts)
		{
			if (!Bolt.bCharged || !Bolt.bKilledByPrimary)
			{
				continue;
			}
			for (ARougeEnemy* Other : FindThunderEnemiesInRadius(Bolt.Location, T.ThunderRingOrbRadius, true))
			{
				if (Feedback)
				{
					Feedback->ThunderArc(Bolt.Location, Other->GetActorLocation(), false);
				}
				DealThunderDamage(Other, OrbDamage, true, Ctx, false);
			}
		}
	}
	FinishThunderEvent(Ctx, T.ThunderOverloadPerRing);
}

void ARougeGameMode::CastThunderStorm(int32 Lv)
{
	const auto& T = Core.Tuning;
	struct FStormCandidate { ARougeEnemy* Enemy; bool bCharged; };
	TArray<FStormCandidate> Cands;
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			continue;
		}
		const bool bCharged = GetThunderCharges(Enemy) > 0;
		if (bCharged || Lv >= 2)
		{
			Cands.Add({Enemy, bCharged});
		}
	}
	if (Cands.Num() == 0)
	{
		SetHint(TEXT("万雷：场上没有可落雷的敌人"), 1.2f);
		return;
	}
	ThunderCooldowns[2] = T.ThunderStormCooldown;
	ThunderCombatTime = 0.f;
	FThunderStrikeCtx Ctx;
	PrepareThunderEvent(Ctx, true);
	if (bThunderRodStormBonus)
	{
		bThunderRodStormBonus = false;
		Ctx.OneTimeMult *= 1.f + T.ThunderRodStormBonusPct;
		Ctx.bNoOverloadGain = true;
	}
	Ctx.bStormCast = true;
	const float MainPct = Lv >= 2 ? T.ThunderStormDamagePctUp : T.ThunderStormDamagePct;
	const int32 MainDamage = CalcThunderDamage(MainPct, Ctx.OverloadMult, Ctx.OneTimeMult);
	const int32 WeakDamage = CalcThunderDamage(T.ThunderStormWeakPct, Ctx.OverloadMult, Ctx.OneTimeMult);
	TArray<FThunderBolt> Bolts;
	for (const FStormCandidate& Cand : Cands)
	{
		FThunderBolt Bolt;
		Bolt.Enemy = Cand.Enemy;
		if (Cand.bCharged)
		{
			Bolt.BaseDamage = MainDamage;
		}
		else
		{
			// 2 级：未带电敌人各落一道 40% 小雷并 +1 层电荷（小雷目标未带电，不引爆）
			Bolt.BaseDamage = WeakDamage;
			Bolt.bAddChargeIfUncharged = true;
		}
		Bolts.Add(Bolt);
	}
	if (Feedback)
	{
		Feedback->Sound(TEXT("Slash"), 0.5f);
	}
	ExecuteThunderBolts(Bolts, Ctx);
	if (Lv >= 3 && Ctx.StormKills > 0)
	{
		const float Refund = FMath::Min(Ctx.StormKills * T.ThunderStormKillRefund, T.ThunderStormRefundCap);
		ThunderCooldowns[2] = FMath::Max(0.f, ThunderCooldowns[2] - Refund);
	}
	const float BoltOverload = FMath::Min(Bolts.Num() * T.ThunderOverloadPerStormBolt, T.ThunderOverloadStormCap);
	FinishThunderEvent(Ctx, BoltOverload);
}

// =====================================================================
// 每帧：冷却 / 电荷计时 / 过载衰减 / 麻痹 / 余悸 / 电荷标记
// =====================================================================

void ARougeGameMode::TickThunder(float DeltaSeconds)
{
	const auto& T = Core.Tuning;
	for (float& Cooldown : ThunderCooldowns)
	{
		Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	}
	ThunderExtTimer = FMath::Max(0.f, ThunderExtTimer - DeltaSeconds);
	ThunderGroundTimer = FMath::Max(0.f, ThunderGroundTimer - DeltaSeconds);
	ThunderDrainTimer = FMath::Max(0.f, ThunderDrainTimer - DeltaSeconds);
	ThunderGuardTimer = FMath::Max(0.f, ThunderGuardTimer - DeltaSeconds);
	ThunderRodPause = FMath::Max(0.f, ThunderRodPause - DeltaSeconds);
	if (ThunderParalyzeTime > 0.f)
	{
		ThunderParalyzeTime = FMath::Max(0.f, ThunderParalyzeTime - DeltaSeconds);
		if (ThunderParalyzeTime <= 0.f)
		{
			SetHint(TEXT("麻痹解除"), 1.2f);
		}
	}
	if (ThunderAftermathTime > 0.f)
	{
		ThunderAftermathTime = FMath::Max(0.f, ThunderAftermathTime - DeltaSeconds);
		if (ThunderAftermathTime <= 0.f)
		{
			SetHint(TEXT("余悸消退"), 1.2f);
		}
	}

	// 电荷过期 / 目标失效清理
	bool bAnyCharged = false;
	for (auto It = ThunderCharges.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().Time -= DeltaSeconds;
		if (It.Value().Time <= 0.f || It.Value().Stacks <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		bAnyCharged = true;
	}

	// 引雷入体 3 级：过载从警戒（≥70）泄放回安全区（<70）后获得一次强化；过载自然衰减
	if (ThunderLevel(OverloadSkill) > 0 && Run.ActiveRiskLineId == RiskId)
	{
		const FRiskLineRow* Line = Run.GetActiveRiskLine();
		const float WarnThreshold = Line ? Line->WarningThreshold : 70.f;
		const bool bWarn = Run.RiskValue >= WarnThreshold;
		if (ThunderAftermathTime <= 0.f)
		{
			if (bThunderWasWarning && !bWarn && ThunderLevel(OverloadSkill) >= 3)
			{
				bThunderOverloadBonus = true;
			}
			bThunderWasWarning = bWarn;
			if (ThunderRodPause <= 0.f && Run.RiskValue > 0.f)
			{
				ThunderCombatTime += DeltaSeconds;
				if (ThunderCombatTime >= T.ThunderOverloadDecayDelay)
				{
					Run.RiskValue = FMath::Max(0.f, Run.RiskValue - T.ThunderOverloadDecayRate * DeltaSeconds);
					const bool bNowWarn = Run.RiskValue >= WarnThreshold;
					if (bThunderWasWarning && !bNowWarn && ThunderLevel(OverloadSkill) >= 3)
					{
						bThunderOverloadBonus = true;
					}
					bThunderWasWarning = bNowWarn;
				}
			}
		}
		else
		{
			bThunderWasWarning = false;
		}
	}

	// 电荷标记（敌人头顶小方块，约每 0.12 秒刷新一次）
	ThunderMarkerTimer -= DeltaSeconds;
	if (Feedback && bAnyCharged && ThunderMarkerTimer <= 0.f)
	{
		ThunderMarkerTimer = 0.12f;
		for (const auto& Pair : ThunderCharges)
		{
			if (const ARougeEnemy* Enemy = Pair.Key.Get())
			{
				if (IsValid(Enemy) && Enemy->GetHP() > 0 && Pair.Value.Time > 0.f)
				{
					Feedback->ThunderMarker(Enemy->GetActorLocation() + FVector(0.f, 0.f, 82.f));
				}
			}
		}
	}

	UpdatePlayerMaxWalkSpeed();
}

// =====================================================================
// HUD 与调试
// =====================================================================

FString ARougeGameMode::GetThunderStatus() const
{
	if (!HasThunderSkill())
	{
		return FString();
	}
	int32 ChargedCount = 0;
	for (const auto& Pair : ThunderCharges)
	{
		const ARougeEnemy* Enemy = Pair.Key.Get();
		if (IsValid(Enemy) && Enemy->GetHP() > 0 && Pair.Value.Time > 0.f && Pair.Value.Stacks > 0)
		{
			++ChargedCount;
		}
	}
	const int32 Lv = ThunderLevel(OverloadSkill);
	FString Status = FString::Printf(TEXT("惊雷 ｜ 电荷 %d 目标"), ChargedCount);
	if (Lv > 0)
	{
		const TCHAR* State = ThunderParalyzeTime > 0.f ? TEXT("雷殛·麻痹")
			: (ThunderAftermathTime > 0.f ? TEXT("余悸") : (Run.IsRiskWarning() ? TEXT("警戒") : TEXT("安全")));
		const float Bonus = (GetThunderOverloadMult() - 1.f) * 100.f;
		Status += FString::Printf(TEXT(" ｜ 过载 %.0f/100（%s）雷伤 +%.0f%%"), Run.RiskValue, State, Bonus);
	}
	else
	{
		Status += TEXT(" ｜ 过载未启用（需引雷入体）");
	}
	const auto Add = [&Status, this](FName Id, const TCHAR* Name, int32 Slot)
	{
		if (ThunderLevel(Id) <= 0)
		{
			return;
		}
		if (ThunderCooldowns[Slot] > 0.f)
		{
			Status += FString::Printf(TEXT(" ｜ %s %.0f秒"), Name, FMath::CeilToFloat(ThunderCooldowns[Slot]));
		}
		else
		{
			Status += FString::Printf(TEXT(" ｜ %s 就绪"), Name);
		}
	};
	Add(StrikeSkill, TEXT("Q 引雷"), 0);
	Add(RingSkill, TEXT("F 雷环"), 1);
	Add(StormSkill, TEXT("G 万雷"), 2);
	return Status;
}

void ARougeGameMode::RougeThunder()
{
	int32 ChargedCount = 0;
	for (const auto& Pair : ThunderCharges)
	{
		const ARougeEnemy* Enemy = Pair.Key.Get();
		if (IsValid(Enemy) && Enemy->GetHP() > 0)
		{
			++ChargedCount;
			LogLine(FString::Printf(TEXT("  电荷：%s HP %d ｜ %d 层 ｜ 剩余 %.1fs"),
				*Enemy->GetName(), Enemy->GetHP(), Pair.Value.Stacks, Pair.Value.Time));
		}
	}
	LogLine(FString::Printf(TEXT("惊雷使：电荷 %d 目标（上限 %d 层/%.0fs） ｜ 过载 %.1f/100 ｜ 增伤档 x%.2f"),
		ChargedCount, Core.Tuning.ThunderChargeMax, Core.Tuning.ThunderChargeDuration, Run.RiskValue, GetThunderOverloadMult()));
	LogLine(FString::Printf(TEXT("冷却：Q 引雷 %.1f ｜ F 雷环 %.1f ｜ G 万雷 %.1f ｜ 接地线 %.1f ｜ 静电引流 %.1f ｜ 静电回击 %.1f ｜ 余电瓶 %.1f"),
		ThunderCooldowns[0], ThunderCooldowns[1], ThunderCooldowns[2], ThunderGroundTimer, ThunderDrainTimer, ThunderGuardTimer, ThunderExtTimer));
	LogLine(FString::Printf(TEXT("状态：脱战 %.1fs ｜ 麻痹 %.1fs ｜ 余悸 %.1fs ｜ 避雷针停涨 %.1fs（已用 %s） ｜ 引雷强化 %s ｜ 万雷强化 %s"),
		ThunderCombatTime, ThunderParalyzeTime, ThunderAftermathTime, ThunderRodPause,
		bThunderRodUsed ? TEXT("是") : TEXT("否"), bThunderOverloadBonus ? TEXT("待用") : TEXT("无"), bThunderRodStormBonus ? TEXT("待用") : TEXT("无")));
	SetHint(FString::Printf(TEXT("惊雷使：电荷 %d 目标 ｜ 过载 %.0f/100"), ChargedCount, Run.RiskValue), 4.f);
	RefreshUI();
}

void ARougeGameMode::RougeSetThunder(float Value)
{
	if (Run.ActiveRiskLineId != RiskId)
	{
		LogLine(TEXT("雷殛风险线未激活：请先获得 WS_OVERLOAD 引雷入体"));
		SetHint(TEXT("雷殛风险线未激活"), 2.f);
		return;
	}
	const FRiskLineRow* Line = Run.GetActiveRiskLine();
	Run.RiskValue = FMath::Clamp(Value, 0.f, Line ? Line->MaxValue : 100.f);
	bThunderWasWarning = Run.IsRiskWarning();
	LogLine(FString::Printf(TEXT("调试：过载设为 %.1f"), Run.RiskValue));
	ResolveThunderOverload();
	if (Phase != ERougePhase::GameOver)
	{
		SetHint(FString::Printf(TEXT("调试：过载 %.0f"), Run.RiskValue), 3.f);
	}
	RefreshUI();
}
