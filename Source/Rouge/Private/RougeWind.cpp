// 《余烬回路》M5.5 ARCH_01 疾风剑豪：剑意资源 + 8 条技能的原生实现。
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
	const FName SlashSkill(TEXT("SKILL_01_00"));
	const FName StepSkill(TEXT("SKILL_01_01"));
	const FName GapSkill(TEXT("SKILL_01_02"));
	const FName TempestSkill(TEXT("WS_TEMPEST"));
	const FName BodySkill(TEXT("WS_BODY"));
	const FName KnifeSkill(TEXT("WS_KNIFE"));
	const FName GuardSkill(TEXT("WS_GUARD"));
	const FName SpiritSkill(TEXT("WS_SPIRIT"));
	const FName WindArch(TEXT("ARCH_01"));
}

bool ARougeGameMode::IsWindSkillId(FName SkillId) const
{
	const FSkillRow* Row = Core.FindSkill(SkillId);
	return Row && Row->ArchetypeId == WindArch;
}

bool ARougeGameMode::HasWindSkill() const
{
	for (const FRougeOwnedSkill& Owned : Run.Library)
	{
		if (IsWindSkillId(Owned.SkillId))
		{
			return true;
		}
	}
	return false;
}

void ARougeGameMode::ResetWindEncounter()
{
	SetWindDashPassThrough(false);
	WindGaps.Reset();
	WindIntent = 0.f;
	for (float& Cooldown : WindCooldowns)
	{
		Cooldown = 0.f;
	}
	WindCombatTime = 0.f;
	bWindSpiritActive = false;
	bWindDashing = false;
	WindDashRemaining = WindDashSpeed = 0.f;
	WindDashDir = FVector::ForwardVector;
	WindDashHitEnemies.Reset();
	WindDashHits = WindDashWindGiven = 0;
	WindStepWindow = 0.f;
	bWindNextSwingHaste = false;
	WindPendingRecovery = 0.f;
	WindComboHits = 0;
	bWindSwingCombo = false;
	WindLastSwingTargets = 0;
	bWindSecondPending = false;
	WindSecondDelay = 0.f;
	WindSecondDamage = 0;
	WindSecondRadius = 0.f;
	WindRetaliateTime = 0.f;
	WindKillHasteTime = 0.f;
	WindGuardSecondTime = 0.f;
	WindGuardWindGiven = 0;
	bWindReloadFirstHit = false;
}

int32 ARougeGameMode::GetWindKnifeDamage() const
{
	const int32 Base = Run.GetKnifeDamage();
	if (!HasWindSkill())
	{
		return Base;
	}
	const auto& T = Core.Tuning;
	float Mult = 1.f + FMath::FloorToFloat(WindIntent / 10.f) * T.WindKnifeDamagePer10Pct;
	if (bWindSpiritActive && WindLevel(SpiritSkill) >= 2)
	{
		Mult += T.WindSpiritKnifePct;
	}
	return FMath::Max(1, FMath::RoundToInt(Base * Mult));
}

void ARougeGameMode::AddWindIntent(float Amount)
{
	if (Amount <= 0.f || !HasWindSkill())
	{
		return;
	}
	const auto& T = Core.Tuning;
	float Gain = Amount;
	if (WindLevel(SpiritSkill) >= 2)
	{
		Gain *= 1.f + T.WindSpiritGainPct;
	}
	WindIntent = FMath::Clamp(WindIntent + Gain, 0.f, T.WindMax);
	WindCombatTime = 0.f;
	bWindSpiritActive = WindLevel(SpiritSkill) > 0 && WindIntent >= T.WindSpiritThreshold;
}

void ARougeGameMode::HealPlayer(float Amount)
{
	const int32 Heal = FMath::RoundToInt(Amount);
	if (Heal <= 0 || Run.IsPlayerDead())
	{
		return;
	}
	Run.PlayerHP = FMath::Min(Run.GetPlayerMaxHP(), Run.PlayerHP + Heal);
}

int32 ARougeGameMode::GetWindBodyKillHeal() const
{
	const auto& T = Core.Tuning;
	switch (WindLevel(BodySkill))
	{
	case 1: return FMath::RoundToInt(T.WindBodyKillHeal1);
	case 2: return FMath::RoundToInt(T.WindBodyKillHeal2);
	case 3: return FMath::RoundToInt(T.WindBodyKillHeal3);
	default: return 0;
	}
}

