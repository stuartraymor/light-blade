#include "Creatures/DBMonster.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Encounters/DBPatrols.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DBAnimInstance.h"
#include "Player/DBCast.h"
#include "Player/HeroWeight.h"
#include "ReferenceSkeleton.h"

// The people among the enemies: bandits, their captain and the fort guards,
// after the duels and the camp pictures in Reference Art. The hidden hero body
// plays the clips, the costumed figure copies them, and the grips, the shield
// and the bow are laid over the clip here. The rules are in CombatCore.

using namespace dblade;

namespace
{
	enum class ECarry : uint8 { Hip, Shoulder, Upright };
	struct FOutlawKit
	{
		const TCHAR* Figure;
		const TCHAR* Weapon;
		const TCHAR* Other;
		float Size;
		float SecondGrip;	// where the left hand holds the same weapon, cm from the right
		ECarry Carry;
	};
	const FOutlawKit& OutlawKit(Species Kind)
	{
		static const FOutlawKit Kits[] = {
			{ TEXT("reaver"),    TEXT("reaver_sword"),       nullptr,                  1.02f,   0.f, ECarry::Hip },
			{ TEXT("cutthroat"), TEXT("cutthroat_falchion"), nullptr,                  .98f,    0.f, ECarry::Hip },
			{ TEXT("axeman"),    TEXT("axeman_axe"),         nullptr,                  1.08f, -28.f, ECarry::Shoulder },
			{ TEXT("archer"),    nullptr,                    TEXT("archer_bow"),       .99f,    0.f, ECarry::Hip },
			{ TEXT("shieldman"), TEXT("shieldman_mace"),     TEXT("shieldman_shield"), 1.03f,   0.f, ECarry::Hip },
			{ TEXT("captain"),   TEXT("captain_greatsword"), nullptr,                  1.14f, -20.f, ECarry::Shoulder },
			{ TEXT("guard"),     TEXT("guard_halberd"),      nullptr,                  1.06f, -42.f, ECarry::Upright },
		};
		static_assert(UE_ARRAY_COUNT(Kits) == int(Species::Guard) - int(Species::Reaver) + 1);
		return Kits[FMath::Clamp(int(Kind) - int(Species::Reaver), 0, int(UE_ARRAY_COUNT(Kits)) - 1)];
	}

	struct FOutlawBlow { dblade::Move Swing; const TCHAR* Clip; };
	/** The clip for each attack, in the order of the attack tables. The archer's two shots have none. */
	FOutlawBlow OutlawBlow(Species Kind, int Attack)
	{
		using dblade::Move;
		static const FOutlawBlow Down{ Move::Light1, TEXT("light1") }, Back{ Move::Light2, TEXT("light2") }, Over{ Move::Light3, TEXT("light3") },
			Wide{ Move::Heavy, TEXT("heavy") }, Rise{ Move::Crescent, TEXT("crescent") }, Push{ Move::Palm, TEXT("palm") }, Boot{ Move::Kick, TEXT("kick") };
		switch (Kind)
		{
		case Species::Reaver: return Attack == 0 ? Down : Attack == 1 ? Back : Wide;
		case Species::Cutthroat: return Attack == 0 ? Down : Attack == 1 ? Back : Over;
		case Species::Axeman: return Attack == 0 ? Wide : Over;
		case Species::Archer: return Boot;
		case Species::Shieldman: return Attack == 0 ? Down : Push;
		case Species::Captain: return Attack == 0 ? Down : Attack == 1 ? Rise : Attack == 2 ? Wide : Over;
		default: return Attack == 0 ? Down : Wide;
		}
	}

