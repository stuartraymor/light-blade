#include "Player/DBHero.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Player/DBAnimInstance.h"
#include "Player/DBCast.h"
#include "Effects/DBBladeTrail.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "DBAssets.h"
#include "Creatures/DBMonster.h"
#include "World/DBWorld.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"

using namespace dblade;
void DressCastHair(UPoseableMeshComponent* Body,const FString& Style);

namespace
{
	constexpr float WalkSpeed = 260.f, JogSpeed = 420.f, SprintSpeed = 720.f, StepSpeed = 400.f, DodgeSpeed = 780.f;

	// Weapon grip in the right hand, from SourceAssets/models/grip.json, changed from glTF axes to Unreal's.
	FTransform GripTransform()
	{
		auto Axis = [](double X, double Y, double Z) { return FVector(X, Z, Y); };
		const FVector X = Axis(0.7466, -0.6650, 0.0180);
		const FVector Up = Axis(0.3174, 0.3799, 0.8688);
		const FMatrix Rotation = FRotationMatrix::MakeFromZX(Up, X);
		return FTransform(Rotation.Rotator(), Axis(-0.0183, -0.0668, 0.0665) * 100.0);
	}
}

ADBHero::ADBHero()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Stand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stand"));
	Stand->SetupAttachment(RootComponent);
	Stand->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blade->SetupAttachment(Body);

	BladeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BladeLight"));
	BladeLight->SetupAttachment(RootComponent);
	BladeLight->SetRelativeLocation(FVector(90.f, 30.f, 130.f));
	BladeLight->SetUseInverseSquaredFalloff(false);
	BladeLight->SetIntensityUnits(ELightUnits::Unitless);
	BladeLight->SetLightFalloffExponent(2.4f);
	BladeLight->SetSourceRadius(18.f);
	BladeLight->SetIntensity(0.f);
	BladeLight->SetAttenuationRadius(360.f);
	BladeLight->SetCastShadows(false);

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(RootComponent);
	Boom->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	Boom->SetUsingAbsoluteRotation(true);
	Boom->TargetArmLength = 420.f;
	Boom->SocketOffset = FVector(0.f, 45.f, 25.f);
	Boom->bDoCollisionTest = false; // Animate keeps the camera above the ground
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 12.f;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom);
	Camera->SetFieldOfView(72.f);
}

void ADBHero::BeginPlay()
{
	Super::BeginPlay();
	// Evaluate this frame's pinned attack pose after the combat simulation.
	if (auto* Mode = GetWorld()->GetAuthGameMode()) Body->AddTickPrerequisiteActor(Mode);
	if (USkeletalMesh* Mesh = DBAssets::Find<USkeletalMesh>(TEXT("Hero/hero")))
	{
		Body->SetSkeletalMeshAsset(Mesh);
		Body->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
		for (int32 Slot = 0; Slot < Mesh->GetMaterials().Num(); ++Slot)
		{
			const FString Name = Mesh->GetMaterials()[Slot].MaterialSlotName.ToString();
			if (Name.StartsWith(TEXT("hair_")) && Name != TEXT("hair_short")) Body->ShowMaterialSection(Slot, Slot, false, 0);
		}
	}
	else
	{
		Stand->SetStaticMesh(DBAssets::Shape(TEXT("Cylinder")));
		Stand->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
		Stand->SetRelativeScale3D(FVector(0.45f, 0.45f, 1.8f));
	}

	UStaticMesh* Sword = DBAssets::Mesh(TEXT("sword"));
	Blade->SetStaticMesh(Sword ? Sword : DBAssets::Shape(TEXT("Cube")));
	if (Body->GetSkeletalMeshAsset())
	{
		Blade->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
		Blade->SetRelativeTransform(GripTransform());
	}
	else
	{
		Blade->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		Blade->SetRelativeLocation(FVector(45.f, 35.f, 100.f));
	}
	if (!Sword) Blade->SetRelativeScale3D(FVector(0.05f, 0.02f, 1.f));
	// Load the effect material alongside the sword, before the first swing.
	BladeTrail=NewObject<UDBBladeTrail>(this);
	BladeTrail->SetupAttachment(RootComponent);
	BladeTrail->RegisterComponent();
	BladeTrail->BindSword(Blade.Get());
	if (GetWorld()->GetMapName().EndsWith(TEXT("Frontier")))
	{
		CameraPitch=-10.5f;
		// Travel can move the pawn several kilometres in a frame. Keep
		// the lag pivot near the new arrival, even after a long jump.
		// The steady sprint lag at 1080 cm/s and speed 12 is under 90 cm.
		Boom->CameraLagMaxDistance=110.f;
		Camera->SetFieldOfView(68.f);
		ChangeAppearance();
	}
}