TArray<ARougeEnemy*> ARougeGameMode::FindWindEnemiesInRadius(const FVector& Center, float Radius, bool bRequireLineOfSight) const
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

void ARougeGameMode::DealWindDamage(ARougeEnemy* Enemy, int32 Damage, const FVector& Direction, float KnockbackOverride, float KillHeal, bool bCountsAsBodyKill)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || Damage <= 0)
	{
		return;
	}
	const bool bWillKill = Enemy->GetHP() <= Damage;
	TGuardValue<bool> Guard(bApplyingSkillDamage, true);
	Enemy->ApplyHit(Damage, Direction, KnockbackOverride);
	if (bWillKill)
	{
		if (KillHeal > 0.f)
		{
			HealPlayer(KillHeal);
		}
		if (bCountsAsBodyKill)
		{
			const int32 BodyHeal = GetWindBodyKillHeal();
			if (BodyHeal > 0)
			{
				HealPlayer(BodyHeal);
			}
			if (WindLevel(BodySkill) >= 3)
			{
				WindKillHasteTime = Core.Tuning.WindBodyKillHasteTime;
			}
		}
	}
}

// =====================================================================
// 命中钩子（由 UpdateWeapon / Strike / DamagePlayer 调用）
// =====================================================================

void ARougeGameMode::ApplyWindKnifeOnHit(ARougeEnemy* Enemy, int32& Damage, const FVector& Dir, bool bSwingPrimary)
{
	if (!HasWindSkill())
	{
		return;
	}
	const auto& T = Core.Tuning;
	const int32 GapLv = WindLevel(GapSkill);
	const int32 KnifeLv = WindLevel(KnifeSkill);

	// 枪斗术：引爆目标身上的风隙
	int32 GapStacks = 0;
	if (FWindGap* Gap = WindGaps.Find(Enemy))
	{
		if (GapLv > 0 && Gap->Stacks > 0)
		{
			GapStacks = Gap->Stacks;
		}
		Gap->Stacks = 0;
		Gap->Time = 0.f;
	}

	// 断风刀：每第 3 次挥砍触发断风（太刀范围挥砍时一次挥砍所有命中目标共享同一次断风）
	bool bCombo = false;
	if (KnifeLv > 0)
	{
		if (bSwingPrimary)
		{
			++WindComboHits;
			if (WindComboHits >= T.WindComboEvery)
			{
				WindComboHits = 0;
				bWindSwingCombo = true;
			}
		}
		bCombo = bWindSwingCombo;
		if (bCombo)
		{
			Damage = FMath::Max(1, FMath::RoundToInt(Damage * (1.f + T.WindComboDamagePct)));
			if (bSwingPrimary)
			{
				AddWindIntent(T.WindComboWind);
			}
		}
	}

	// 风隙：每层追加伤害与剑意
	if (GapStacks > 0)
	{
		const float PerDamage = GapLv >= 2 ? T.WindGapDamagePerStackUp : T.WindGapDamagePerStack;
		const float PerWind = GapLv >= 2 ? T.WindGapWindPerStackUp : T.WindGapWindPerStack;
		Damage += FMath::RoundToInt(PerDamage * GapStacks);
		AddWindIntent(PerWind * GapStacks);
	}

	// 基础：小刀命中 +8 剑意（每次挥砍至多一次）
	if (bSwingPrimary)
	{
		AddWindIntent(T.WindOnKnifeHit);
	}
	WindCombatTime = 0.f;

	const FVector Center = Enemy->GetActorLocation();

	// 断风 2 级：溅射周围至多 1 名敌人；3 级：回血并缩短踏风步/旋风斩冷却（每次挥砍至多一次）
	if (bCombo && KnifeLv >= 2 && bSwingPrimary)
	{
		for (ARougeEnemy* Other : FindWindEnemiesInRadius(Center, T.WindComboSplashRadius, true))
		{
			if (Other == Enemy)
			{
				continue;
			}
			const FVector DirTo = (Other->GetActorLocation() - Center).GetSafeNormal2D();
			DealWindDamage(Other, FMath::Max(1, FMath::RoundToInt(Damage * T.WindComboSplashPct)), DirTo, -1.f);
			break;
		}
		if (KnifeLv >= 3)
		{
			HealPlayer(T.WindComboHeal);
			WindCooldowns[1] = FMath::Max(0.f, WindCooldowns[1] - T.WindComboRefund);
			WindCooldowns[2] = FMath::Max(0.f, WindCooldowns[2] - T.WindComboRefund);
		}
	}

	// 枪斗术 3 级：3 层引爆时对周围溅射
	if (GapStacks > 0 && GapLv >= 3 && GapStacks >= T.WindGapMaxStacks)
	{
		const int32 Splash = FMath::Max(1, FMath::RoundToInt(GetWindKnifeDamage() * T.WindGapSplashPct));
		for (ARougeEnemy* Other : FindWindEnemiesInRadius(Center, T.WindGapSplashRadius, true))
		{
			if (Other == Enemy)
			{
				continue;
			}
			const FVector DirTo = (Other->GetActorLocation() - Center).GetSafeNormal2D();
			DealWindDamage(Other, Splash, DirTo, -1.f);
		}
	}
}