	/** Which moment of the clip belongs to this tick, in seconds. The blade crosses its target on the first active tick. */
	float BlowMoment(dblade::Move Swing, const Monster& Rules)
	{
		const MoveData& Data = GetMove(Swing);
		const double Hit = Data.Startup, Run = Data.Active + 2., Snap = FMath::Clamp(Hit * .42, 3., 6.);
		double Frame = Hit;
		if (Rules.State == MonsterState::Windup)
		{
			// A long, readable coil, then the last few frames at full speed.
			const double Left = Rules.FramesToContact(), Whole = FMath::Max(1., Rules.WindupFrames() - Snap);
			Frame = Left <= Snap ? Hit - Left : (Hit - Snap) * FMath::Clamp(Rules.Frame / Whole, 0., 1.);
		}
		else if (Rules.State == MonsterState::Strike) Frame = Hit + Run * Rules.Frame / FMath::Max(1, Rules.Attack().Active);
		else Frame = Hit + Run + (Data.Length() - Hit - Run) * FMath::Clamp(double(Rules.Frame) / FMath::Max(1, Rules.Attack().Recovery), 0., 1.);
		const double Shown = dbweight::SwingClock(Swing, Frame);
		return float(FMath::Max(0., Shown >= 0. ? Shown : Frame) / TicksPerSecond);
	}

	UStaticMeshComponent* OutlawArm(AActor* Bearer, USceneComponent* Body, UStaticMesh* Mesh)
	{
		if (!Mesh) return nullptr;
		auto* Item = NewObject<UStaticMeshComponent>(Bearer);
		Item->SetupAttachment(Body);
		Item->SetStaticMesh(Mesh);
		Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Item->SetCanEverAffectNavigation(false);
		Item->RegisterComponent();
		return Item;
	}

	/** Weapon in the right fist, as for the hero. */
	const FTransform& FistGrip()
	{
		static const FTransform Grip(FRotationMatrix::MakeFromZX(FVector(.3174, .8688, .3799), FVector(.7466, .018, -.665)).ToQuat(), FVector(-1.83, 6.65, -6.68));
		return Grip;
	}

	/** A pose in the figure's own axes: it faces +Y with its left side at +X. Turning a bone carries everything that hangs on it. */
	struct FBodyPose
	{
		const FReferenceSkeleton& Rig;
		TArray<FTransform>& Local;
		TArray<FTransform, TInlineAllocator<160>> Place;

		FBodyPose(const FReferenceSkeleton& InRig, TArray<FTransform>& InLocal) : Rig(InRig), Local(InLocal)
		{
			Place.SetNum(Local.Num());
			for (int32 I = 0; I < Local.Num(); ++I)
			{
				const int32 Up = Rig.GetParentIndex(I);
				Place[I] = Up == INDEX_NONE ? Local[I] : Local[I] * Place[Up];
			}
		}
		int32 Find(const TCHAR* Name) const { return Rig.FindBoneIndex(FName(Name)); }
		FVector At(int32 Bone) const { return Place[Bone].GetLocation(); }
		void Turn(int32 Bone, const FQuat& By)
		{
			const FVector Hub = At(Bone);
			TBitArray<TInlineAllocator<8>> Carried(false, Place.Num());
			for (int32 I = Bone; I < Place.Num(); ++I)
			{
				const int32 Up = Rig.GetParentIndex(I);
				if (I != Bone && (Up < Bone || !Carried[Up])) continue;
				Carried[I] = true;
				Place[I].SetLocation(Hub + By.RotateVector(Place[I].GetLocation() - Hub));
				Place[I].SetRotation((By * Place[I].GetRotation()).GetNormalized());
			}
		}
		/** Brings the wrist to a place, with the elbow toward Pole. */
		void Reach(int32 Upper, int32 Fore, int32 Hand, const FVector& Goal, const FVector& Pole, double Weight)
		{
			if (Weight <= .001) return;
			const FVector S = At(Upper), E = At(Fore), W = At(Hand);
			const double A = (E - S).Size(), B = (W - E).Size();
			const FVector To = FMath::Lerp(W, Goal, Weight) - S;
			const double L = FMath::Clamp(To.Size(), FMath::Abs(A - B) + .5, (A + B) * .995);
			const FVector U = To.GetSafeNormal();
			auto Beside = [&U](const FVector& V) { return (V - U * (V | U)).GetSafeNormal(); };
			const FVector Bend = Beside(FMath::Lerp(Beside(E - S), Beside(Pole), Weight));
			const double C = FMath::Clamp((A * A + L * L - B * B) / (2. * A * L), -1., 1.);
			const FVector Elbow = U * A * C + Bend * A * FMath::Sqrt(1. - C * C);
			Turn(Upper, FQuat::FindBetweenVectors(E - S, Elbow));
			Turn(Fore, FQuat::FindBetweenVectors(At(Hand) - At(Fore), S + U * L - At(Fore)));
		}
		void Point(int32 Hand, int32 Knuckle, const FVector& Way, double Weight)
		{
			if (Knuckle == INDEX_NONE || Weight <= .001) return;
			Turn(Hand, FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(At(Knuckle) - At(Hand), Way), Weight));
		}
		void Write() const
		{
			for (int32 I = 0; I < Local.Num(); ++I)
			{
				const int32 Up = Rig.GetParentIndex(I);
				Local[I] = Up == INDEX_NONE ? Place[I] : Place[I].GetRelativeTransform(Place[Up]);
			}
		}
	};
}

