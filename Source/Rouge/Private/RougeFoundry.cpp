#include "RougeGameMode.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "RougeEnemy.h"
#include "RougeFeedback.h"

namespace
{
	const FName Starter(TEXT("SKILL_03_00"));
	const FName Pulse(TEXT("SKILL_03_01"));
	const FName Furnace(TEXT("SKILL_03_02"));
	const FName ExternalFurnace(TEXT("SKILL_03_02_EXT"));
	const FName KnifeMod(TEXT("RF_KNIFE"));
	const FName Chain(TEXT("RF_CHAIN"));
	const FName ReloadVent(TEXT("RF_RELOAD"));
	const FName CoolValve(TEXT("RF_COOL"));
	const FName Fuse(TEXT("RF_FUSE"));

}

void ARougeGameMode::ResetFoundryEncounter()
{
	HeatTargets.Reset();
	HeatMarkerTimer = FoundryQuietTime = FoundryReloadCooldown = FoundrySuppression = 0.f;
	FoundryChainCooldown = FoundryExternalCooldown = 0.f;
	for (float& Cooldown : FoundryCooldowns) Cooldown = 0.f;
	FoundryCoolingChargesUsed = 0;
	bFoundryFuseUsed = bFoundryCoolingBonus = bFoundryReloadReset = false;
	bFoundryFirstShot = true;
}

void ARougeGameMode::MarkForHeat(ARougeEnemy* Enemy, float Duration, bool bTransferred)
{
	if (!IsValid(Enemy) || Enemy->GetHP() <= 0) return;
	FHeatTarget& Target = HeatTargets.FindOrAdd(Enemy);
	Target.MarkTime = FMath::Max(Target.MarkTime, Duration);
	Target.bTransferred = bTransferred;
	if (Feedback)
	{
		Feedback->HeatMarker(Enemy->GetActorLocation() + FVector(0, 0, Enemy->GetSimpleCollisionHalfHeight() + 20.f));
	}
}

bool ARougeGameMode::HasHeatMark(ARougeEnemy* Enemy) const
{
	const FHeatTarget* Target = HeatTargets.Find(Enemy);
	return IsValid(Enemy) && Enemy->GetHP() > 0 && Target && Target->MarkTime > 0.f;
}

TArray<ARougeEnemy*> ARougeGameMode::FindHeatNeighbors(const ARougeEnemy* Origin, float Radius) const
{
	TArray<ARougeEnemy*> Result;
	const FVector Center = Origin->GetActorLocation();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Origin);
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	for (ARougeEnemy* Enemy : ActiveEnemies)
	{
		if (!IsValid(Enemy) || Enemy == Origin || FVector::DistSquared(Center, Enemy->GetActorLocation()) > FMath::Square(Radius)) continue;
		FHitResult Block;
		if (!GetWorld()->LineTraceSingleByChannel(Block, Center, Enemy->GetActorLocation(), ECC_Visibility, Params)
			|| Block.GetActor() == Enemy) Result.Add(Enemy);
	}
	Result.Sort([Center](const ARougeEnemy& A, const ARougeEnemy& B)
	{
		return FVector::DistSquared(Center, A.GetActorLocation()) < FVector::DistSquared(Center, B.GetActorLocation());
	});
	return Result;
}