void ARougeGameMode::WindOnKnifeKill()
{
	const auto& T = Core.Tuning;
	AddWindIntent(T.WindOnKill);
	const int32 BodyHeal = GetWindBodyKillHeal();
	if (BodyHeal > 0)
	{
		HealPlayer(BodyHeal);
	}
	if (WindLevel(BodySkill) >= 3)
	{
		WindKillHasteTime = T.WindBodyKillHasteTime;
	}
}

void ARougeGameMode::WindOnPistolHit(ARougeEnemy* Enemy)
{
	const int32 GapLv = WindLevel(GapSkill);
	if (GapLv <= 0 || !IsValid(Enemy))
	{
		return;
	}
	const auto& T = Core.Tuning;
	FWindGap& Gap = WindGaps.FindOrAdd(Enemy);
	int32 Add = 1;
	if (bWindReloadFirstHit)
	{
		Add = FMath::Max(1, T.WindReloadDoubleStack);
		bWindReloadFirstHit = false;
	}
	Gap.Stacks = FMath::Min(Gap.Stacks + Add, FMath::Max(1, T.WindGapMaxStacks));
	Gap.Time = FMath::Max(Gap.Time, GapLv >= 2 ? T.WindGapDurationUp : T.WindGapDuration);
}

void ARougeGameMode::WindOnReload()
{
	if (WindLevel(GapSkill) > 0)
	{
		bWindReloadFirstHit = true;
	}
}

void ARougeGameMode::WindOnPlayerDamaged(int32& Amount)
{
	const int32 GuardLv = WindLevel(GuardSkill);
	if (GuardLv <= 0 || Amount <= 0)
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const auto& T = Core.Tuning;
	const FVector PlayerLoc = Player->GetActorLocation();
	int32 Near = 0;
	for (const ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && Enemy->GetHP() > 0 && FVector::Dist2D(PlayerLoc, Enemy->GetActorLocation()) <= T.WindGuardRadius + T.EnemyCapsuleRadius)
		{
			++Near;
		}
	}
	if (Near <= 0)
	{
		return;
	}
	const float Cap = GuardLv >= 2 ? T.WindGuardCapPct2 : T.WindGuardCapPct1;
	const float Pct = FMath::Min(Near * T.WindGuardPerEnemyPct, Cap);
	if (Pct <= 0.f)
	{
		return;
	}
	const int32 Before = Amount;
	Amount = FMath::Max(1, FMath::FloorToInt(Amount * (1.f - Pct)));
	if (Amount < Before && GuardLv >= 2 && WindGuardWindGiven < T.WindGuardWindProcPerSec)
	{
		++WindGuardWindGiven;
		AddWindIntent(T.WindGuardWindPerProc);
	}
	if (GuardLv >= 3 && WindRetaliateTime <= 0.f)
	{
		WindRetaliateTime = T.WindRetaliateCooldown;
		const int32 RetaliateDamage = FMath::Max(1, FMath::RoundToInt(GetWindKnifeDamage() * T.WindRetaliatePct));
		for (ARougeEnemy* Enemy : FindWindEnemiesInRadius(PlayerLoc, T.WindRetaliateRadius, false))
		{
			const FVector Away = (Enemy->GetActorLocation() - PlayerLoc).GetSafeNormal2D();
			DealWindDamage(Enemy, RetaliateDamage, Away, T.WindRetaliateKnockback);
		}
	}
}

