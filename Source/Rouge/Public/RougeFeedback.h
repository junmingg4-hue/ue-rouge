#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RougeFeedback.generated.h"

class USoundWave;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
struct FGreyboxTuningRow;

// 仅负责世界中的短时表现。两组循环复用的方块不参与伤害判定。
UCLASS()
class ARougeFeedback : public AActor
{
	GENERATED_BODY()

public:
	ARougeFeedback();
	void Initialize(const FGreyboxTuningRow& Settings);
	void Sound(FName Name, float Pitch = 1.f);
	void Eject(const FVector& Eye, const FVector& Aim);
	void Wall(const FHitResult& Hit);
	void Blood(FVector Point, FVector Direction, bool bKilled, bool bElite);
	void HeatMarker(FVector Point);
	void HeatBurst(FVector Point, float Radius);
	// 疾风剑豪技能特效：起风斩直线风刃 / 旋风斩范围环（bSecond = 3 级回风二段）
	void WindSlash(const FVector& Origin, const FVector& Direction, float Length, float Width);
	void WindTempest(const FVector& Origin, float Radius, bool bSecond);
	// 惊雷使技能特效：落雷 / 电弧弹射（bSelfDetonate = 原地引爆闪光）/ 雷环 / 电荷标记 / 雷殛
	void ThunderBolt(const FVector& Target);
	void ThunderArc(const FVector& From, const FVector& To, bool bSelfDetonate);
	void ThunderRing(const FVector& Origin, float Radius);
	void ThunderMarker(const FVector& Point);
	void ThunderFatal(const FVector& Point);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece
	{
		UStaticMeshComponent* Mesh = nullptr;
		FVector Velocity = FVector::ZeroVector;
		float Life = 0;
		bool bResting = false;
	};

	struct FPool
	{
		TArray<FPiece> Items;
		int32 Cursor = 0;
		int32 Limit = 0;
	};

	// 半透明自发光面片（M_WindFX + /Engine/BasicShapes/Plane）：按时间缓出插值位置/缩放，旋转与透明度按进度线性插值
	struct FWindFx
	{
		UStaticMeshComponent* Mesh = nullptr;
		UMaterialInstanceDynamic* Material = nullptr;
		FVector Pos0 = FVector::ZeroVector;
		FVector Pos1 = FVector::ZeroVector;
		FVector Scale0 = FVector::OneVector;
		FVector Scale1 = FVector::OneVector;
		FRotator Rot0 = FRotator::ZeroRotator;
		FRotator Rot1 = FRotator::ZeroRotator;
		FLinearColor Color = FLinearColor::White;
		float Opacity0 = 0;
		float Opacity1 = 0;
		float Duration = 0;
		float EaseTime = 0;
		float Time = 0;
		bool bActive = false;
	};

	FPool Debris;
	FPool Marks;
	TArray<FWindFx> WindFx;
	int32 WindCursor = 0;
	UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Sounds;
	UPROPERTY() TObjectPtr<UMaterialInterface> WindMaterial;
	UPROPERTY() TObjectPtr<UStaticMesh> WindPlane;
	float Volume = 0;
	float DebrisLife = 0;
	float MarkLife = 0;
	float BloodLife = 0;
	FPiece& Place(FPool& Pool, FVector Point, FVector Size, FLinearColor Color, float Life);
	FWindFx& SpawnWindFx(const FVector& Pos0, const FVector& Pos1, const FVector& Scale0, const FVector& Scale1,
		const FRotator& Rot0, const FRotator& Rot1, const FLinearColor& Color, float Opacity0, float Opacity1,
		float Duration, float EaseTime);
};
