#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

using namespace dblade;

// Two small amber points in the dark. The modelled eyes are 4 to 8 cm wide,
// less than a pixel beyond 25 m, so at night each creature carries a pair of
// tiny unlit beads that grow with distance just enough to stay two pixels
// wide out to 60 m. Close up they shrink away and leave the real eyes alone.
// They are hidden by day, behind the head, during a blink and after death.
// Nothing here casts light or touches the rules.
namespace
{
	struct FGaze
	{
		const TCHAR* Joint;
		FVector Spot;      // the left eye in the reference pose, centimetres
		double JointZ;     // height of the joint in the source, 0 if already in mesh units
	};

	// Read from the models themselves: x to the side, y ahead, z up.
	bool SculptedGaze(Species Kind,FGaze& Out)
	{
		switch(Kind)
		{
		case Species::Rootcoil:  Out={TEXT("head"),FVector(15.9,33.,34.8),0.}; return true;
		case Species::Boar:      Out={TEXT("head"),FVector(17.3,121.7,103.8),0.}; return true;
		case Species::Wolf:      Out={TEXT("head"),FVector(7.1,109.3,98.2),0.}; return true;
		case Species::Drake:     Out={TEXT("head"),FVector(5.6,105.7,111.1),0.}; return true;
		case Species::Golem:     Out={TEXT("head"),FVector(7.2,44.2,254.4),0.}; return true;
		case Species::Croc:      Out={TEXT("head"),FVector(13.1,140.4,67.4),0.}; return true;
		case Species::Stag:      Out={TEXT("head"),FVector(10.,122.4,298.5),0.}; return true;
		case Species::Walker:    Out={TEXT("head"),FVector(4.1,26.4,181.2),0.}; return true;
		case Species::Cat:       Out={TEXT("head"),FVector(7.9,111.5,80.5),0.}; return true;
		case Species::Toad:      Out={TEXT("head"),FVector(22.9,35.7,64.),0.}; return true;
		case Species::Wendigo:   Out={TEXT("head"),FVector(18.2,114.,315.1),0.}; return true;
		case Species::Bark:      Out={TEXT("body"),FVector(3.4,47.1,63.9),0.}; return true;
		case Species::Centipede: Out={TEXT("head"),FVector(17.,190.4,78.2),0.}; return true;
		case Species::Queen:     Out={TEXT("body"),FVector(10.8,75.4,90.),0.}; return true;
		case Species::Moss:      Out={TEXT("body"),FVector(4.1,43.,61.6),0.}; return true;
		case Species::Spinner:   Out={TEXT("body"),FVector(3.4,47.1,64.),0.}; return true;
		case Species::Spineback: Out={TEXT("head"),FVector(5.4,92.6,133.7),0.}; return true;
		case Species::Reaper:    Out={TEXT("head"),FVector(5.,61.9,195.5),0.}; return true;
		case Species::Wraith:    Out={TEXT("head"),FVector(4.8,37.5,201.),0.}; return true;
		case Species::Ghoul:     Out={TEXT("head"),FVector(4.7,90.,131.),0.}; return true;
		case Species::Graveyard: Out={TEXT("head"),FVector(4.8,77.7,128.6),0.}; return true;
		// The crawler has a mouth and no eyes; the grub glows all over.
		default: return false;
		}
	}
}

bool ADBMonster::SeatNightEyes()
{
	USkinnedMeshComponent* Skin=nullptr;
	FGaze Gaze{};
	if(Rig)
	{
		if(!Rig->GetSkinnedAsset() || !Rig->GetSkinnedAsset()->GetPathName().Contains(TEXT("/Monsters2/")) ||
			!SculptedGaze(Rules.Kind,Gaze)) return false;
		Skin=Rig;
	}
	else if(ColonySpider)
	{
		Gaze=Rules.Kind==Species::Spinner ? FGaze{TEXT("Head"),FVector(4.09,83.58,115.16),109.76} :
			FGaze{TEXT("Head"),FVector(4.86,92.15,94.52),86.11};
		Skin=ColonySpider;
	}
	else if(HunterRig)
	{
		// The same bind-space eyes that DressHunterEyes paints.
		switch(Rules.Kind)
		{
		case Species::Wendigo:   Gaze={TEXT("headIV"),FVector(5.41,80.35,249.44),245.44}; break;
		case Species::Spineback: Gaze={TEXT("headIV"),FVector(5.2,132.8,120.4),118.515}; break;
		case Species::Walker:    Gaze={TEXT("Head"),FVector(7.58,48.11,184.69),177.21}; break;
		case Species::Knight:
			if(HordeSite==26) Gaze={TEXT("headIV"),FVector(5.8,55.7,197.7),195.88};
			else Gaze={TEXT("headIV"),FVector(7.,65.,210.8),208.86};
			break;
		case Species::Wolf:
			if(IsOssuaryHound()) Gaze={TEXT("head"),FVector(19.76,108.6,126.3),117.173};
			else if(Rank==1) Gaze={TEXT("head"),FVector(12.86,92.36,95.),87.86};
			else Gaze={TEXT("head"),FVector(17.4,107.3,226.5),224.};
			break;
		default: return false;
		}
		Skin=HunterRig;
	}
	if(!Skin || !Skin->GetSkinnedAsset()) return false;
	const auto& Ref=Skin->GetSkinnedAsset()->GetRefSkeleton();
	const int32 Joint=Ref.FindBoneIndex(FName(Gaze.Joint));
	if(Joint==INDEX_NONE) return false;
	FTransform Bind=Ref.GetRefBonePose()[Joint];
	for(int32 I=Ref.GetParentIndex(Joint);I!=INDEX_NONE;I=Ref.GetParentIndex(I)) Bind=Bind*Ref.GetRefBonePose()[I];
	const double Fit=Gaze.JointZ>0. ? Bind.GetLocation().Z/Gaze.JointZ : 1.;
	// An eye nowhere near its joint means the skeleton is not the one measured.
	if(Fit<=0. || FVector::Dist(Bind.GetLocation(),Gaze.Spot*Fit)>110.)
	{
		UE_LOG(LogTemp,Warning,TEXT("Night eyes: %s has its %s joint at %s, left out"),
			*Skin->GetSkinnedAsset()->GetName(),Gaze.Joint,*Bind.GetLocation().ToString());
		return false;
	}
	auto* Bead=DBAssets::Shape(TEXT("Sphere"));
	auto* Amber=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_NightEyes"));
	// The deep forest's own eyes are the same idea at a fixed brightness.
	if(!Amber) Amber=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantEyes"));
	if(!Bead || !Amber) return false;
	GazePaint=UMaterialInstanceDynamic::Create(Amber,this);
	GazeSkin=Skin;
	GazeJoint=FName(Gaze.Joint);
	GazeAhead=Bind.InverseTransformVectorNoScale(FVector(0.,1.,0.));
	for(int32 Side:{-1,1})
	{
		GazeSpots.Add(Bind.InverseTransformPosition(FVector(Gaze.Spot.X*Side,Gaze.Spot.Y,Gaze.Spot.Z)*Fit));
		auto* Eye=NewObject<UStaticMeshComponent>(this);
		Eye->SetupAttachment(RootComponent);
		Eye->SetUsingAbsoluteLocation(true);
		Eye->SetUsingAbsoluteRotation(true);
		Eye->SetUsingAbsoluteScale(true);
		Eye->SetStaticMesh(Bead);
		Eye->SetMaterial(0,GazePaint);
		Eye->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Eye->SetCanEverAffectNavigation(false);
		Eye->SetCastShadow(false);
		Eye->SetVisibility(false);
		Eye->RegisterComponent();
		GazeBeads.Add(Eye);
	}
	return true;
}