// =====================================================================
// 三个主动：Q 起风斩 / F 踏风步 / G 旋风斩
// =====================================================================

void ARougeGameMode::UseWindSkill(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot >= 3 || !Core.bValid)
	{
		return;
	}
	const FName Ids[] = {SlashSkill, StepSkill, TempestSkill};
	const int32 Lv = WindLevel(Ids[Slot]);
	if (Lv <= 0 || WindCooldowns[Slot] > 0.f)
	{
		return;
	}
	const auto& T = Core.Tuning;

	if (Slot == 0)
	{
		// ---- Q 起风斩：前方直线贯穿风刃 ----
		APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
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
		const float DmgPct = Lv >= 2 ? T.WindSlashDamagePctUp : T.WindSlashDamagePct;
		const float Length = Lv >= 2 ? T.WindSlashLengthUp : T.WindSlashLength;
		const float Width = Lv >= 2 ? T.WindSlashWidthUp : T.WindSlashWidth;
		const int32 Damage = FMath::Max(1, FMath::RoundToInt(GetWindKnifeDamage() * DmgPct));
		const int32 PerHit = Lv >= 3 ? T.WindSlashWindPerHitUp : T.WindSlashWindPerHit;
		const int32 Cap = Lv >= 3 ? T.WindSlashWindCapUp : T.WindSlashWindCap;
		const float KillHeal = Lv >= 3 ? T.WindSlashKillHeal : 0.f;
		const FVector Origin = Player->GetActorLocation();
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(Player);

		WindCooldowns[0] = T.WindSlashCooldown;
		WindCombatTime = 0.f;
		Feedback->Sound(TEXT("Slash"));
		Feedback->WindSlash(Origin, Fwd, Length, Width);

		int32 Given = 0;
		TArray<ARougeEnemy*> Targets;
		for (ARougeEnemy* Enemy : ActiveEnemies)
		{
			if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
			{
				continue;
			}
			const FVector To = Enemy->GetActorLocation() - Origin;
			const FVector To2D(To.X, To.Y, 0.f);
			const float Along = FVector::DotProduct(To2D, Fwd);
			const float Lateral = FMath::Abs(FVector::CrossProduct(Fwd, To2D).Z);
			if (Along < -20.f || Along > Length || Lateral > Width * 0.5f + T.EnemyCapsuleRadius)
			{
				continue;
			}
			FHitResult Block;
			if (GetWorld()->LineTraceSingleByChannel(Block, Origin, Enemy->GetActorLocation(), ECC_Visibility, Params) && Block.GetActor() != Enemy)
			{
				continue;
			}
			Targets.Add(Enemy);
		}
		for (ARougeEnemy* Enemy : Targets)
		{
			if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
			{
				continue;
			}
			DealWindDamage(Enemy, Damage, Fwd, T.WindSlashKnockback, KillHeal);
			if (Given < Cap)
			{
				const int32 Gain = FMath::Min(PerHit, Cap - Given);
				Given += Gain;
				AddWindIntent(Gain);
			}
		}
		return;
	}

	if (Slot == 1)
	{
		// ---- F 踏风步：向移动方向冲刺并伤害沿途敌人 ----
		if (bWindDashing)
		{
			return;
		}
		FVector Dir(0.f);
		if (const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			Dir = Player->GetVelocity();
			Dir.Z = 0.f;
			if (Dir.Size2D() < 30.f)
			{
				Dir = Direction;
				Dir.Z = 0.f;
			}
		}
		Dir = Dir.GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			return;
		}
		WindDashDir = Dir;
		WindDashRemaining = Lv >= 2 ? T.WindStepDistanceUp : T.WindStepDistance;
		WindDashSpeed = WindDashRemaining / FMath::Max(0.05f, T.WindStepDuration);
		WindDashHits = 0;
		WindDashWindGiven = 0;
		WindDashHitEnemies.Reset();
		bWindDashing = true;
		SetWindDashPassThrough(true);
		WindCooldowns[1] = T.WindStepCooldown;
		WindCombatTime = 0.f;
		Feedback->Sound(TEXT("Slash"));
		return;
	}

	// ---- G 旋风斩：周身横扫，清空剑意增伤 ----
	const int32 SnapshotIntent = FMath::FloorToInt(WindIntent);
	const float Radius = Lv >= 2 ? T.WindTempestRadiusUp : T.WindTempestRadius;
	const float DamagePct = Lv >= 2 ? T.WindTempestDamagePctUp : T.WindTempestDamagePct;
	const float BonusPerTen = FMath::FloorToFloat(SnapshotIntent / 10.f) * T.WindTempestBonusPer10Pct;
	const int32 Damage = FMath::Max(1, FMath::RoundToInt(GetWindKnifeDamage() * DamagePct * (1.f + BonusPerTen)));
	WindIntent = 0.f;
	WindCombatTime = 0.f;
	WindCooldowns[2] = T.WindTempestCooldown;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const FVector Origin = Player->GetActorLocation();
	const float Knockback = Lv >= 2 ? T.WindTempestKnockbackUp : T.WindTempestKnockback;
	for (ARougeEnemy* Enemy : FindWindEnemiesInRadius(Origin, Radius, true))
	{
		const FVector DirTo = (Enemy->GetActorLocation() - Origin).GetSafeNormal2D();
		DealWindDamage(Enemy, Damage, DirTo, Knockback, 0.f, true);
	}
	if (Lv >= 3 && SnapshotIntent >= T.WindTempestSecondThreshold)
	{
		bWindSecondPending = true;
		WindSecondDelay = T.WindTempestSecondDelay;
		WindSecondDamage = FMath::Max(1, FMath::RoundToInt(Damage * T.WindTempestSecondPct));
		WindSecondRadius = Radius;
	}
	if (Feedback)
	{
		Feedback->HeatBurst(Origin, Radius);
		Feedback->Sound(TEXT("Slash"));
		Feedback->WindTempest(Origin, Radius, false);
	}
}

