#include "RougeFeedback.h"
#include "RougeShapes.h"
#include "RougeTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Sound/SoundWave.h"

void ARougeFeedback::HeatMarker(FVector Point)
{
	Place(Marks, Point, FVector(11.f), FLinearColor(6.f, 1.35f, .08f), .085f);
}

void ARougeFeedback::HeatBurst(FVector Point, float Radius)
{
	Point.Z -= 48.f;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const float Angle = Index * 2.f * PI / 12.f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		Place(Marks, Point + Out * Radius, FVector(13.f, 13.f, 9.f), FLinearColor(7.f, 1.7f, .09f), .22f);
		auto& Chip = Place(Debris, Point + Out * 18.f + FVector(0, 0, 18), FVector(8.f), FLinearColor(6.f, 2.5f, .12f), .28f);
		Chip.Velocity = Out * 310.f + FVector(0, 0, 240.f);
	}
	Sound(TEXT("Wall"), .72f);
}

ARougeFeedback::ARougeFeedback()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

void ARougeFeedback::Initialize(const FGreyboxTuningRow& Settings)
{
	Debris.Limit = FMath::Clamp(Settings.MaxChips, 1, 512);
	Marks.Limit = FMath::Clamp(Settings.MaxMarks, 1, 256);
	Volume = Settings.CombatVolume;
	DebrisLife = Settings.ChipLifetime;
	MarkLife = Settings.MarkLifetime;
	BloodLife = Settings.DeathTime;
	WindMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/Materials/M_WindFX.M_WindFX"));
	WindPlane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	for (const TCHAR* Name : {TEXT("Shot"), TEXT("Reload"), TEXT("Latch"), TEXT("Empty"),
		TEXT("Slash"), TEXT("Impact"), TEXT("Kill"), TEXT("Wall")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Greybox/Audio/S_M45_%s.S_M45_%s"), Name, Name);
		Sounds.Add(FName(Name), LoadObject<USoundWave>(nullptr, *Path));
	}
}

void ARougeFeedback::Sound(FName Name, float Pitch)
{
	if (USoundWave* Clip = Sounds.FindRef(Name))
	{
		UGameplayStatics::PlaySound2D(this, Clip, Volume, Pitch);
	}
}

ARougeFeedback::FPiece& ARougeFeedback::Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life)
{
	if (Pool.Cursor == Pool.Items.Num())
	{
		auto& Slot = Pool.Items.AddDefaulted_GetRef();
		Slot.Mesh = RougeShapes::Box(RootComponent, NAME_None, Point, Size, Color);
	}
	FPiece& Piece = Pool.Items[Pool.Cursor];
	Pool.Cursor = (Pool.Cursor + 1) % Pool.Limit;
	Piece.Mesh->SetWorldLocationAndRotation(Point, FRotator::ZeroRotator);
	Piece.Mesh->SetWorldScale3D(Size / 100.);
	Piece.Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color));
	Piece.Mesh->SetVisibility(true);
	Piece.Life = Life;
	Piece.Velocity = FVector::ZeroVector;
	Piece.bResting = false;
	return Piece;
}

void ARougeFeedback::Eject(const FVector& Eye, const FVector& Aim)
{
	const FRotationMatrix Basis(Aim.Rotation());
	const FVector Right = Basis.GetUnitAxis(EAxis::Y);
	const FVector Up = Basis.GetUnitAxis(EAxis::Z);
	auto& Case = Place(Debris, Eye + Aim * 35 + Right * 15 - Up * 10,
		{3,1.3,1.3}, FLinearColor(1,.52,.06), DebrisLife);
	Case.Velocity = Right * 145 + Up * 120 - Aim * 18;
}