bool ARougeGameMode::DetonateHeat(ARougeEnemy* Enemy, bool bFromKnife, int32 DirectDamage)
{
	if (!HasHeatMark(Enemy)) return false;
	FHeatTarget& Target = HeatTargets.FindChecked(Enemy);
	const bool bCanTransfer = !Target.bTransferred;
	Target.MarkTime = 0.f;
	const FVector Center = Enemy->GetActorLocation();
	const int32 KnifeLevel = Run.GetSkillLevel(KnifeMod);
	const int32 ChainLevel = Run.GetSkillLevel(Chain);
	const int32 FurnaceLevel = Run.GetSkillLevel(Furnace);
	const int32 ExternalLevel = Run.GetSkillLevel(ExternalFurnace);
	const bool bSmallBurst = bFromKnife && KnifeLevel == 0;
	const bool bFurnaceBoost = !bSmallBurst && FurnaceLevel > 0 && FoundrySuppression <= 0.f;
	const bool bExternalBoost = !bSmallBurst && ExternalLevel > 0 && FoundryExternalCooldown <= 0.f;
	const bool bCoolingBonus = bFurnaceBoost && bFoundryCoolingBonus;
	const float Radius = bSmallBurst ? 45.f : Core.Tuning.FoundryBurstRadius + (bCoolingBonus && FurnaceLevel >= 3 ? 65.f : 0.f);
	const TArray<ARougeEnemy*> Neighbors = FindHeatNeighbors(Enemy, FMath::Max(Radius, ChainLevel >= 2 ? Core.Tuning.FoundryChainRadiusUpgraded : Core.Tuning.FoundryChainRadius));
	const int32 Bonus = bSmallBurst ? FMath::Max(1, FMath::RoundToInt(DirectDamage * Core.Tuning.FoundryStarterBonus))
		: FMath::RoundToInt(Core.Tuning.FoundryBurstDamage + (bFurnaceBoost ? Core.Tuning.FoundryFurnaceBonusDamage : 0.f) + (bExternalBoost ? Core.Tuning.FoundryExternalBonusDamage : 0.f));
	if (bExternalBoost) FoundryExternalCooldown = ExternalLevel >= 2 ? 5.f : 8.f;
	if (bFurnaceBoost && Run.ActiveRiskLineId == FName(TEXT("RISK_03")))
	{
		const float Heat = bCoolingBonus ? Core.Tuning.FoundryHeatPerBurst * .5f : Core.Tuning.FoundryHeatPerBurst;
		bFoundryCoolingBonus = false;
		Run.AddRisk(Heat);
		FoundryQuietTime = 0.f;
		const int32 FuseLevel = Run.GetSkillLevel(Fuse);
		if (Run.IsRiskFatal() && FuseLevel > 0 && !bFoundryFuseUsed)
		{
			bFoundryFuseUsed = true;
			const FRiskLineRow* Line = Run.GetActiveRiskLine();
			Run.RiskValue = FuseLevel >= 2 ? Line->WarningThreshold * .65f : Line->WarningThreshold;
			FoundrySuppression = FuseLevel >= 3 ? Core.Tuning.FoundryFuseSuppressionUpgraded : Core.Tuning.FoundryFuseSuppression;
			SetHint(TEXT("安全阀已触发，本层剩余 0 次。炉芯暂时停用。"), 3.f);
		}
	}
	if (Run.IsRiskFatal())
	{
		HandlePlayerDeath(true);
		return true;
	}
	if (Feedback) Feedback->HeatBurst(Center, Radius);
	bKill = Enemy->GetHP() <= DirectDamage + Bonus;
	Enemy->ApplyHit(DirectDamage + Bonus, FVector::ZeroVector);

	for (ARougeEnemy* Other : Neighbors)
	{
		if (!IsValid(Other) || Other->GetHP() <= 0) continue;
		const double Distance = FVector::Dist(Center, Other->GetActorLocation());
		if (!bSmallBurst && Distance <= Radius && (KnifeLevel >= 2 || FurnaceLevel >= 2 || bExternalBoost))
		{
			Other->ApplyHit(FMath::Max(1, Bonus / 2), Other->GetActorLocation() - Center);
			if (bExternalBoost && ExternalLevel >= 3 && IsValid(Other)) Other->PauseFromHeat(Core.Tuning.FoundryPulseStun);
			break;
		}
	}
	for (ARougeEnemy* Other : Neighbors)
	{
		if (!IsValid(Other) || Other->GetHP() <= 0 || HasHeatMark(Other)) continue;
		const double Distance = FVector::Dist(Center, Other->GetActorLocation());
		const bool bKnifeFollowUp = bFromKnife && !bSmallBurst && KnifeLevel >= 3 && bKill && Distance <= Radius;
		const bool bStarterTransfer = bSmallBurst && Run.GetSkillLevel(Starter) >= 3 && bCanTransfer && Distance <= Core.Tuning.FoundryChainRadius;
		const bool bChain = !bSmallBurst && ChainLevel > 0 && Distance <= (ChainLevel >= 2 ? Core.Tuning.FoundryChainRadiusUpgraded : Core.Tuning.FoundryChainRadius);
		if (!bKnifeFollowUp && !bStarterTransfer && !bChain) continue;
		MarkForHeat(Other, Core.Tuning.FoundryMarkDuration, bStarterTransfer);
		if (bChain && ChainLevel >= 3 && FoundryChainCooldown <= 0.f)
		{
			if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0); Player && Player->GetVelocity().Size2D() > 100.f)
			{
				FoundryChainCooldown = Core.Tuning.FoundryChainCooldown;
			}
		}
		break;
	}
	return true;
}