void ADBHero::CalcCamera(float DeltaTime, FMinimalViewInfo& View)
{
	Super::CalcCamera(DeltaTime,View);
	// The lagged shoulder socket can still move through a window jamb
	// after the centreline test. Clip the final ray against real triangles,
	// ignoring the hero and hollow simple collision hulls around the map.
	const FVector Pivot=Boom->GetComponentLocation();
	FHitResult Wall;
	if(GetWorld()->LineTraceSingleByChannel(Wall,Pivot,View.Location,ECC_Camera,
		FCollisionQueryParams(NAME_None,true,this)))
	{
		const FVector Ray=View.Location-Pivot;
		View.Location=Pivot+Ray.GetSafeNormal()*FMath::Max(0.f,Wall.Distance-13.f);
	}
	// A wall can leave the lens inside the hood. Only hide the hero for
	// the owning view. Preserve equipment visibility and use a wider exit
	// threshold to prevent toggling on the uneven edges of stone walls.
	if (auto* PC=Cast<APlayerController>(GetController()))
	{
		const double ClearanceSq=FVector::DistSquared(Pivot,View.Location);
		if (ClearanceSq < 65.*65.) PC->HiddenActors.AddUnique(this);
		else if (!PC->HiddenActors.IsEmpty() && ClearanceSq > 85.*85.)
			PC->HiddenActors.Remove(this);
	}
}