void ARougeGameMode::SetWindDashPassThrough(bool bPass)
{
	if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		if (UCapsuleComponent* Capsule = Player->GetCapsuleComponent())
		{
			Capsule->SetCollisionResponseToChannel(ECC_Pawn, bPass ? ECR_Ignore : ECR_Block);
		}
	}
}

void ARougeGameMode::FinishWindDash()
{
	bWindDashing = false;
	SetWindDashPassThrough(false);
	WindDashRemaining = 0.f;
	const auto& T = Core.Tuning;
	const int32 StepLv = WindLevel(StepSkill);
	if (StepLv >= 2)
	{
		WindStepWindow = T.WindStepHasteWindow;
	}
	if (StepLv >= 3 && WindDashHits > 0)
	{
		const float Refund = FMath::Min(T.WindStepRefund * WindDashHits, T.WindStepRefundCap);
		WindCooldowns[2] = FMath::Max(0.f, WindCooldowns[2] - Refund);
	}
	WindDashHitEnemies.Reset();
}

// =====================================================================
// 每帧：冷却、衰减、风起、风隙、冲刺、旋风斩二段、移速
// =====================================================================

void ARougeGameMode::TickWind(float DeltaSeconds)
{
	const auto& T = Core.Tuning;
	for (float& Cooldown : WindCooldowns)
	{
		Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	}
	WindStepWindow = FMath::Max(0.f, WindStepWindow - DeltaSeconds);
	WindKillHasteTime = FMath::Max(0.f, WindKillHasteTime - DeltaSeconds);
	WindRetaliateTime = FMath::Max(0.f, WindRetaliateTime - DeltaSeconds);
	if (WindGuardSecondTime > 0.f || WindGuardWindGiven > 0)
	{
		WindGuardSecondTime += DeltaSeconds;
		if (WindGuardSecondTime >= 1.f)
		{
			WindGuardSecondTime -= 1.f;
			WindGuardWindGiven = 0;
		}
	}

	// 风隙衰减（超时或敌人失效即清除）
	for (auto It = WindGaps.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().Time -= DeltaSeconds;
		if (It.Value().Time <= 0.f)
		{
			It.RemoveCurrent();
		}
	}

	// 旋风斩 3 级二段：回风
	if (bWindSecondPending)
	{
		WindSecondDelay -= DeltaSeconds;
		if (WindSecondDelay <= 0.f)
		{
			bWindSecondPending = false;
			if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				const FVector Origin = Player->GetActorLocation();
				for (ARougeEnemy* Enemy : FindWindEnemiesInRadius(Origin, WindSecondRadius, true))
				{
					const FVector DirTo = (Enemy->GetActorLocation() - Origin).GetSafeNormal2D();
					DealWindDamage(Enemy, WindSecondDamage, DirTo, 0.f, 0.f, true);
					if (IsValid(Enemy) && Enemy->GetHP() > 0)
					{
						Enemy->PauseFromHeat(T.WindTempestStun);
					}
				}
				if (Feedback)
				{
					Feedback->WindTempest(Origin, WindSecondRadius, true);
					Feedback->Sound(TEXT("Slash"), 1.12f);
				}
			}
		}
	}

	// 踏风步冲刺
	if (bWindDashing)
	{
		ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
		if (!Player)
		{
			FinishWindDash();
		}
		else
		{
			const float Move = FMath::Min(WindDashRemaining, WindDashSpeed * DeltaSeconds);
			if (Move > 0.f)
			{
				const FVector PrevLoc = Player->GetActorLocation();
				// 冲刺期间已忽略 Pawn 阻挡，这里只与场景（墙/掩体）做扫掠
				Player->AddActorWorldOffset(WindDashDir * Move, true);
				WindDashRemaining -= Move;
				const FVector NewLoc = Player->GetActorLocation();
				const int32 StepLv = WindLevel(StepSkill);
				const float Pct = StepLv >= 2 ? T.WindStepDamagePctUp : T.WindStepDamagePct;
				// 用「上一帧位置 → 当前位置」线段判命中，避免高移速下跨帧漏判，也覆盖整条冲刺路径
				const float HitRadius = 40.f + T.EnemyCapsuleRadius + 20.f;
				TArray<ARougeEnemy*> Touched;
				for (ARougeEnemy* Enemy : ActiveEnemies)
				{
					if (!IsValid(Enemy) || Enemy->GetHP() <= 0 || WindDashHitEnemies.Contains(Enemy))
					{
						continue;
					}
					const FVector EnemyLoc = Enemy->GetActorLocation();
					const FVector P0(PrevLoc.X, PrevLoc.Y, 0.f);
					const FVector P1(NewLoc.X, NewLoc.Y, 0.f);
					const FVector E(EnemyLoc.X, EnemyLoc.Y, 0.f);
					if (FMath::PointDistToSegment(E, P0, P1) <= HitRadius)
					{
						Touched.Add(Enemy);
					}
				}
				for (ARougeEnemy* Enemy : Touched)
				{
					WindDashHitEnemies.Add(Enemy);
					++WindDashHits;
					const int32 Damage = FMath::Max(1, FMath::RoundToInt(GetWindKnifeDamage() * Pct));
					DealWindDamage(Enemy, Damage, WindDashDir, -1.f);
					const int32 Cap = T.WindStepWindCap;
					if (WindDashWindGiven < Cap)
					{
						const int32 Gain = FMath::Min(T.WindStepWindPerEnemy, Cap - WindDashWindGiven);
						WindDashWindGiven += Gain;
						AddWindIntent(Gain);
					}
				}
			}
			if (WindDashRemaining <= 0.f)
			{
				FinishWindDash();
			}
		}
	}

	// 剑意衰减与风起判定
	if (HasWindSkill())
	{
		WindCombatTime += DeltaSeconds;
		const int32 SpiritLv = WindLevel(SpiritSkill);
		const float DecayDelay = SpiritLv >= 1 ? T.WindSpiritDecayDelay : T.WindDecayDelay;
		if (WindCombatTime >= DecayDelay && WindIntent > 0.f)
		{
			WindIntent = FMath::Max(0.f, WindIntent - T.WindDecayRate * DeltaSeconds);
		}
		bWindSpiritActive = SpiritLv > 0 && WindIntent >= T.WindSpiritThreshold;
	}
	else
	{
		bWindSpiritActive = false;
	}

	UpdatePlayerMaxWalkSpeed();
}