void ARougeFeedback::Wall(const FHitResult& Hit)
{
	Sound(TEXT("Wall"), FMath::FRandRange(.9f,1.1f));
	const FVector N = Hit.ImpactNormal;
	auto& Mark = Place(Marks, Hit.ImpactPoint + N * .2, {.25,6,6}, FLinearColor(.012,.008,.006), MarkLife);
	Mark.Mesh->SetWorldRotation(N.Rotation());
	for (int32 I = 0; I < 6; ++I)
	{
		auto& Chip = Place(Debris, Hit.ImpactPoint + N * 2, FVector(FMath::FRandRange(1.4f,3.8f)),
			I == 0 ? FLinearColor(3,1,.05) : FLinearColor(.24,.21,.18), BloodLife);
		Chip.Velocity = FMath::VRandCone(N, 1.3f) * FMath::FRandRange(100.f,320.f);
	}
}

void ARougeFeedback::Blood(FVector Point, FVector Direction, bool bKilled, bool bElite)
{
	Sound(bKilled ? TEXT("Kill") : TEXT("Impact"), bElite ? .8f : 1.f);
	const int32 Count = bKilled ? (bElite ? 36 : 26) : 9;
	for (int32 I = 0; I < Count; ++I)
	{
		const bool bArmor = bKilled && I % 3 == 0;
		const double Side = bArmor ? FMath::FRandRange(10.f,23.f) : FMath::FRandRange(3.f,8.f);
		const FVector Scatter = FMath::VRand();
		FLinearColor Color = I % 2 ? FLinearColor(1.15f,.005f,.01f) : FLinearColor(.44f,.003f,.008f);
		if (bArmor) Color = bElite ? FLinearColor(1,.44,.02) : FLinearColor(.06,.07,.09);
		auto& Piece = Place(Debris, Point + Scatter * (bKilled ? 30 : 9), FVector(Side),
			Color, bKilled ? DebrisLife : BloodLife);
		Piece.Velocity = Scatter * FMath::FRandRange(110.f,330.f) + Direction * (bKilled ? 125 : 45);
		Piece.Velocity.Z += bKilled ? 205 : 85;
	}
}

ARougeFeedback::FWindFx& ARougeFeedback::SpawnWindFx(const FVector& Pos0, const FVector& Pos1,
	const FVector& Scale0, const FVector& Scale1, const FRotator& Rot0, const FRotator& Rot1,
	const FLinearColor& Color, float Opacity0, float Opacity1, float Duration, float EaseTime)
{
	// 池上限 192 片；用满后循环覆盖最旧的一片
	constexpr int32 WindLimit = 192;
	FWindFx* Slot = nullptr;
	if (WindFx.Num() < WindLimit)
	{
		Slot = &WindFx.AddDefaulted_GetRef();
		Slot->Mesh = NewObject<UStaticMeshComponent>(this);
		Slot->Mesh->SetupAttachment(RootComponent);
		Slot->Mesh->SetStaticMesh(WindPlane);
		Slot->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slot->Mesh->SetGenerateOverlapEvents(false);
		Slot->Mesh->SetCastShadow(false);
		Slot->Mesh->SetTranslucentSortPriority(50);
		Slot->Mesh->RegisterComponent();
		Slot->Material = Slot->Mesh->CreateDynamicMaterialInstance(0, WindMaterial);
	}
	else
	{
		WindCursor = (WindCursor + 1) % WindLimit;
		Slot = &WindFx[WindCursor];
	}
	Slot->Pos0 = Pos0;
	Slot->Pos1 = Pos1;
	Slot->Scale0 = Scale0;
	Slot->Scale1 = Scale1;
	Slot->Rot0 = Rot0;
	Slot->Rot1 = Rot1;
	Slot->Color = Color;
	Slot->Opacity0 = Opacity0;
	Slot->Opacity1 = Opacity1;
	Slot->Duration = FMath::Max(0.02f, Duration);
	Slot->EaseTime = FMath::Max(0.01f, EaseTime);
	Slot->Time = 0.f;
	Slot->bActive = true;
	if (Slot->Material)
	{
		Slot->Material->SetVectorParameterValue(TEXT("Color"), Color);
		Slot->Material->SetScalarParameterValue(TEXT("Opacity"), Opacity0);
	}
	Slot->Mesh->SetWorldLocationAndRotation(Pos0, Rot0);
	Slot->Mesh->SetWorldScale3D(Scale0);
	Slot->Mesh->SetVisibility(true);
	return *Slot;
}