void ADBHero::ChangeAppearance()
{
	if (!Body->GetSkeletalMeshAsset()) return;
	if (!Champion)
	{
		auto* Fresh=DBCast::Figure(TEXT("dawn"));
		auto* Mesh=Fresh ? Fresh : DBAssets::Find<USkeletalMesh>(TEXT("Trial/Cast/dawn/dawn/SkeletalMeshes/dawn"));
		if (!Mesh) return;
		UDBCastFigure* Figure=Fresh ? NewObject<UDBCastFigure>(this) : nullptr;
		Champion=Figure ? static_cast<UPoseableMeshComponent*>(Figure) : NewObject<UPoseableMeshComponent>(this);
		Champion->SetupAttachment(RootComponent);
		Champion->SetRelativeRotation(Body->GetRelativeRotation());
		Champion->SetSkinnedAssetAndUpdate(Mesh);
		Dress(Champion,TEXT("Dawn"));
		Champion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Champion->RegisterComponent();
		if (Figure) Figure->Wear(Body,TEXT("dawn"));
		else DressCastHair(Champion,TEXT("Dawn"));
		const auto& Ref=Mesh->GetRefSkeleton();
		for (int I=0; I<Ref.GetNum(); ++I) SourceBones.Add(Body->GetBoneIndex(Ref.GetBoneName(I)));
		Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	bChampion=!bChampion;
	Body->SetVisibility(!bChampion);
	Champion->SetVisibility(bChampion);
	for(USceneComponent* Accessory:Champion->GetAttachChildren())
		if(Accessory->ComponentHasTag(TEXT("Attire"))) Accessory->SetVisibility(bChampion);
	ShowTraveller(!bChampion);
	Blade->AttachToComponent(bChampion ? static_cast<USceneComponent*>(Champion.Get()) : Body.Get(),
		FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
	FTransform Grip=GripTransform();
	if (bChampion) Grip.ScaleTranslation(.88f);
	if (UStaticMesh* Steel=DBCast::Prop(bChampion ? TEXT("dawn_sword") : TEXT("kaelen_sword"))) Blade->SetStaticMesh(Steel);
	Blade->SetVisibility(true);
	Blade->SetRelativeTransform(Grip);
}

UAnimSequence* ADBHero::Clip(FName Name)
{
	if (const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name)) return *Found;
	UAnimSequence* Loaded = DBAssets::Find<UAnimSequence>(TEXT("Hero/A_") + Name.ToString());
	Clips.Add(Name, Loaded);
	return Loaded;
}

void ADBHero::SelectElement(EDBElement Choice)
{
	Element=Choice;
	UE_LOG(LogTemp,Display,TEXT("Element selected: %s"),DBElementProfile(Element).Name);
}

void ADBHero::RefreshStats()
{
	Rules.MaxHealth = Hero::MaxHealthAtLevel(Record.Level);
	Rules.BladeAttack = Hero::BladeAttackAt(1, FMath::Clamp(Record.Weapon,0,8));
}

void ADBHero::Apply(const FDBHeroRecord& In)
{
	Record = In;
	PeaceFrames=0;
	LastFocus=-1.f;
	Element=static_cast<EDBElement>(FMath::Clamp(In.ElementIndex,0,4));
	Rules.HealingPractice=FMath::Clamp(In.HealingPractice,0,12);
	Rules.WardPractice=FMath::Clamp(In.WardPractice,0,12);
	RefreshStats();
	Rules.Health = FMath::Clamp(In.Health, 1.f, Rules.MaxHealth);
	Rules.Stamina = In.Stamina;
	Rules.Focus = In.Focus;
	Rules.Reset();
	Disengage();
	Steer = FVector::ZeroVector;
	bTravelSprint = false;
	SpeedNow = SprintBlend = 0.f;
	Freeze = 0;
	SetActorLocationAndRotation(In.Location, FRotator(0.f, In.Yaw, 0.f));
	CameraYaw = In.Yaw;
	KickOffset = FRotator::ZeroRotator;
}

FDBHeroRecord ADBHero::Capture() const
{
	FDBHeroRecord Out = Record;
	Out.ElementIndex=static_cast<int32>(Element);
	Out.HealingPractice=Rules.HealingPractice;
	Out.WardPractice=Rules.WardPractice;
	Out.Location = GetActorLocation();
	Out.Yaw = GetActorRotation().Yaw;
	Out.Health = Rules.Health;
	Out.Stamina = Rules.Stamina;
	Out.Focus = Rules.Focus;
	return Out;
}

void ADBHero::AddExperience(int32 Amount)
{
	Record.Experience += Amount;
	while (Record.Level < 90 && Record.Experience >= ExperienceToNext(Record.Level))
	{
		Record.Experience -= ExperienceToNext(Record.Level);
		++Record.Level;
		RefreshStats();
		Rules.Health = Rules.MaxHealth;
	}
}

void ADBHero::Engage(ADBMonster* Monster)
{
	Target = Monster;
	bApproachTarget = Monster != nullptr;
	AwayFrames = 0;
	Rules.Engaged = Monster != nullptr;
}

void ADBHero::Disengage() { Engage(nullptr); }

ADBMonster* ADBHero::GetTarget() const
{
	ADBMonster* Monster = Target.Get();
	return Monster && Monster->Alive() ? Monster : nullptr;
}

float ADBHero::BestDistance() const
{
	return Rules.Held == Weapon::Staff ? 900.f : Rules.Held == Weapon::Fists ? 120.f : 210.f;
}

HeroEvents ADBHero::Step(const ADBWorld& World, bool bInFight)
{
	bInFightNow = bInFight;
	// On the Frontier a click selects a target, never a walking destination.
	// The original arena retains click-to-approach until manual steering.
	if (World.bFrontier || !Steer.IsNearlyZero()) bApproachTarget = false;
	if (Freeze > 0) { --Freeze; return HeroEvents(); }

	ADBMonster* Enemy = GetTarget();
	if (!Enemy && Rules.Engaged) Disengage();
	const FVector ToEnemy = Enemy ? (Enemy->GetActorLocation() - GetActorLocation()) * FVector(1.f, 1.f, 0.f) : FVector::ZeroVector;
	const float Distance = ToEnemy.Size();

	// Steering away for a third of a second stops the attack.
	const bool bAway = Enemy && !Steer.IsNearlyZero() && (Steer | ToEnemy.GetSafeNormal()) < -0.2f;
	AwayFrames = bAway ? AwayFrames + 1 : 0;
	if (AwayFrames >= 20) { Disengage(); Enemy = nullptr; }

	// The dragon keeps to its pool and its neck fills the last metres, so blows start from further off.
	const float Girth = Enemy && Enemy->Rules.Kind == Species::Dragon ? 180.f : 0.f;
	Rules.TargetInReach = Enemy && !bAway && Distance < BestDistance() + 60.f + Girth;
	Rules.TargetBroken = Enemy && Enemy->Rules.State == MonsterState::Broken && Distance < 320.f;
	const HeroEvents Events = Rules.Tick();
	// The normal combat trickle stops at 25. In open country a player
	// must also be able to practise the 50 and 75 Focus casts.
	if (bInFight || Enemy || Rules.State!=HeroState::Ready || Rules.Focus<LastFocus)
		PeaceFrames=0;
	else if (PeaceFrames<2*TicksPerSecond)
		++PeaceFrames;
	else
		Rules.Focus=FMath::Min(100.f,Rules.Focus+10.f/TicksPerSecond);
	LastFocus=Rules.Focus;

	FVector Face = GetActorForwardVector();
	FVector Velocity = FVector::ZeroVector;
	if (Events.DefenceStarted && Rules.State == HeroState::Dodging)
	{
		DodgeDirection = !Steer.IsNearlyZero() ? Steer.GetSafeNormal() : Enemy ? -ToEnemy.GetSafeNormal() : -GetActorForwardVector();
	}

	if (Rules.State != HeroState::Ready || Steer.IsNearlyZero() || bInFight || Enemy)
		SprintBlend = 0.f;
	else
		SprintBlend = FMath::FInterpConstantTo(SprintBlend, bTravelSprint ? 1.f : 0.f,
			1.f / TicksPerSecond, bTravelSprint ? 2.f : 4.f);

	switch (Rules.State)
	{
	case HeroState::Ready:
		if (!Steer.IsNearlyZero())
		{
			const float Pace=FMath::Lerp(JogSpeed,1.5f*SprintSpeed,FMath::SmoothStep(0.f,1.f,SprintBlend));
			Velocity = Steer.GetClampedToMaxSize(1.f) * Pace * Rules.MoveScale();
			Face = Steer.GetSafeNormal();
		}
		else
		{
			if (Enemy)
			{
				Face = ToEnemy.GetSafeNormal();
				if (bApproachTarget && Distance > BestDistance()) Velocity = Face * FMath::Min(StepSpeed, (Distance - BestDistance()) * TicksPerSecond);
			}
		}
		break;
	case HeroState::Attacking:
	{
		const MoveData& Move = GetMove(Rules.Current);
		if (Rules.Frame <= Move.Startup)
		{
			const FVector Toward = Enemy ? ToEnemy : (AimPoint - GetActorLocation()) * FVector(1.f, 1.f, 0.f);
			if (Move.Damage > 0.f && !Toward.IsNearlyZero()) Face = Toward.GetSafeNormal();
			// Match the melee hit allowance in DBGameMode. An out-of-range
			// swing must not pull the player towards a distant selection.
			const bool InArcRange = Distance < Move.Range * 100.f + 40.f;
			if (Enemy && Move.Range < 5.f && Distance > 170.f &&
				(!World.bFrontier || (Move.Damage > 0.f && InArcRange && !bAway)))
				Velocity = Face * FMath::Min(330.f, (Distance - 170.f) * TicksPerSecond);
		}
		if (Rules.Current == Move::Mend) Velocity = Steer * WalkSpeed;
		break;
	}
	case HeroState::Warding:
		if (Enemy) Face = ToEnemy.GetSafeNormal();
		Velocity = Steer * WalkSpeed * 0.5f;
		break;
	case HeroState::Dodging:
		Velocity = DodgeDirection * DodgeSpeed * FMath::Clamp(1.f - (Rules.Frame - 14) / 14.f, 0.f, 1.f);
		break;
	default: break;
	}

	const FVector Previous = GetActorLocation();
	const float TurnRate=!Enemy && Rules.State==HeroState::Attacking ? 1440.f : 900.f;
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, Face.Rotation().Yaw, 0.f), 1.f / TicksPerSecond, TurnRate));
	// The ground sets the pace of a journey. A fight keeps its own timing.
	if (Rules.State == HeroState::Ready && !bInFight && !Enemy && !Steer.IsNearlyZero()) Velocity *= World.Footing(Previous, Steer);
	FVector Next = Previous + Velocity / TicksPerSecond;
	if (Enemy)
	{
		const FVector Apart = (Next - Enemy->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
		if (Apart.Size() < 105.f && !Apart.IsNearlyZero()) Next += Apart.GetSafeNormal() * (105.f - Apart.Size());
	}
	const FVector Landing = World.MoveOnGround(Previous, Next, 35.f);
	if (!World.TooDeep(Previous, Landing)) SetActorLocation(Landing);
	// Drive feet and mantle from resolved ground travel. Enemy separation
	// and collision recovery alone should never start a running cycle.
	const float RequestedSpeed = float(Velocity.Size2D());
	const float GroundSpeed = float(FVector::Dist2D(Previous, GetActorLocation()) * TicksPerSecond);
	const float ResolvedSpeed = FMath::Min(RequestedSpeed, GroundSpeed);
#if !UE_BUILD_SHIPPING
	if ((SpeedNow > 20.f) != (ResolvedSpeed > 20.f))
	{
		UE_LOG(LogTemp, Display, TEXT("HeroMove %s speed=%.1f requested=%.1f steer=%s approach=%d state=%d at=%s"),
			ResolvedSpeed > 20.f ? TEXT("start") : TEXT("stop"), ResolvedSpeed, RequestedSpeed,
			*Steer.ToString(), int32(bApproachTarget), int32(Rules.State), *GetActorLocation().ToString());
	}
#endif
	SpeedNow = ResolvedSpeed;
	return Events;
}