void ARougeGameMode::UpdatePlayerMaxWalkSpeed()
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player)
	{
		return;
	}
	const auto& T = Core.Tuning;
	// M5.5 惊雷使：雷殛麻痹期间不能移动
	if (ThunderParalyzeTime > 0.f)
	{
		if (UCharacterMovementComponent* Movement = Player->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = 0.f;
		}
		return;
	}
	float Mult = 1.f;
	if (FoundryChainCooldown > T.FoundryChainCooldown - T.FoundryChainSpeedDuration)
	{
		Mult *= T.FoundryChainSpeedMultiplier;
	}
	if (bWindSpiritActive)
	{
		Mult *= 1.f + T.WindSpiritHastePct;
	}
	if (WindKillHasteTime > 0.f)
	{
		Mult *= 1.f + T.WindBodyKillHastePct;
	}
	if (UCharacterMovementComponent* Movement = Player->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = T.PlayerWalkSpeed * Mult;
	}
}

float ARougeGameMode::GetWindWindupFactor() const
{
	if (bWindSpiritActive && WindLevel(SpiritSkill) >= 3)
	{
		return 1.f / (1.f + Core.Tuning.WindSpiritAttackSpeedPct);
	}
	return 1.f;
}

float ARougeGameMode::ComputeWindRecovery(float Base) const
{
	const auto& T = Core.Tuning;
	float Factor = 1.f;
	if (bWindSpiritActive && WindLevel(SpiritSkill) >= 1)
	{
		Factor *= 1.f - T.WindSpiritRecoveryCut;
	}
	if (WindLevel(KnifeSkill) >= 2)
	{
		Factor *= 1.f - T.WindComboRecoveryCut;
	}
	if (bWindSpiritActive && WindLevel(SpiritSkill) >= 3)
	{
		Factor *= 1.f / (1.f + T.WindSpiritAttackSpeedPct);
	}
	if (bWindNextSwingHaste)
	{
		Factor *= 1.f - T.WindStepRecoveryCut;
	}
	return FMath::Max(0.02f, Base * Factor);
}