void ARougeFeedback::WindSlash(const FVector& Origin, const FVector& Direction, float Length, float Width)
{
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	FVector Dir = Direction;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	const float Yaw = Dir.Rotation().Yaw;
	const float W = FMath::Max(20.f, Width);
	const float L = FMath::Max(100.f, Length);
	// 1) 贴地风刃轨迹：沿施放方向迅速伸展的横向光带（暗青色）
	{
		const FVector Z(0.f, 0.f, -84.f);
		SpawnWindFx(Origin + Z + Dir * 30.f, Origin + Z + Dir * (L * 0.5f + 30.f),
			FVector(0.3f, W * 0.55f / 100.f, 1.f), FVector(L / 100.f, W * 0.55f / 100.f, 1.f),
			FRotator(0.f, Yaw, 0.f), FRotator(0.f, Yaw, 0.f),
			FLinearColor(0.18f, 0.95f, 1.50f), 0.45f, 0.f, 0.34f, 0.12f);
	}
	// 2) 贴地高亮窄带：强调「贯穿」的锋利中心线
	{
		const FVector Z(0.f, 0.f, -82.f);
		SpawnWindFx(Origin + Z + Dir * 30.f, Origin + Z + Dir * (L * 0.45f + 30.f),
			FVector(0.2f, W * 0.24f / 100.f, 1.f), FVector(L * 0.92f / 100.f, W * 0.24f / 100.f, 1.f),
			FRotator(0.f, Yaw, 0.f), FRotator(0.f, Yaw, 0.f),
			FLinearColor(1.30f, 4.6f, 6.2f), 0.95f, 0.f, 0.30f, 0.10f);
	}
	// 3) 竖直风刃锋面：宽=Width、高 140cm，从身前冲到最大长度（面向玩家可见）；
	//    后面叠两片错位残影，形成前快后慢的风刃层
	{
		const FVector Z(0.f, 0.f, -8.f);
		const FRotator BladeRot(0.f, Yaw + 90.f, 90.f);
		for (int32 Layer = 0; Layer < 3; ++Layer)
		{
			const float K = static_cast<float>(Layer);
			const float ScaleX = W * (1.45f - 0.18f * K) / 100.f;
			const float ScaleY = 1.4f - 0.25f * K;
			const float Alpha = 1.0f - 0.3f * K;
			const FLinearColor Color = Layer == 0 ? FLinearColor(1.35f, 4.9f, 6.6f) : FLinearColor(0.55f, 2.6f, 3.7f);
			SpawnWindFx(Origin + Z + Dir * FMath::Max(40.f, 70.f - 55.f * K), Origin + Z + Dir * FMath::Max(80.f, L - 75.f * K),
				FVector(ScaleX, ScaleY, 1.f), FVector(ScaleX, ScaleY, 1.f),
				BladeRot, BladeRot, Color, Alpha, 0.f, 0.30f + 0.04f * K, 0.20f);
		}
	}
}

