#include "RougeEnemy.h"
#include "RougeGameMode.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RougeShapes.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"

ARougeEnemy::ARougeEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;
	auto* Capsule = GetCapsuleComponent();
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionObjectType(ECC_Pawn);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Capsule->SetGenerateOverlapEvents(false);
	Capsule->SetCanEverAffectNavigation(false);
	Capsule->CanCharacterStepUpOn = ECB_No;
	GetCharacterMovement()->bUseRVOAvoidance = true;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
}

void ARougeEnemy::InitEnemy(ARougeGameMode* Mode, bool bElite)
{
	GameMode = Mode;
	bHeavy = bElite;
	const auto& T = Mode->GetCore().Tuning;
	MaxHP = FMath::RoundToInt(T.EnemyMaxHP * (bElite ? T.EliteHealthScale : 1.f));
	HP = MaxHP;
	ContactDamage = FMath::RoundToInt(T.EnemyContactDamage * (bElite ? T.EliteDamageScale : 1.f));
	GetCapsuleComponent()->SetCapsuleSize(T.EnemyCapsuleRadius, T.EnemyCapsuleHalfHeight);
	auto* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = T.EnemyMoveSpeed;
	Movement->AvoidanceConsiderationRadius = T.EnemySpacing * 3;
	Movement->MaxStepHeight = FMath::Max(Movement->MaxStepHeight, T.StairStepRise);
	Movement->UpdateNavAgent(*GetCapsuleComponent());
	LastFeet = GetNavAgentLocation();
	const double Width = T.EnemyCapsuleRadius / 35.0;
	Body->SetRelativeScale3D(FVector(Width, Width, T.EnemyCapsuleHalfHeight / 90.0));
	Armor = bElite ? FLinearColor(1.f, .48f, .02f) : FLinearColor(.85f, .045f, .025f);
	const FLinearColor Dark(.055f, .065f, .09f);
	using RougeShapes::Box;
	Chest = Box(Body, TEXT("Chest"), {0,0,21}, {33, bElite ? 56. : 44., 57}, Armor);
	Box(Body, TEXT("Helmet"), {0,0,69}, {32,32,36}, Dark);
	Box(Body, TEXT("Visor"), {17,0,71}, {4,28,8}, Armor);
	Box(Body, TEXT("Belt"), {0,0,-12}, {30,42,13}, Dark);
	Box(Body, TEXT("LeftLeg"), {4,-12,-54}, {23,17,72}, Dark);
	Box(Body, TEXT("RightLeg"), {-4,12,-54}, {23,17,72}, Dark);
	Box(Body, TEXT("LeftArm"), {6,-30,19}, {19,14,54}, Dark, 18);
	Arm = Box(Body, TEXT("StrikeArm"), {12,30,22}, {60,16,17}, Dark, -55);
	if (bElite)
	{
		Box(Body, TEXT("LeftPlate"), {0,-32,47}, {41,25,24}, Armor);
		Box(Body, TEXT("RightPlate"), {0,32,47}, {41,25,24}, Armor);
		Box(Body, TEXT("Crest"), {0,0,87}, {35,9,12}, Armor);
	}
}

void ARougeEnemy::ApplyHit(int32 Damage, FVector Direction, float KnockbackOverride)
{
	if (HP <= 0 || !GameMode.IsValid()) return;
	HP -= Damage;
	Windup = 0;
	StopChasing();
	Stun = GameMode->GetCore().Tuning.HitStun;
	Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(4,3,2));
	Arm->SetRelativeLocationAndRotation({12,30,22}, FRotator(-55,0,0));
	const float Push = KnockbackOverride >= 0.f ? KnockbackOverride : GameMode->GetCore().Tuning.ImpactPush * (bHeavy ? .5f : 1.f);
	AddActorWorldOffset(Direction.GetSafeNormal2D() * Push, true);
	Body->SetRelativeRotation(FRotator(18,0,0));
	if (HP <= 0)
	{
		SetActorEnableCollision(false);
		Body->SetVisibility(false, true);
		GameMode->NotifyEnemyKilled(this);
		Destroy();
	}
}

void ARougeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* GM = GameMode.Get();
	if (!GM || GM->GetOverlay() != ERougeOverlay::None) return;
	const auto& T = GM->GetCore().Tuning;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || GM->GetPhase() != ERougePhase::Combat) return;
	Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds);
	if (Stun > 0)
	{
		Stun -= DeltaSeconds;
		if (Stun > 0) return;
		Body->SetRelativeRotation(FRotator::ZeroRotator);
		Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
	}
	const FVector Here = GetActorLocation();
	const FVector Target = Player->GetActorLocation();
	const FVector Delta = Target - Here;
	SetActorRotation(FRotator(0, Delta.Rotation().Yaw, 0));
	const bool bInReach = Delta.Size() <= T.EnemyAttackRange &&
		!GetWorld()->LineTraceTestByObjectType(Here, Target, FCollisionObjectQueryParams(ECC_WorldStatic));
	if (Windup > 0)
	{
		Windup -= DeltaSeconds;
		if (Windup <= 0)
		{
			Cooldown = T.EnemyAttackInterval;
			Arm->SetRelativeLocationAndRotation({42,30,30}, FRotator::ZeroRotator);
			Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Armor));
			if (bInReach) GM->DamagePlayer(ContactDamage);
		}
		return;
	}
	if (Cooldown < T.EnemyAttackInterval - T.HitStun)
	{
		Arm->SetRelativeLocationAndRotation({12,30,22}, FRotator(-55,0,0));
	}
	if (bInReach)
	{
		StopChasing();
		if (Cooldown <= 0)
		{
			Windup = T.AttackWindup;
			Arm->SetRelativeLocationAndRotation({5,30,60}, FRotator(75,0,0));
			Chest->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1,.9,.08));
		}
		return;
	}
	Chase(*Player, DeltaSeconds);
}

void ARougeEnemy::StopChasing()
{
	if (auto* AI = Cast<AAIController>(GetController()))
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
	}
	GetCharacterMovement()->StopMovementImmediately();
	RepathRemaining = 0;
}

void ARougeEnemy::Chase(const APawn& Player, float DeltaSeconds)
{
	auto* AI = Cast<AAIController>(GetController());
	if (!AI) return;
	RepathRemaining -= DeltaSeconds;
	if (RepathRemaining > 0) return;
	const auto& T = GameMode->GetCore().Tuning;
	RepathRemaining = T.EnemyRepathTime;
	const FVector Feet = GetNavAgentLocation();
	const FVector Goal = GameMode->ApproachPoint(this, Player.GetNavAgentLocation());
	const bool bStalled = FVector::Dist2D(Feet, LastFeet) < T.EnemyCapsuleRadius * .25f;
	LastFeet = Feet;
	if (!bStalled && AI->GetMoveStatus() == EPathFollowingStatus::Moving &&
		FVector::Dist(LastGoal, Goal) < T.EnemyCapsuleRadius * .5f) return;
	LastGoal = Goal;
	AI->MoveToLocation(Goal, 5.f, false, true, true, true);
}
