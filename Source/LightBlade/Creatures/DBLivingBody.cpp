// Puts the engine-free motion in MonsterMotion on the second-generation bodies.
// Bones are matched by name. Sizes set by Individual are left alone.
#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Player/DBHero.h"
#include "World/DBWorld.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace dblade;

namespace
{
	// The importer leaves models facing +Y. This turns them to +X, like the actor.
	const FQuat FaceAhead(FVector::UpVector,-UE_DOUBLE_HALF_PI);
	dbmotion::Vec ToMotion(const FVector& V) { return { V.X,V.Y,V.Z }; }
	FVector FromMotion(const dbmotion::Vec& V) { return FVector(V.X,V.Y,V.Z); }
}

void ADBMonster::BuildLiving()
{
	static const bool Old=FParse::Param(FCommandLine::Get(),TEXT("OldMotion"));
	if (Old || Living.Ready() || !Rig || !Rig->GetSkinnedAsset()) return;
	if (!Rig->GetSkinnedAsset()->GetPathName().Contains(TEXT("/Monsters2/"))) return;
	const auto& Ref=Rig->GetSkinnedAsset()->GetRefSkeleton();
	if (Ref.GetNum()!=Rig->BoneSpaceTransforms.Num()) return;
	const bool Serpent=Rules.Kind==Species::Rootcoil;
	if (Serpent) Rig->SetRelativeLocationAndRotation(FVector::ZeroVector,FaceAhead);
	LivingRest.Reset();
	std::vector<dbmotion::Bone> Bones;
	for (int I=0;I<Ref.GetNum();++I)
	{
		const int Parent=Ref.GetParentIndex(I);
		const FTransform Local=Ref.GetRefBonePose()[I];
		LivingRest.Add(Parent<0 ? Local : Local*LivingRest[Parent]);
		dbmotion::Bone B;
		B.Name=TCHAR_TO_UTF8(*Ref.GetBoneName(I).ToString().ToLower());
		B.Parent=Parent;
		B.Rest=ToMotion(FaceAhead.RotateVector(LivingRest[I].GetTranslation())*ModelScale);
		Bones.push_back(B);
	}
	Living.Build(Rules.Kind,Bones,uint64(Seed));
	if (!Living.Ready())
	{
		UE_LOG(LogTemp,Warning,TEXT("Living body: %s has no hips or spine, keeping the old motion"),*Rig->GetSkinnedAsset()->GetName());
		return;
	}
	// Leaps, falls and the ghoul's chain all leave the sculpted stance.
	Rig->SetBoundsScale(Serpent || Rules.Kind==Species::Dragon ? 2.7f : 1.9f);
	UE_LOG(LogTemp,Display,TEXT("Living body %s, %d bones, scale %.2f"),*Rig->GetSkinnedAsset()->GetName(),Ref.GetNum(),ModelScale);
}