// =====================================================================
// HUD 与调试
// =====================================================================

FString ARougeGameMode::GetWindStatus() const
{
	if (!HasWindSkill())
	{
		return FString();
	}
	const auto& T = Core.Tuning;
	FString Status = FString::Printf(TEXT("剑意 %.0f/%.0f%s"), WindIntent, T.WindMax, bWindSpiritActive ? TEXT(" 风起") : TEXT(""));
	const auto Add = [&Status, this](FName Id, const TCHAR* Name, int32 Slot)
	{
		if (WindLevel(Id) <= 0)
		{
			return;
		}
		if (WindCooldowns[Slot] > 0.f)
		{
			Status += FString::Printf(TEXT(" ｜ %s %.0f秒"), Name, FMath::CeilToFloat(WindCooldowns[Slot]));
		}
		else
		{
			Status += FString::Printf(TEXT(" ｜ %s 就绪"), Name);
		}
	};
	Add(SlashSkill, TEXT("Q 起风斩"), 0);
	Add(StepSkill, TEXT("F 踏风步"), 1);
	Add(TempestSkill, TEXT("G 旋风斩"), 2);
	return Status;
}

void ARougeGameMode::RougeAddSkill(const FString& SkillId, int32 Level)
{
	const FName Id(*SkillId);
	const FSkillRow* Row = Core.FindSkill(Id);
	if (!Row)
	{
		LogLine(FString::Printf(TEXT("找不到技能 %s"), *SkillId));
		return;
	}
	Level = FMath::Clamp(Level, 1, Row->MaxLevel);
	const int32 OldMaxHP = Run.GetPlayerMaxHP();
	bool bFound = false;
	for (FRougeOwnedSkill& Owned : Run.Library)
	{
		if (Owned.SkillId == Id)
		{
			Owned.Level = Level;
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		FRougeOwnedSkill Owned;
		Owned.SkillId = Id;
		Owned.Level = Level;
		Run.Library.Add(Owned);
	}
	const int32 NewMaxHP = Run.GetPlayerMaxHP();
	if (NewMaxHP > OldMaxHP)
	{
		Run.PlayerHP += NewMaxHP - OldMaxHP;
	}
	Run.PlayerHP = FMath::Min(Run.PlayerHP, NewMaxHP);
	// 致命技能（如引雷入体）需同步激活风险线，调试加技能与正常三选一走同一入口
	Run.NotifySkillAcquired(Id);
	OnSkillChanged.Broadcast(Id, Level);
	LogLine(FString::Printf(TEXT("调试：技能 %s（%s）等级设为 %d ｜ 生命上限 %d ｜ 小刀伤害 %d"),
		*Core.GetSkillDisplayName(Id), *SkillId, Level, NewMaxHP, Run.GetKnifeDamage()));
	SetHint(FString::Printf(TEXT("已获得 %s Lv%d"), *Core.GetSkillDisplayName(Id), Level), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeWind()
{
	LogLine(FString::Printf(TEXT("剑意 %.1f/%.0f ｜ 风起 %s ｜ 脱战计时 %.1fs ｜ 断风连击 %d/%d ｜ 风隙目标 %d ｜ 冲刺中 %s ｜ 上次挥砍命中 %d"),
		WindIntent, Core.Tuning.WindMax, bWindSpiritActive ? TEXT("是") : TEXT("否"), WindCombatTime,
		WindComboHits, Core.Tuning.WindComboEvery, WindGaps.Num(), bWindDashing ? TEXT("是") : TEXT("否"), WindLastSwingTargets));
	LogLine(FString::Printf(TEXT("冷却：Q 起风斩 %.1f ｜ F 踏风步 %.1f ｜ G 旋风斩 %.1f ｜ 回风反击 %.1f ｜ 击杀加速 %.1f"),
		WindCooldowns[0], WindCooldowns[1], WindCooldowns[2], WindRetaliateTime, WindKillHasteTime));
	LogLine(FString::Printf(TEXT("当前小刀伤害 %d（基础 %d），生命 %d/%d"),
		GetWindKnifeDamage(), Run.GetKnifeDamage(), Run.PlayerHP, Run.GetPlayerMaxHP()));
	SetHint(FString::Printf(TEXT("剑意 %.0f/%.0f%s"), WindIntent, Core.Tuning.WindMax, bWindSpiritActive ? TEXT(" 风起") : TEXT("")), 4.f);
	RefreshUI();
}

void ARougeGameMode::RougeSetWind(float Value)
{
	WindIntent = FMath::Clamp(Value, 0.f, Core.Tuning.WindMax);
	WindCombatTime = 0.f;
	bWindSpiritActive = WindLevel(SpiritSkill) > 0 && WindIntent >= Core.Tuning.WindSpiritThreshold;
	LogLine(FString::Printf(TEXT("调试：剑意设为 %.0f"), WindIntent));
	SetHint(FString::Printf(TEXT("调试：剑意 %.0f"), WindIntent), 3.f);
	RefreshUI();
}

void ARougeGameMode::RougeWeapon(int32 Which)
{
	const EWeaponTarget Target = Which == 2 ? EWeaponTarget::Knife : EWeaponTarget::Pistol;
	PendingWeapon = EquippedWeapon == Target ? EWeaponTarget::None : Target;
	LogLine(FString::Printf(TEXT("调试：切换武器 -> %s"), Which == 2 ? TEXT("小刀（持有剑豪技能时为太刀）") : TEXT("手枪")));
	SetHint(FString::Printf(TEXT("切换到 %s"), Which == 2 ? TEXT("太刀") : TEXT("手枪")), 2.f);
}

void ARougeGameMode::RougeAttack()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	FVector Eye = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(Eye, View);
	LogLine(FString::Printf(TEXT("调试：RougeAttack（当前武器 %s，动作 %d）"), HasKnife() ? TEXT("小刀/太刀") : TEXT("手枪"), static_cast<int32>(GetAction())));
	UpdateWeapon(0.f, Eye, View.Vector(), EWeaponTarget::None, false, true);
}

void ARougeGameMode::RougeCast(int32 Slot)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		LogLine(TEXT("调试：没有玩家控制器，无法施放"));
		return;
	}
	FVector Eye = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(Eye, View);
	LogLine(FString::Printf(TEXT("调试：RougeCast %d"), Slot));
	UseWindSkill(Slot, Eye, View.Vector());
	UseThunderSkill(Slot, Eye, View.Vector());
}