void ADBMonster::NightEyes()
{
	const auto* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>();
	const auto* Viewer=GetWorld()->GetFirstPlayerController();
	const bool Dark=Mode && Mode->bNight && Viewer && Viewer->PlayerCameraManager && Alive() && !bLidsShut;
	if(Dark && !bGazeSeated)
	{
		bGazeSeated=true;
		SeatNightEyes();
	}
	if(GazeBeads.Num()<2 || GazeSpots.Num()<2) return;
	double Size=0.,Apart=0.,Away=0.;
	FVector Lens=FVector::ZeroVector,Middle=FVector::ZeroVector,Across=FVector::ZeroVector;
	if(Dark && GazeSkin)
	{
		const FTransform Skull=GazeSkin->GetSocketTransform(GazeJoint);
		const FVector A=Skull.TransformPosition(GazeSpots[0]),B=Skull.TransformPosition(GazeSpots[1]);
		Lens=Viewer->PlayerCameraManager->GetCameraLocation();
		Middle=(A+B)*.5;
		Across=(B-A).GetSafeNormal();
		Away=FVector::Dist(Lens,Middle);
		// One pixel of a 1280 wide picture at this distance, in centimetres.
		const double Pixel=2.*Away*FMath::Tan(FMath::DegreesToRadians(Viewer->PlayerCameraManager->GetFOVAngle()*.5))/1280.;
		const double Toward=Skull.TransformVectorNoScale(GazeAhead).GetSafeNormal() | (Lens-Middle).GetSafeNormal();
		const double Seen=FMath::SmoothStep(-.12,.22,Toward)*FMath::SmoothStep(900.,1500.,Away)*(1.-FMath::SmoothStep(7000.,8400.,Away));
		Size=FMath::Clamp(1.15*Pixel,1.6,13.)*Seen;
		// Two points, never one blob: keep a dark pixel between them.
		Apart=FMath::Max(FVector::Dist(A,B)*.5,Size+.75*Pixel);
	}
	const bool Lit=Size>.6;
	for(int32 I=0;I<2;++I)
	{
		auto* Eye=GazeBeads[I].Get();
		if(!Eye) continue;
		if(Eye->GetVisibleFlag()!=Lit) Eye->SetVisibility(Lit);
		if(!Lit) continue;
		// Seated a little toward the viewer, so a brow does not swallow it.
		const FVector Place=Middle+Across*(I ? Apart : -Apart)+(Lens-Middle).GetSafeNormal()*(2.+Size*.6);
		Eye->SetWorldLocationAndRotation(Place,FQuat::Identity);
		Eye->SetWorldScale3D(FVector(Size/50.)); // the engine's sphere is 100 cm wide
	}
	if(!Lit || !GazePaint) return;
	// Brighter far off, where mist eats it, and as it stares or winds up.
	const float Wind=Rules.State==MonsterState::Windup ? float(Rules.Frame)/Rules.WindupFrames() : 0.f;
	const float Burn=FMath::Lerp(.30f,1.15f,float(FMath::SmoothStep(1200.,5000.,Away)))*(1.f+.5f*Wind+.25f*Watch)*(1.f-Fall);
	if(FMath::IsNearlyEqual(Burn,GazeBurn,.01f)) return;
	GazeBurn=Burn;
	GazePaint->SetVectorParameterValue(TEXT("Glow"),FLinearColor(1.f,.47f,.075f)*Burn);
}