void ARougeFeedback::WindTempest(const FVector& Origin, float Radius, bool bSecond)
{
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float R = FMath::Max(60.f, Radius);
	const int32 Segments = 24;
	const float Step = 2.f * PI / Segments;
	const float Arc = 2.f * PI * R / Segments;
	// 普通旋风斩：青白色环墙 + 贴地环带，顺时针扭转扩散；3 级回风二段：更亮、更白、反向旋转
	const FLinearColor WallColor = bSecond ? FLinearColor(1.30f, 4.2f, 5.4f) : FLinearColor(0.35f, 2.4f, 3.5f);
	const FLinearColor GroundColor = bSecond ? FLinearColor(1.00f, 3.4f, 4.2f) : FLinearColor(0.25f, 1.6f, 2.3f);
	const float Spin = bSecond ? -120.f : 80.f;
	const float StartRadius = R * (bSecond ? 0.30f : 0.40f);
	const float Duration = bSecond ? 0.38f : 0.42f;
	const float EaseTime = bSecond ? 0.14f : 0.16f;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * Step;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float AngleDeg = FMath::RadiansToDegrees(Angle);
		const FVector Pos0 = Origin + Radial * StartRadius;
		const FVector Pos1 = Origin + Radial * R;
		// 环墙：竖直切向面片（法线沿半径），高 130cm，中心在腰腹高度
		{
			const FVector Z(0.f, 0.f, -22.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.35f / 100.f, 1.3f, 1.f), FVector(Arc * 1.35f / 100.f, 1.3f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 90.f), FRotator(0.f, AngleDeg + 90.f + Spin, 90.f),
				WallColor, bSecond ? 0.92f : 0.95f, 0.f, Duration, EaseTime);
		}
		// 贴地环带：水平切向面片，让半径在地面上清晰可读
		{
			const FVector Z(0.f, 0.f, -86.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.35f / 100.f, 0.26f, 1.f), FVector(Arc * 1.35f / 100.f, 0.26f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 0.f), FRotator(0.f, AngleDeg + 90.f + Spin, 0.f),
				GroundColor, bSecond ? 0.62f : 0.55f, 0.f, Duration, EaseTime);
		}
	}
}

// =====================================================================
// 惊雷使（ARCH_02）特效：复用 M_WindFX + T_WindStreak 做黄白电弧
// =====================================================================

void ARougeFeedback::ThunderBolt(const FVector& Target)
{
	// 落雷：一串沿竖直方向抖动下落的亮黄方片（不透明、最醒目）+ 面向镜头的薄光晕 + 命中闪光
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	FVector P = Target + FVector(0.f, 0.f, 470.f);
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const FVector Next = Target + FVector(FMath::FRandRange(-26.f, 26.f), FMath::FRandRange(-26.f, 26.f),
			470.f - (Index + 1) * 47.f);
		Place(Marks, (P + Next) * .5f, FVector(13.f, 13.f, 58.f), Gold, .13f);
		P = Next;
	}
	Place(Marks, Target, FVector(36.f), FLinearColor(1.6f, 1.3f, 0.28f), .11f);
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	FVector CamLoc = Target + FVector(0.f, 0.f, 120.f);
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}
	FVector ToCam = CamLoc - Target;
	ToCam.Z = 0.f;
	const float FaceYaw = ToCam.IsNearlyZero() ? 0.f : ToCam.Rotation().Yaw + 90.f;
	const float Height = 460.f;
	const FVector Center = Target + FVector(0.f, 0.f, Height * 0.5f + 20.f);
	SpawnWindFx(Center, Center,
		FVector(1.5f, Height / 100.f, 1.f), FVector(1.0f, Height / 100.f, 1.f),
		FRotator(0.f, FaceYaw, 90.f), FRotator(0.f, FaceYaw, 90.f),
		FLinearColor(0.20f, 0.38f, 0.95f), 0.30f, 0.f, 0.22f, 0.05f);
	SpawnWindFx(Center, Center,
		FVector(0.8f, Height / 100.f, 1.f), FVector(0.3f, Height / 100.f, 1.f),
		FRotator(0.f, FaceYaw, 90.f), FRotator(0.f, FaceYaw, 90.f),
		FLinearColor(1.25f, 0.98f, 0.22f), 0.55f, 0.f, 0.20f, 0.05f);
}