void ADBMonster::AnimateLiving(float DeltaSeconds,const FVector& HeroLocation)
{
	const auto& Ref=Rig->GetSkinnedAsset()->GetRefSkeleton();
	if (Rig->BoneSpaceTransforms.Num()!=LivingRest.Num()) return;
	const FVector Here=GetActorLocation();
	const auto& Blow=Rules.Attack();

	if (bStruck)
	{
		// The hitstop says how heavy the blow was: 3 for a light one, 7 or more for a heavy one.
		const double Force=!Alive() ? 1. : Freeze>=6 ? 1. : .45;
		Living.Struck(ToMotion((Here-HeroLocation)*FVector(1.,1.,0.)),Force);
		bStruck=false;
	}

	dbmotion::Moment Now;
	Now.Kind=Rules.Kind; Now.State=Rules.State; Now.Frame=Rules.Frame;
	Now.Windup=Rules.WindupFrames(); Now.Active=Blow.Active; Now.Recovery=Blow.Recovery;
	Now.Attack=Rules.AttackIndex; Now.Lunge=Blow.Lunge;
	Now.Place=ToMotion(Here); Now.Yaw=GetActorRotation().Yaw;
	Now.Hero=ToMotion(HeroLocation);
	Now.Held=Freeze>0;
	Now.Watch=Watch; Now.Stare=Stare; Now.Tilt=HeadTilt;
	Living.Advance(Now,DeltaSeconds,[this,Here](double X,double Y)
	{
		if (!Terrain) return double(Here.Z);
		// On a bridge or a floor the land lies far below. Stand level there.
		const double Land=Terrain->Elevation(X,Y);
		const double Room=60.+.7*FVector2D(X-Here.X,Y-Here.Y).Size();
		return FMath::Abs(Land-Here.Z)>Room ? double(Here.Z) : Land;
	});

	// The body moves itself, so what carries it stays still.
	if (!Pivot->GetRelativeTransform().Equals(FTransform::Identity)) Pivot->SetRelativeTransform(FTransform::Identity);
	const FQuat Back=FaceAhead.Inverse();
	TArray<FTransform,TInlineAllocator<96>> Posed;
	for (int I=0;I<LivingRest.Num();++I)
	{
		FTransform& Local=Rig->BoneSpaceTransforms[I];
		const int Parent=Ref.GetParentIndex(I);
		const auto& Q=Living.Turn[I];
		const FQuat Turned=(Back*FQuat(Q.X,Q.Y,Q.Z,Q.W)*FaceAhead*LivingRest[I].GetRotation()).GetNormalized();
		if (Parent<0)
		{
			Local.SetRotation(Turned);
			// The dragon has no bone above its root, and sinks with all of itself.
			if (Rules.Kind==Species::Dragon && Living.Moves[I]) Local.SetTranslation(Back.RotateVector(FromMotion(Living.At[I]))/ModelScale);
		}
		else
		{
			Local.SetRotation((Posed[Parent].GetRotation().Inverse()*Turned).GetNormalized());
			if (Living.Moves[I])
				Local.SetTranslation(Posed[Parent].InverseTransformPosition(Back.RotateVector(FromMotion(Living.At[I]))/ModelScale));
		}
		Posed.Add(Parent<0 ? Local : Local*Posed[Parent]);
	}
	Rig->MarkRefreshTransformDirty();

	const FVector Mouth=FromMotion(Living.Muzzle);
	if (GlintLeft>0.f || FlashLeft>0.f) Glint->SetRelativeLocation(Mouth);
	if (Rules.Kind==Species::Rootcoil) TargetHeight=FMath::Clamp(float(Mouth.Z),35.f,140.f);

	// Something this heavy is felt through the ground.
	const double Thud=Living.TakeThud();
	const double Range=FVector::Dist2D(Here,HeroLocation);
	if (Thud>.05 && DeltaSeconds>0.f && Range<1400.)
		if (const auto* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>(); Mode && Mode->Hero)
		{
			const float Shake=float(1.5*FMath::Min(Thud,1.)*FMath::Square(1.-Range/1400.));
			if (Shake>.03f) Mode->Hero->Kick(Mode->Hero->GetActorForwardVector(),Shake);
		}

	// In a tight lair the camera can end up inside a large body. Leave the
	// body out of the picture while it is, but keep its shadow on the ground.
	if (const auto* Player=GetWorld()->GetFirstPlayerController(); Player && Player->PlayerCameraManager)
	{
		const FVector Middle=Here+FVector(0,0,TargetHeight);
		const float Room=FMath::Clamp(TargetHeight*.95f,45.f,150.f)*(Rig->bRenderInMainPass ? 1.f:1.18f);
		const bool Clear=FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(),Middle)>FMath::Square(Room);
		if (Clear!=bool(Rig->bRenderInMainPass)) Rig->SetRenderInMainPass(Clear);
	}
}

/** A long lunge leaves the ground before the blow lands, so that the body arrives with it. The damage
 *  is still measured from where it took off, so reach and the time to step aside are what they were. */
FVector ADBMonster::LeapStep(const FVector& HeroLocation)
{
	const auto& Blow=Rules.Attack();
	const int32 Left=Rules.FramesToContact();
	if (!Living.Ready() || Blow.Lunge<dbmotion::LeapLunge || Left<0 || Left>=dbmotion::LeapTicks) return FVector::ZeroVector;
	const FVector Here=GetActorLocation();
	if (!bAloft) { bAloft=true; LeapFrom=Here; }
	const double Distance=FVector::Dist2D(Here,HeroLocation);
	return Aim*FMath::Clamp(Distance-130.,0.,Blow.Lunge*85./dbmotion::LeapTicks);
}