void ADBHero::TurnCamera(float Yaw, float Pitch)
{
	ManualLookUntil = GetWorld()->GetRealTimeSeconds() + 1.5;
	CameraYaw = FRotator::NormalizeAxis(CameraYaw + Yaw);
	CameraPitch = FMath::Clamp(CameraPitch + Pitch, -72.f, 75.f);
}

void ADBHero::Kick(const FVector& Direction, float Degrees)
{
	const FVector Local = FRotator(0.f, CameraYaw, 0.f).UnrotateVector(Direction);
	KickOffset += FRotator(-Local.X * Degrees, Local.Y * Degrees, 0.f);
}

void ADBHero::ShowDefence(bool bPerfect)
{
	BladeLight->SetLightColor(bPerfect ? FLinearColor(1.f, 0.9f, 0.6f) : FLinearColor(0.6f, 0.8f, 1.f));
	BladeLight->SetIntensity(bPerfect ? 3.85f : 1.65f);
}

void ADBHero::Dress(UPoseableMeshComponent* Outfit,const FString& Style)
{
	auto* Mesh=Outfit->GetSkinnedAsset();
	for (int I=0; I<Mesh->GetMaterials().Num(); ++I)
	{
		FString Part=Mesh->GetMaterials()[I].MaterialSlotName.ToString();
		if (!Part.RemoveFromStart(TEXT("lbc_"))) continue;
		const bool Dyed=Part.StartsWith(TEXT("hair")) || Part==TEXT("navy") || Part==TEXT("white") || Part==TEXT("steel");
		const FString Palette=Dyed ? Style : FString(TEXT("Dawn"));
		if (auto* Finish=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_")+Palette+TEXT("_")+Part))
			Outfit->SetMaterial(I,Finish);
	}
}

void ADBHero::TransferPose(USkeletalMeshComponent* Driver,UPoseableMeshComponent* Outfit,const TArray<int32>& Map)
{
	// The new figures copy the pose themselves, after the animation.
	if (Outfit->IsA<UDBCastFigure>()) return;
	// Transfer local rotations while keeping the swordswoman's own limb lengths.
	if (Outfit->BoneSpaceTransforms.Num()==Map.Num())
	{
		const auto& Source=Driver->GetBoneSpaceTransforms();
		const auto& Bind=Driver->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
		const auto& Rest=Outfit->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
		for (int I=0; I<Map.Num(); ++I)
		{
			int J=Map[I];
			if (!Source.IsValidIndex(J)) continue;
			auto& Bone=Outfit->BoneSpaceTransforms[I];
			Bone.SetRotation((Source[J].GetRotation()*Bind[J].GetRotation().Inverse()*Rest[I].GetRotation()).GetNormalized());
			Bone.SetTranslation(Rest[I].GetTranslation()+(Source[J].GetTranslation()-Bind[J].GetTranslation())*.89);
		}
		Outfit->MarkRefreshTransformDirty();
	}
}

void ADBHero::Animate(float DeltaSeconds, const ADBWorld& World)
{
	if (bChampion) TransferPose(Body,Champion,SourceBones);
	// Camera
	KickOffset = FMath::RInterpTo(KickOffset, FRotator::ZeroRotator, DeltaSeconds, 16.f);
	if (const ADBMonster* Enemy = GetTarget(); Enemy && GetWorld()->GetRealTimeSeconds() >= ManualLookUntil)
	{
		const float Wanted = (Enemy->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		const float Turn = FMath::FindDeltaAngleDegrees(CameraYaw, Wanted);
		if (FMath::Abs(Turn) > 18.f) CameraYaw += (Turn - FMath::Sign(Turn) * 18.f) * FMath::Min(1.f, DeltaSeconds * 2.5f);
	}
	// Look down on a fallen hero, so that the body stays in the picture.
	if (Rules.State == HeroState::Dead) CameraPitch = FMath::FInterpTo(CameraPitch, -28.f, DeltaSeconds, 2.f);
	Boom->SetWorldRotation(FRotator(CameraPitch, CameraYaw, 0.f) + KickOffset);
	const float Down = FMath::Sin(FMath::DegreesToRadians(FMath::Max(0.f, CameraPitch)));
	// The 3.53 m antlers otherwise cross the top HUD at sword range.
	// Frame the whole silhouette without steering the player's pitch or
	// changing the saved zoom. Ignore the alternating steps of a lunge.
	const ADBMonster* FocusEnemy=GetTarget();
	const bool TallTarget=World.bFrontier && FocusEnemy && FocusEnemy->Rules.Kind==Species::Wendigo &&
		Rules.State!=HeroState::Dead;
	const float FrameWeight=TallTarget ?
		1.f-FMath::SmoothStep(4.f,18.f,FMath::Abs(CameraPitch+10.5f)) : 0.f;
	TallTargetBlend=FMath::Lerp(TallTargetBlend,FrameWeight,1.f-FMath::Exp(-5.f*DeltaSeconds));
	const float CombatDistance=420.f+240.f*TallTargetBlend;
	const float Distance=bInFightNow || FocusEnemy || TallTargetBlend>.001f ?
		FMath::Max(CombatDistance,ViewDistance) : ViewDistance;
	const float Close=1.f-FMath::SmoothStep(130.f,420.f,Distance);
	Boom->SocketOffset=FVector(0,45.f*(1.f-Close),FMath::Lerp(World.bFrontier ? 14.f : 25.f,8.f,Close));
	// Slide out alongside the hood when the ground limits upward orbit.
	const float Sky = FMath::SmoothStep(10.f, 55.f, CameraPitch);
	Boom->SocketOffset.Y = FMath::Lerp(float(Boom->SocketOffset.Y), 82.f, Sky);
	// With a 140 cm pivot the old 130 cm drop put the lens among
	// the seed heads. Limit descent without restricting upward rotation.
	const float Drop=World.bFrontier ? 48.f : 130.f-25.f*Sky;
	float Wanted = FMath::Min(Distance, Down > 0.02f ? Drop / Down : Distance);
	Wanted = World.ClearDistance(GetActorLocation(), FRotator(0.f, CameraYaw, 0.f).Vector() * -1.f, Wanted);
	// Move in at once when something is in the way, and drift back out.
	ArmLength = Wanted < Distance && Wanted < ArmLength ? Wanted : FMath::FInterpTo(ArmLength, Wanted, DeltaSeconds, 7.f);
	const float ExtraRoom=TallTargetBlend*FMath::SmoothStep(330.f,550.f,ArmLength);
	Boom->SocketOffset.Z+=46.f*ExtraRoom;
	Boom->SocketOffset.Y+=31.f*ExtraRoom;
	// Pull the shoulder offset in with the camera at a doorway.
	if(World.bFrontier)
		Boom->SocketOffset.Y*=FMath::SmoothStep(40.f,170.f,ArmLength);
	// At steep pitch the orbit is short even in open air. Keep the cape
	// clear of the sky, reducing the offset again if a wall clips the arm.
	if (World.bFrontier && CameraPitch > 5.f)
	{
		const float Clear = FMath::SmoothStep(16.f,48.f,ArmLength);
		Boom->SocketOffset.Y = FMath::Lerp(float(Boom->SocketOffset.Y), 155.f * Clear,
			FMath::SmoothStep(5.f, 39.f, CameraPitch));
	}
	Boom->TargetArmLength = ArmLength;

	AnimateHealing();
	AnimateCast();
	AnimateShield();
	if (Rules.Current==Move::LightLance || Rules.Current==Move::Crescent)
	{
		const float Release=GetMove(Rules.Current).Startup;
		const float Charge=FMath::SmoothStep(0.f,Release,float(Rules.Frame));
		const float Tail=1.f-FMath::SmoothStep(Release,Release+16.f,float(Rules.Frame));
		BladeLight->SetLightColor(FLinearColor::FromSRGBColor(DBElementProfile(Element).Edge));
		BladeLight->SetIntensity(4.7f*Charge*Tail);
	}
	else if (Rules.Current == Move::DawnSurge || (Rules.MendRemaining() > 0 && (Rules.State == HeroState::Ready || Rules.Current == Move::Mend)))
	{
		const bool Surge=Rules.Current==Move::DawnSurge;
		const float Fade=Surge ? FMath::SmoothStep(0.f,40.f,float(Rules.Frame))*
			(1.f-FMath::SmoothStep(99.f,120.f,float(Rules.Frame))) : FMath::SmoothStep(0.f,30.f,float(Rules.MendRemaining()));
		BladeLight->SetLightColor(Surge ? FLinearColor(1.f,.69f,.22f) : FLinearColor(.26f,1.f,.64f));
		BladeLight->SetIntensity(Fade*(Surge?6.f:2.4f));
	}
	else if (Rules.ShieldFrames > 0 && Rules.ShieldPoints > 0.f)
	{
		// The ward warms the ground around it and flares when it is struck.
		const float Struck = FMath::Square(Rules.ShieldImpact / 18.f);
		BladeLight->SetLightColor(FLinearColor(1.f, .76f, .38f));
		BladeLight->SetIntensity(FMath::SmoothStep(0.f, 27.f, float(Rules.ShieldFrames)) * (Rules.WardCastRank >= 3 ? 2.4f : 1.3f) + 4.f * Struck);
	}
	else
	{
		const float BladeFade = BladeLight->Intensity * FMath::Exp(-9.f * DeltaSeconds);
		BladeLight->SetIntensity(BladeFade > .01f ? BladeFade : 0.f);
	}

	UDBAnimInstance* Anim = Cast<UDBAnimInstance>(Body->GetAnimInstance());
	if (!Anim) return;

	FName Name = TEXT("idle");
	float Pinned = -1.f, Rate = 1.f, Blend = 0.12f;
	bool bLoop = true;
	switch (Rules.State)
	{
	case HeroState::Attacking:
	{
		static const TMap<dblade::Move, FName> Names = {
			{ Move::Light1, TEXT("light1") }, { Move::Light2, TEXT("light2") }, { Move::Light3, TEXT("light3") },
			{ Move::Heavy, TEXT("heavy") }, { Move::ChargedHeavy, TEXT("heavy") }, { Move::Palm, TEXT("palm") }, { Move::Kick, TEXT("kick") },
			{ Move::Crescent, TEXT("crescent") }, { Move::LightLance, TEXT("cast") }, { Move::Finisher, TEXT("heavy") },
			{ Move::Mend, TEXT("cast") }, { Move::DawnSurge, TEXT("surge") } };
		Name = Names.FindRef(Rules.Current);
		// Shorter moves borrow authored clips. Match impact, then release
		// and recovery, without moving damage or healing off simulation ticks.
		float PoseFrame=Rules.Frame;
		// The authored clips in build_humans.py reach the target later than
		// the first active tick. Freeze at the crossing, not in the backswing.
		auto AlignStrike=[&](float Crossing,float Last)
		{
			const auto& Data=GetMove(Rules.Current);
			const float Hit=Data.Startup;
			PoseFrame=PoseFrame<=Hit ? PoseFrame*Crossing/Hit :
				FMath::Lerp(Crossing,Last,(PoseFrame-Hit)/(Data.Length()-Hit));
		};
		// The diagonal cut drops from shoulder to muzzle height between
		// authored frames 11 and 13. Hold the last forward-facing pose.
		if (Rules.Current==Move::Light1) AlignStrike(12.25f,32.f);
		else if (Rules.Current==Move::Light2) AlignStrike(10.f,31.f);
		else if (Rules.Current==Move::Light3) AlignStrike(14.f,39.f);
		else if (Rules.Current==Move::Heavy || Rules.Current==Move::ChargedHeavy) AlignStrike(21.f,52.f);
		else if (Rules.Current==Move::Finisher || Rules.Current==Move::Mend)
		{
			const bool Heal=Rules.Current==Move::Mend;
			const float Contact=GetMove(Rules.Current).Startup;
			const float Release=Heal ? 12.f : 20.f;
			const float HoldEnd=Heal ? 50.f : 24.f;
			const float Last=Heal ? 74.f : 52.f;
			const float Duration=GetMove(Rules.Current).Length();
			if (PoseFrame<=Contact) PoseFrame*=20.f/Contact;
			else if (PoseFrame<=Release) PoseFrame=FMath::Lerp(20.f,HoldEnd,(PoseFrame-Contact)/(Release-Contact));
			else PoseFrame=FMath::Lerp(HoldEnd,Last,(PoseFrame-Release)/(Duration-Release));
		}
		// Hang at the top of the swing, then let the blade go. It still crosses the target on the first active tick.
		static const bool OldMotion=FParse::Param(FCommandLine::Get(),TEXT("OldMotion"));
		if (const double Swung=dbweight::SwingClock(Rules.Current,Rules.Frame); Swung>=0. && !OldMotion) PoseFrame=float(Swung);
		Pinned = PoseFrame / static_cast<float>(TicksPerSecond);
		Blend = 0.06f;
		bLoop = false;
		break;
	}
	case HeroState::Warding: Name = TEXT("ward"); Blend = 0.05f; bLoop = false; break;
	case HeroState::Dodging: Name = TEXT("roll"); Blend = 0.05f; bLoop = false; Rate = 1.8f; break;
	case HeroState::Flinching: Name = TEXT("hit"); Blend = 0.05f; bLoop = false; Rate = 1.6f; break;
	case HeroState::Dead: Name = TEXT("death"); bLoop = false; break;
	default:
		if (SpeedNow > 500.f) { Name = TEXT("sprint"); Rate=FMath::Clamp(SpeedNow/SprintSpeed,1.f,1.5f); }
		else if (SpeedNow > 300.f) Name = TEXT("jog");
		else if (SpeedNow > 20.f) Name = TEXT("walk");
		else if (bInFightNow || Rules.Engaged) Name = TEXT("guard");
		break;
	}
	Anim->Play(Clip(Name), Blend);
	Anim->Advance(Freeze > 0 ? 0.f : DeltaSeconds, Rate, bLoop, Pinned);

	dbweight::HeroMoment Moment;
	Moment.State=Rules.State; Moment.Move=Rules.Current; Moment.Frame=Rules.Frame;
	const FVector Stood=GetActorLocation();
	Moment.Place={ Stood.X,Stood.Y,Stood.Z }; Moment.Yaw=GetActorRotation().Yaw;
	Moment.Held=Freeze>0; Moment.Fight=bInFightNow;
	Moment.Stamina=FMath::Clamp(Rules.Stamina/100.f,0.f,1.f);
	Moment.Health=Rules.Health/FMath::Max(1.f,Rules.MaxHealth);
	Anim->Lean=Heft.Advance(Moment,DeltaSeconds);
	static const bool Plain=FParse::Param(FCommandLine::Get(),TEXT("OldMotion"));
	if (Plain) Anim->Lean.Active=false;
}