void ARougeFeedback::ThunderArc(const FVector& From, const FVector& To, bool bSelfDetonate)
{
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	if (bSelfDetonate)
	{
		// 原地引爆：一圈向外炸开的亮黄碎片 + 命中闪光
		Place(Marks, From, FVector(34.f), FLinearColor(1.6f, 1.3f, 0.28f), .09f);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const float Angle = Index * 2.f * PI / 8.f + FMath::FRandRange(-0.2f, 0.2f);
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			Place(Marks, From + Out * FMath::FRandRange(34.f, 62.f) + FVector(0.f, 0.f, FMath::FRandRange(-10.f, 24.f)),
				FVector(16.f), Gold, .11f);
		}
		return;
	}
	// 两名敌人之间的弹射电弧：沿连线的亮黄方片折线 + 命中端闪光 + 薄光带
	const FVector Delta = To - From;
	const float Dist = Delta.Size2D();
	if (Dist < 8.f)
	{
		Place(Marks, To, FVector(20.f), Gold, .09f);
		return;
	}
	FVector Dir = Delta;
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	const FVector Perp(-Dir.Y, Dir.X, 0.f);
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Dist / 55.f), 3, 9);
	for (int32 Index = 1; Index <= Count; ++Index)
	{
		const float T = static_cast<float>(Index) / (Count + 1);
		const FVector Point = From + Delta * T + Perp * FMath::FRandRange(-18.f, 18.f)
			+ FVector(0.f, 0.f, FMath::FRandRange(-8.f, 16.f));
		Place(Marks, Point, FVector(15.f), Gold, .13f);
	}
	Place(Marks, To, FVector(26.f), FLinearColor(1.6f, 1.3f, 0.28f), .10f);
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float Yaw = Dir.Rotation().Yaw;
	const FVector Mid = From + Delta * .5f;
	SpawnWindFx(Mid, Mid,
		FVector(Dist / 100.f, 0.32f, 1.f), FVector(Dist / 100.f, 0.15f, 1.f),
		FRotator(0.f, Yaw, 90.f), FRotator(0.f, Yaw, 90.f),
		FLinearColor(0.20f, 0.38f, 0.95f), 0.32f, 0.f, 0.14f, 0.03f);
	SpawnWindFx(Mid, Mid,
		FVector(Dist / 100.f, 0.13f, 1.f), FVector(Dist / 100.f, 0.06f, 1.f),
		FRotator(0.f, Yaw, 90.f), FRotator(0.f, Yaw, 90.f),
		FLinearColor(1.25f, 0.98f, 0.22f), 0.6f, 0.f, 0.14f, 0.03f);
}

void ARougeFeedback::ThunderRing(const FVector& Origin, float Radius)
{
	// 雷环：贴地亮黄方片环（不透明，环绕玩家）+ 向外扩散的薄金环带与低矮电栅
	const FLinearColor Gold(1.35f, 1.02f, 0.16f);
	const float R = FMath::Max(60.f, Radius);
	const int32 Segments = 24;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * 2.f * PI / Segments;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Point = Origin + Radial * R;
		Place(Marks, FVector(Point.X, Point.Y, 8.f), FVector(26.f, 18.f, 8.f), Gold, .34f);
		Place(Marks, FVector(Point.X, Point.Y, 20.f), FVector(16.f, 12.f, 12.f),
			FLinearColor(1.05f, 0.82f, 0.15f), .30f);
	}
	if (!WindMaterial || !WindPlane)
	{
		return;
	}
	const float Step = 2.f * PI / Segments;
	const float Arc = 2.f * PI * R / Segments;
	const float StartRadius = R * 0.62f;
	const float GroundZ = 5.f - Origin.Z;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const float Angle = (Index + 0.5f) * Step;
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const float AngleDeg = FMath::RadiansToDegrees(Angle);
		const FVector Pos0 = Origin + Radial * StartRadius;
		const FVector Pos1 = Origin + Radial * R;
		{
			const FVector Z(0.f, 0.f, GroundZ);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.25f / 100.f, 0.28f, 1.f), FVector(Arc * 1.25f / 100.f, 0.28f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 0.f), FRotator(0.f, AngleDeg + 90.f, 0.f),
				FLinearColor(1.25f, 0.98f, 0.24f), 0.55f, 0.f, 0.30f, 0.12f);
		}
		{
			const FVector Z(0.f, 0.f, GroundZ + 18.f);
			SpawnWindFx(Pos0 + Z, Pos1 + Z,
				FVector(Arc * 1.25f / 100.f, 0.38f, 1.f), FVector(Arc * 1.25f / 100.f, 0.38f, 1.f),
				FRotator(0.f, AngleDeg + 90.f, 90.f), FRotator(0.f, AngleDeg + 90.f, 90.f),
				FLinearColor(0.20f, 0.38f, 0.95f), 0.34f, 0.f, 0.30f, 0.12f);
		}
	}
}