void ARougeGameMode::FoundryOnReload()
{
	bFoundryFirstShot = true;
	const int32 Level = Run.GetSkillLevel(ReloadVent);
	if (Level <= 0 || Run.ActiveRiskLineId != FName(TEXT("RISK_03"))) return;
	const bool bWasWarning = Run.IsRiskWarning();
	if (bWasWarning && Level >= 2 && !bFoundryReloadReset)
	{
		FoundryReloadCooldown = 0.f;
		bFoundryReloadReset = true;
	}
	if (FoundryReloadCooldown > 0.f || Run.RiskValue <= 0.f) return;
	Run.RiskValue = FMath::Max(0.f, Run.RiskValue - Core.Tuning.FoundryReloadCooling);
	FoundryReloadCooldown = Core.Tuning.FoundryReloadCooldown;
	SetHint(TEXT("排气弹匣：换弹降温 15"), 1.25f);
	if (Level >= 3 && bWasWarning)
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			FVector Eye;
			FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(PC->GetPawn());
			FHitResult Hit;
			GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * Core.Tuning.PistolRange, ECC_Visibility, Query);
			MarkForHeat(Cast<ARougeEnemy>(Hit.GetActor()), Core.Tuning.FoundryMarkDuration);
		}
	}
}

void ARougeGameMode::UseFoundrySkill(int32 Slot, const FVector& Start, const FVector& Direction)
{
	if (Phase != ERougePhase::Combat || Overlay != ERougeOverlay::None || Slot < 0 || Slot >= 3) return;
	const FName Skills[] = { Starter, Pulse, CoolValve };
	const int32 Level = Run.GetSkillLevel(Skills[Slot]);
	if (Level <= 0) return;
	if (Slot == 2)
	{
		if (Run.ActiveRiskLineId != FName(TEXT("RISK_03")) || Run.RiskValue <= 0.f) return;
		if (FoundryCoolingChargesUsed >= (Level >= 2 ? 2 : 1)) return;
		if (Level >= 3 && Run.IsRiskWarning()) bFoundryCoolingBonus = true;
		Run.RiskValue = FMath::Max(0.f, Run.RiskValue - Core.Tuning.FoundryManualCooling);
		if (FoundryCoolingChargesUsed++ == 0) FoundryCooldowns[Slot] = Core.Tuning.FoundryCoolCooldown;
		SetHint(TEXT("冷却阀：过热降低 30"), 1.5f);
		return;
	}
	if (FoundryCooldowns[Slot] > 0.f) return;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	FHitResult Hit;
	GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Direction * Core.Tuning.PistolRange, ECC_Visibility, Params);
	ARougeEnemy* Target = Cast<ARougeEnemy>(Hit.GetActor());
	if (Slot == 0 && IsValid(Target))
	{
		MarkForHeat(Target, Level >= 2 ? Core.Tuning.FoundryMarkDurationUpgraded : Core.Tuning.FoundryMarkDuration);
		FoundryCooldowns[Slot] = Core.Tuning.FoundryStarterCooldown;
	}
	else if (Slot == 1 && HasHeatMark(Target))
	{
		const TArray<ARougeEnemy*> Neighbors = FindHeatNeighbors(Target, Core.Tuning.FoundryBurstRadius * 1.5f);
		ARougeEnemy* Second = nullptr;
		for (ARougeEnemy* Other : Neighbors)
		{
			if (Level >= 3) Other->PauseFromHeat(Core.Tuning.FoundryPulseStun);
			if (Level >= 2 && !Second && HasHeatMark(Other)) Second = Other;
		}
		DetonateHeat(Target, false);
		if (!Run.IsRiskFatal() && IsValid(Second)) DetonateHeat(Second, false);
		FoundryCooldowns[Slot] = Core.Tuning.FoundryPulseCooldown;
	}
}