void ADBMonster::BuildOutlaw()
{
	const FOutlawKit& Kit = OutlawKit(Rules.Kind);
	TargetHeight = 121.f * Kit.Size;
	Adversary = NewObject<USkeletalMeshComponent>(this);
	Adversary->SetupAttachment(Pivot);
	Adversary->SetSkeletalMeshAsset(DBAssets::Find<USkeletalMesh>(TEXT("Hero/hero")));
	Adversary->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Adversary->SetRelativeScale3D(FVector(Kit.Size));
	Adversary->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Adversary->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	Adversary->RegisterComponent();
	for (const TCHAR* Clip : { TEXT("idle"), TEXT("talk"), TEXT("walk"), TEXT("jog"), TEXT("guard"), TEXT("light1"), TEXT("light2"), TEXT("light3"),
		TEXT("heavy"), TEXT("crescent"), TEXT("palm"), TEXT("kick"), TEXT("hit"), TEXT("death") })
		EnemyClips.Add(FName(Clip), DBAssets::Find<UAnimSequence>(FString(TEXT("Hero/A_")) + Clip));

	USkeletalMesh* Costume = DBCast::Figure(Kit.Figure);
	if (!Costume || !Adversary->GetSkeletalMeshAsset())
	{
		// Before the import they fight in the hero's plain body with the old sword.
		UE_LOG(LogTemp, Warning, TEXT("Outlaw %s: model not imported yet"), Kit.Figure);
		if (auto* Sword = OutlawArm(this, Adversary, DBAssets::Mesh(TEXT("sword"))))
		{
			Sword->AttachToComponent(Adversary, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
			Sword->SetRelativeTransform(FistGrip());
		}
		return;
	}
	Adversary->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Adversary->SetVisibility(false, false);
	Outlaw = NewObject<UDBCastFigure>(this);
	Outlaw->SetupAttachment(Pivot);
	Outlaw->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Outlaw->SetSkinnedAssetAndUpdate(Costume);
	Outlaw->SetCullDistance(16000.f);
	Outlaw->RegisterComponent();
	Outlaw->Stature = 1.f;
	Outlaw->Wear(Adversary, Kit.Figure);
	Outlaw->Shape = [this](TArray<FTransform>& Local, const FReferenceSkeleton& Skeleton) { PoseOutlaw(Local, Skeleton); };
	if (Kit.Weapon) MainArm = OutlawArm(this, Outlaw, DBCast::Prop(Kit.Weapon));
	if (Kit.Other) OffArm = OutlawArm(this, Outlaw, DBCast::Prop(Kit.Other));
	if (Rules.Kind == Species::Archer)
	{
		DrawnBow = OutlawArm(this, Outlaw, DBCast::Prop(TEXT("archer_bow_drawn")));
		if (DrawnBow) DrawnBow->SetVisibility(false);
		Arrow = OutlawArm(this, RootComponent, DBCast::Prop(TEXT("archer_arrow")));
		if (Arrow)
		{
			Arrow->SetUsingAbsoluteLocation(true);
			Arrow->SetUsingAbsoluteRotation(true);
			Arrow->SetVisibility(false);
		}
	}
	for (UStaticMeshComponent* Item : { MainArm.Get(), OffArm.Get(), DrawnBow.Get(), Arrow.Get() })
	{
		if (!Item) continue;
		Item->SetCullDistance(9000.f);
	}
	// Cloth, leather and hair take a dye of their own, so no two are alike.
	for (const TCHAR* Part : { TEXT("wool"), TEXT("cloth"), TEXT("jerkin"), TEXT("shirt"), TEXT("trousers"), TEXT("brown"), TEXT("fur"), TEXT("hair"), TEXT("hair2"), TEXT("strand") })
	{
		const int32 Slot = Outlaw->GetMaterialIndex(FName(FString(TEXT("lbh_")) + Part));
		if (Slot == INDEX_NONE) continue;
		UMaterialInstanceDynamic* Dye = Outlaw->CreateDynamicMaterialInstance(Slot);
		FLinearColor Base = FLinearColor::White;
		if (!Dye || !Dye->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")), Base)) continue;
		Dyes.Add(Dye);
		DyeBase.Add(Base);
		DyeHair.Add(FCString::Strcmp(Part, TEXT("hair")) == 0 || FCString::Strcmp(Part, TEXT("hair2")) == 0 || FCString::Strcmp(Part, TEXT("strand")) == 0);
	}
}

void ADBMonster::DyeOutlaw()
{
	FRandomStream Own(int32(uint32(Seed) * 2654435761u ^ 0x51ed270bu));
	const float Size = OutlawKit(Rules.Kind).Size * Own.FRandRange(.955f, 1.045f);
	Adversary->SetRelativeScale3D(FVector(Size));
	Outlaw->SetRelativeScale3D(FVector(Size));
	TargetHeight = 121.f * Size;
	// One hair colour for all of his hair: black, brown, ash or a rusty red.
	static const FLinearColor Heads[] = { FLinearColor(.75f, .75f, .8f), FLinearColor(1.25f, 1.1f, .95f), FLinearColor(2.1f, 2.f, 1.9f), FLinearColor(2.4f, 1.35f, .8f) };
	const FLinearColor Head = Heads[Own.RandRange(0, int32(UE_ARRAY_COUNT(Heads)) - 1)];
	for (int32 I = 0; I < Dyes.Num(); ++I)
	{
		const float Light = Own.FRandRange(.68f, 1.38f), Warm = Own.FRandRange(-.14f, .16f), Green = Own.FRandRange(-.05f, .07f);
		const FLinearColor Shift = DyeHair[I] ? Head : FLinearColor(Light * (1.f + Warm), Light * (1.f + Green), Light * (1.f - Warm));
		Dyes[I]->SetVectorParameterValue(TEXT("Tint"), DyeBase[I] * Shift);
	}
}

void ADBMonster::RestOutlaw()
{
	if (!Outlaw) return;
	DyeOutlaw();
	ArmWork = FArmWork();
	Pace = 0.f;
	ArrowAge = -1.f;
	LastSpot = GetActorLocation();
	if (Arrow) Arrow->SetVisibility(false);
	if (DrawnBow) DrawnBow->SetVisibility(false);
	if (OffArm) OffArm->SetVisibility(true);
}

void ADBMonster::StepArrow(float DeltaSeconds, const FVector& HeroLocation)
{
	if (!Arrow) return;
	const float Flight = 18.f / TicksPerSecond;
	const bool Shooting = Rules.Attack().Shot;
	if (Shooting && Rules.State == MonsterState::Windup && Rules.FramesToContact() <= 18 && ArrowAge < 0.f)
	{
		ArrowAge = 0.f;
		bArrowMissed = false;
		ArrowFrom = GetActorLocation() + GetActorForwardVector() * 62. + FVector(0., 0., TargetHeight + 24.);
	}
	if (ArrowAge < 0.f) return;
	// A blow that breaks him after the string is loosed does not stop the shaft, but it no longer steers.
	if (Rules.State == MonsterState::Windup)
	{
		const FVector Way = Aim.GetSafeNormal2D();
		const double Range = FMath::Max(150., (HeroLocation - ArrowFrom) * FVector(1., 1., 0.) | Way);
		ArrowTo = FVector(ArrowFrom.X, ArrowFrom.Y, 0.) + Way * Range + FVector(0., 0., HeroLocation.Z + 116.);
	}
	const float Before = ArrowAge;
	ArrowAge += Freeze > 0 ? 0.f : DeltaSeconds;
	if (Before < Flight && ArrowAge >= Flight) bArrowMissed = !StrikeCovers(HeroLocation);
	const float Past = ArrowAge / Flight;
	if (Past >= (bArrowMissed ? 3.2f : 1.f) && (bArrowMissed || ArrowAge >= Flight)) { ArrowAge = -1.f; Arrow->SetVisibility(false); return; }
	const FVector Way = (ArrowTo - ArrowFrom).GetSafeNormal();
	// Past the hero it sinks toward the ground.
	const FVector Sink(0., 0., -55. * FMath::Square(FMath::Max(0.f, Past - 1.f)));
	Arrow->SetWorldLocationAndRotation(ArrowFrom + (ArrowTo - ArrowFrom) * Past + Sink, FRotationMatrix::MakeFromZ(Way + Sink * .004).ToQuat());
	Arrow->SetVisibility(true);
}

void ADBMonster::AnimateOutlaw(float DeltaSeconds, const FVector& HeroLocation)
{
	const FVector Spot = GetActorLocation();
	if (DeltaSeconds > 0.f) Pace = FMath::FInterpTo(Pace, float(FMath::Min(700., FVector::Dist2D(Spot, LastSpot) / DeltaSeconds)), DeltaSeconds, 9.f);
	LastSpot = Spot;
	if (IsHidden()) return;
	StepArrow(DeltaSeconds, HeroLocation);
	auto* Anim = Adversary ? Cast<UDBAnimInstance>(Adversary->GetAnimInstance()) : nullptr;
	if (!Anim) return;

	const FOutlawKit& Kit = OutlawKit(Rules.Kind);
	const bool Blow = Rules.State == MonsterState::Windup || Rules.State == MonsterState::Strike || Rules.State == MonsterState::Recover;
	const bool Shot = Blow && Rules.Attack().Shot;
	const bool Parried = Rules.ParryFrames > 0 && Rules.State == MonsterState::Engage;
	const bool AtEase = Rules.State == MonsterState::Rest;
	FName Action = TEXT("guard");
	bool Loop = true;
	float Pin = -1.f, Rate = 1.f, Fade = .14f;
	if (!Alive()) { Action = TEXT("death"); Loop = false; }
	else if (Rules.State == MonsterState::Broken) { Action = TEXT("hit"); Loop = false; Rate = .8f; }
	else if (Blow && !Shot)
	{
		const FOutlawBlow Swing = OutlawBlow(Rules.Kind, Rules.AttackIndex);
		Action = Swing.Clip;
		Loop = false;
		Pin = BlowMoment(Swing.Swing, Rules);
		Fade = .09f;
	}
	else if (Pace > 265.f) { Action = TEXT("jog"); Rate = FMath::Clamp(Pace / 390.f, .7f, 1.3f); }
	else if (Pace > 26.f) { Action = TEXT("walk"); Rate = FMath::Clamp(Pace / 150.f, .7f, 1.5f); }
	else if (AtEase) Action = DBPatrols::PackOf(Rank) && (Seed >> 4) % 4 == 1 ? TEXT("talk") : TEXT("idle");
	if (UAnimSequence* Clip = EnemyClips.FindRef(Action).Get())
	{
		Anim->Play(Clip, Fade);
		Anim->Advance(Freeze > 0 ? 0.f : DeltaSeconds, Rate, Loop, Pin);
	}
	if (!Outlaw) return;

	// Where the hands want to be. Each value eases in, so nothing jumps between states.
	const float Passed = Freeze > 0 ? 0.f : DeltaSeconds;
	auto Ease = [Passed](float& Value, float Goal, float Speed) { Value = FMath::FInterpTo(Value, Goal, Passed, Speed); };
	float Hold = 0.f, HandSpeed = 7.f;
	FVector HandAt(2., 36., -26.), HandUp(.10, .50, .86), HandSide(0., .86, -.50);
	const bool Up = Alive() && Rules.State != MonsterState::Broken;
	if (Parried)
	{
		// The blade comes across, close to the face.
		Hold = 1.f; HandSpeed = 30.f;
		HandAt = FVector(14., 40., 2.); HandUp = FVector(.80, .15, .55); HandSide = FVector(0., 1., 0.);
	}
	else if (Up && !Blow && AtEase && Kit.Carry == ECarry::Shoulder)
	{
		Hold = 1.f;
		HandAt = FVector(0., 20., -13.); HandUp = FVector(-.10, -.80, .62); HandSide = FVector(0., .62, .80);
	}
	else if (Up && !Blow && AtEase && Kit.Carry == ECarry::Upright)
	{
		Hold = 1.f;
		HandAt = FVector(-10., 24., -20.); HandUp = FVector(-.06, -.02, 1.); HandSide = FVector(0., 1., 0.);
	}
	else if (Up && !Blow && !AtEase && Rules.Kind != Species::Archer && Pace > 26.f && Rules.State != MonsterState::Return) Hold = .9f;	// blade up while he circles
	if (Hold > 0.f)
	{
		const float Blend = ArmWork.Hold < .05f ? 1.f : 1.f - FMath::Exp(-HandSpeed * Passed);
		ArmWork.HoldAt = FMath::Lerp(ArmWork.HoldAt, HandAt, double(Blend));
		ArmWork.HoldUp = FMath::Lerp(ArmWork.HoldUp, HandUp, double(Blend)).GetSafeNormal();
		ArmWork.HoldSide = FMath::Lerp(ArmWork.HoldSide, HandSide, double(Blend)).GetSafeNormal();
	}
	Ease(ArmWork.Hold, Hold, Blow ? 16.f : Up ? HandSpeed : 20.f);
	Ease(ArmWork.Second, Up && !AtEase && Kit.SecondGrip != 0.f ? 1.f : 0.f, 9.f);
	const bool Shove = Blow && Rules.Kind == Species::Shieldman && Rules.AttackIndex == 1;
	Ease(ArmWork.Shield, !Alive() ? 0.f : Rules.State == MonsterState::Broken ? .15f : Parried || Shove ? 1.f : AtEase ? .3f : .62f, Parried || Shove ? 22.f : 8.f);

	if (Rules.Kind == Species::Archer)
	{
		const bool Drawing = Shot && Rules.State == MonsterState::Windup;
		const float Done = Drawing ? float(Rules.Frame) / FMath::Max(1, Rules.WindupFrames() - 18) : 0.f;
		const bool Taut = Drawing && Rules.FramesToContact() > 18;
		Ease(ArmWork.Aiming, Drawing || (Shot && Rules.State == MonsterState::Strike) || (Shot && Rules.Frame < 14) ? 1.f : 0.f, 11.f);
		ArmWork.Pull = Taut ? FMath::SmoothStep(.12f, .72f, Done) : FMath::FInterpTo(ArmWork.Pull, 0.f, Passed, 20.f);
		const bool Bent = Taut && ArmWork.Pull > .55f;
		if (DrawnBow) DrawnBow->SetVisibility(Bent);
		if (OffArm) OffArm->SetVisibility(!Bent || !DrawnBow);
	}
}

void ADBMonster::PoseOutlaw(TArray<FTransform>& Local, const FReferenceSkeleton& Skeleton)
{
	FBodyPose Body(Skeleton, Local);
	const int32 UpperR = Body.Find(TEXT("upperarm_r")), ForeR = Body.Find(TEXT("lowerarm_r")), HandR = Body.Find(TEXT("hand_r")), KnuckleR = Body.Find(TEXT("middle_01_r"));
	const int32 UpperL = Body.Find(TEXT("upperarm_l")), ForeL = Body.Find(TEXT("lowerarm_l")), HandL = Body.Find(TEXT("hand_l")), KnuckleL = Body.Find(TEXT("middle_01_l"));
	const int32 Waist = Body.Find(TEXT("spine_01")), Chest_ = Body.Find(TEXT("spine_03")), Neck = Body.Find(TEXT("neck_01"));
	for (int32 Bone : { UpperR, ForeR, HandR, UpperL, ForeL, HandL, Waist, Chest_, Neck }) if (Bone == INDEX_NONE) return;
	constexpr double Fist = 7.5;	// from the wrist to the middle of the grip
	auto Palm = [&Body](int32 Hand, int32 Fore) { return Body.At(Hand) + (Body.At(Hand) - Body.At(Fore)).GetSafeNormal() * Fist; };

	if (Rules.Kind == Species::Archer)
	{
		if (const double Aiming = ArmWork.Aiming; Aiming > .002)
		{
			// Side on to the target, looking along the shaft.
			Body.Turn(Waist, FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(58. * Aiming)));
			Body.Turn(Neck, FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(-50. * Aiming)));
			const FVector Grip = Body.At(Neck) + FVector(2., 62., -2.);
			const FVector Cheek = Grip + FVector(-1.5, FMath::Lerp(-28., -68.5, double(ArmWork.Pull)), 2.);
			Body.Reach(UpperL, ForeL, HandL, Grip - FVector(0., Fist, 0.), FVector(.6, 0., -1.), Aiming);
			Body.Reach(UpperR, ForeR, HandR, Cheek, FVector(-1., -.5, .25), Aiming);
			Body.Point(HandL, KnuckleL, FVector::YAxisVector, Aiming);
			Body.Point(HandR, KnuckleR, FVector(.3, .8, 0.), Aiming);
		}
		const FQuat Lowered(FVector::XAxisVector, FMath::DegreesToRadians(-38.)), Level(FVector::YAxisVector, .12);
		const FTransform Held(FQuat::Slerp(Lowered, Level, ArmWork.Aiming), Palm(HandL, ForeL));
		if (OffArm) OffArm->SetRelativeTransform(Held);
		if (DrawnBow) DrawnBow->SetRelativeTransform(Held);
		Body.Write();
		return;
	}

	const FQuat Wanted = FRotationMatrix::MakeFromZX(ArmWork.HoldUp, ArmWork.HoldSide).ToQuat();
	if (ArmWork.Hold > .002f)
	{
		const FVector Goal = Body.At(UpperR) + ArmWork.HoldAt;
		Body.Reach(UpperR, ForeR, HandR, Goal + FVector(2., -7., -3.), FVector(-.7, -.2, -.8), ArmWork.Hold);
		Body.Point(HandR, KnuckleR, Goal - Body.At(HandR), ArmWork.Hold);
	}
	FTransform Weapon = FistGrip() * Body.Place[HandR];
	Weapon.SetScale3D(FVector::OneVector);
	if (ArmWork.Hold > .002f)
	{
		Weapon.SetLocation(FMath::Lerp(Weapon.GetLocation(), Palm(HandR, ForeR), double(ArmWork.Hold)));
		Weapon.SetRotation(FQuat::Slerp(Weapon.GetRotation(), Wanted, ArmWork.Hold));
	}
	if (MainArm) MainArm->SetRelativeTransform(Weapon);

	if (const float Grip = OutlawKit(Rules.Kind).SecondGrip; Grip != 0.f && ArmWork.Second > .002f)
	{
		// The other hand follows the same haft for as long as the arm can reach it.
		const FVector Goal = Weapon.TransformPosition(FVector(0., 0., Grip));
		const double Far = (Goal - Body.At(UpperL)).Size();
		const double Weight = ArmWork.Second * (1. - FMath::SmoothStep(57., 69., Far));
		Body.Reach(UpperL, ForeL, HandL, Goal - (Goal - Body.At(ForeL)).GetSafeNormal() * Fist, FVector(.8, -.3, -.6), Weight);
	}
	if (Rules.Kind == Species::Shieldman && OffArm)
	{
		const double Raised = ArmWork.Shield;
		const FVector Goal = Body.At(Chest_) + FVector(13., 40., FMath::Lerp(-16., 6., FMath::Clamp((Raised - .3) / .7, 0., 1.)));
		Body.Reach(UpperL, ForeL, HandL, Goal, FVector(1., -.2, -.8), FMath::Min(1., Raised * 1.6));
		const FQuat Face = FQuat(FVector::ZAxisVector, -.30) * FQuat(FVector::XAxisVector, .10);
		// Let it lie along the arm when he falls.
		const FQuat Along = FRotationMatrix::MakeFromXY(Body.At(HandL) - Body.At(ForeL), FVector::YAxisVector).ToQuat();
		const double Set = FMath::Clamp(Raised * 3., 0., 1.);
		OffArm->SetRelativeTransform(FTransform(FQuat::Slerp(Along, Face, Set), Body.At(HandL) + FQuat::Slerp(Along, Face, Set).RotateVector(FVector(0., 6., 0.))));
	}
	Body.Write();
}