void ARougeFeedback::ThunderMarker(const FVector& Point)
{
	Place(Marks, Point, FVector(6.5f), FLinearColor(2.4f, 1.95f, 0.5f), .16f);
}

void ARougeFeedback::ThunderFatal(const FVector& Point)
{
	// 雷殛：自身落雷 + 8 道向外电弧 + 大闪光
	ThunderBolt(Point + FVector(0.f, 0.f, 20.f));
	Place(Marks, Point, FVector(54.f), FLinearColor(7.f, 6.f, 1.4f), .14f);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float Angle = Index * 2.f * PI / 8.f + 0.2f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		ThunderArc(Point, Point + Out * FMath::FRandRange(140.f, 210.f), false);
	}
}

void ARougeFeedback::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (FWindFx& Fx : WindFx)
	{
		if (!Fx.bActive)
		{
			continue;
		}
		Fx.Time += DeltaSeconds;
		const float Progress = FMath::Clamp(Fx.Time / Fx.Duration, 0.f, 1.f);
		const float EaseRaw = FMath::Clamp(Fx.Time / Fx.EaseTime, 0.f, 1.f);
		const float Ease = 1.f - FMath::Square(1.f - EaseRaw);   // 缓出：先快后慢
		const FVector Pos = FMath::Lerp(Fx.Pos0, Fx.Pos1, Ease);
		const FVector Scale = FMath::Lerp(Fx.Scale0, Fx.Scale1, Ease);
		const FRotator Rot = Fx.Rot0 + (Fx.Rot1 - Fx.Rot0) * Progress;
		const float Opacity = FMath::Lerp(Fx.Opacity0, Fx.Opacity1, Progress);
		Fx.Mesh->SetWorldLocationAndRotation(Pos, Rot);
		Fx.Mesh->SetWorldScale3D(Scale);
		if (Fx.Material)
		{
			Fx.Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		}
		if (Progress >= 1.f)
		{
			Fx.bActive = false;
			Fx.Mesh->SetVisibility(false);
		}
	}
	for (FPool* Pool : {&Debris, &Marks})
	{
		for (FPiece& Piece : Pool->Items)
		{
			if (Piece.Life <= 0) continue;
			Piece.Life -= DeltaSeconds;
			if (Piece.Life <= 0)
			{
				Piece.Mesh->SetVisibility(false);
				continue;
			}
			if (Pool == &Marks || Piece.bResting) continue;
			const FVector Start = Piece.Mesh->GetComponentLocation();
			Piece.Velocity.Z += GetWorld()->GetGravityZ() * DeltaSeconds;
			const FVector End = Start + Piece.Velocity * DeltaSeconds;
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				Piece.Mesh->SetWorldLocation(Hit.ImpactPoint + Hit.ImpactNormal * Piece.Mesh->Bounds.BoxExtent.GetMin());
				Piece.Velocity = Piece.Velocity.MirrorByVector(Hit.ImpactNormal) * .36;
				Piece.bResting = Piece.Velocity.SizeSquared() < FMath::Square(75.);
			}
			else
			{
				Piece.Mesh->SetWorldLocation(End);
				Piece.Mesh->AddLocalRotation(FRotator(360,180,470) * DeltaSeconds);
			}
		}
	}
}