void ARougeGameMode::TickFoundry(float DeltaSeconds)
{
	for (float& Cooldown : FoundryCooldowns) Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	if (FoundryCoolingChargesUsed > 0 && FoundryCooldowns[2] <= 0.f && --FoundryCoolingChargesUsed > 0)
	{
		FoundryCooldowns[2] = Core.Tuning.FoundryCoolCooldown;
	}
	FoundryReloadCooldown = FMath::Max(0.f, FoundryReloadCooldown - DeltaSeconds);
	FoundrySuppression = FMath::Max(0.f, FoundrySuppression - DeltaSeconds);
	FoundryExternalCooldown = FMath::Max(0.f, FoundryExternalCooldown - DeltaSeconds);
	FoundryChainCooldown = FMath::Max(0.f, FoundryChainCooldown - DeltaSeconds);
	if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		(void)Player;
		UpdatePlayerMaxWalkSpeed();
	}
	HeatMarkerTimer -= DeltaSeconds;
	for (auto It = HeatTargets.CreateIterator(); It; ++It)
	{
		ARougeEnemy* Enemy = It.Key().Get();
		if (!IsValid(Enemy) || Enemy->GetHP() <= 0)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().MarkTime -= DeltaSeconds;
		if (It.Value().MarkTime > 0.f && HeatMarkerTimer <= 0.f && Feedback)
		{
			Feedback->HeatMarker(Enemy->GetActorLocation() + FVector(0, 0, Enemy->GetSimpleCollisionHalfHeight() + 20.f));
		}
	}
	if (HeatMarkerTimer <= 0.f) HeatMarkerTimer = .06f;
	if (!Run.IsRiskWarning()) bFoundryReloadReset = false;
	if (Run.ActiveRiskLineId == FName(TEXT("RISK_03")) && !Run.IsRiskFatal())
	{
		FoundryQuietTime += DeltaSeconds;
		if (FoundryQuietTime >= Core.Tuning.FoundryQuietDelay) Run.RiskValue = FMath::Max(0.f, Run.RiskValue - Core.Tuning.FoundryQuietCoolingRate * DeltaSeconds);
	}
}

FString ARougeGameMode::GetFoundryStatus() const
{
	FString Status;
	const auto Add = [&Status, this](FName Id, const TCHAR* Name, int32 Slot)
	{
		if (Run.GetSkillLevel(Id) <= 0) return;
		if (!Status.IsEmpty()) Status += TEXT("  ｜  ");
		Status += FString::Printf(TEXT("%s %s"), Name, FoundryCooldowns[Slot] > 0.f
			? *FString::Printf(TEXT("%.0f秒"), FMath::CeilToFloat(FoundryCooldowns[Slot])) : TEXT("就绪"));
	};
	Add(Starter, TEXT("Q 借火"), 0);
	Add(Pulse, TEXT("F 引爆"), 1);
	if (const int32 Level = Run.GetSkillLevel(CoolValve); Level > 0)
	{
		Status += FString::Printf(TEXT("  ｜  G 冷却 %d 次"), FMath::Max(0, (Level >= 2 ? 2 : 1) - FoundryCoolingChargesUsed));
	}
	if (Run.ActiveRiskLineId == FName(TEXT("RISK_03")))
	{
		Status += FString::Printf(TEXT("  ｜  过热 %.0f/100%s"), Run.RiskValue, Run.IsRiskWarning() ? TEXT(" 警戒") : TEXT(""));
	}
	return Status;
}
