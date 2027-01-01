#include "World/DBWorld.h"
#include "Player/DBAnimInstance.h"
#include "DBAssets.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"

void AnimateResidentFabric(FResidentMotion& Motion,float DeltaSeconds,float Range);

namespace
{
	bool TraceWalks()
	{
		static const bool Trace=FParse::Param(FCommandLine::Get(),TEXT("PatrolTest"));
		return Trace;
	}
}

void ADBWorld::PlanVillageWalk(int32 StopIndex,int32 Local)
{
	// Leave quest contacts, stalls and workers with fixed equipment in place.
	// Only the skinned residents with the interchangeable human walk can roam.
	static const TCHAR* const Walkers[]={TEXT("Tobin "),TEXT("Lyra "),TEXT("Kerr "),TEXT("Sella "),
		TEXT("Wren "),TEXT("Bran "),TEXT("Edda "),TEXT("Nils "),TEXT("Marin ")};
	if (LocalDrivers.IsEmpty() || !LocalNames.IsValidIndex(Local)) return;
	bool Selected=false;
	for (const auto* Who : Walkers) if (LocalNames[Local].StartsWith(Who)) { Selected=true; break; }
	if (!Selected) return;
	const FVector Home=LocalPositions[Local];
	auto* Match=LocalDrivers.FindByPredicate([&Home](const FResidentDriver& D){
		return D.Mesh->GetComponentLocation().Equals(Home,1.);
	});
	if (!Match) return;
	auto& Driver=*Match;
	auto* Anim=Cast<UDBAnimInstance>(Driver.Mesh->GetAnimInstance());
	if (!Anim || Anim->ResidentClips.Num()!=4) return;
	const bool Patrol=Anim->Resident.Trade==3 || Anim->Resident.Trade==7;
	auto* Clip=DBAssets::Find<UAnimSequence>(Patrol ? TEXT("Hero/A_walk") : TEXT("Hero/A_stroll"));
	if (!Clip) return;
	const auto& Site=Stops[StopIndex];
	const FVector Along=FRotator(0,Site.Yaw,0).Vector();
	const FVector Across(-Along.Y,Along.X,0.);
	const double Side=FMath::Sign((Home-Site.Position)|Across);
	// Validate a route once on the same ground and obstacle queries the
	// player uses. Keep the public road free, including the turning bays.
	const double Preferred=Patrol ? 1280. : 780.+54.*(Local%6);
	for (double Length : {Preferred,-910.,720.,-610.,440.,-360.})
	{
		const FVector Span=Along*Length+Across*(Side*70.);
		const int Segments=FMath::CeilToInt(FMath::Abs(Length)/65.);
		FVector Prev=Home;
		bool Clear=true;
		for (int K=1;K<=Segments;++K)
		{
			FVector P=Home+Span*(double(K)/Segments);
			P.Z=Elevation(P.X,P.Y)+2.;
			if (FMath::Abs(P.Z-Prev.Z)>19. ||
				FVector::DistSquared2D(P,MoveOnGround(Prev,P,42.f))>4. ||
				FVector::DistSquared2D(Prev,MoveOnGround(P,Prev,42.f))>4.)
			{ Clear=false; break; }
			for (int I=0;I<LocalPositions.Num();++I)
			{
				if (I!=Local && FVector::DistSquared2D(P,LocalPositions[I])<FMath::Square(125.))
				{ Clear=false; break; }
			}
			if (!Clear) break;
			for (const auto& Vendor : Villagers)
				if (FVector::DistSquared2D(P,Vendor.Driver->GetComponentLocation())<FMath::Square(165.))
				{ Clear=false; break; }
			if (!Clear) break;
			for (const auto& Other : VillageWalks)
				if (FMath::PointDistToSegment(P,Other.Home,Other.End)<130.) { Clear=false; break; }
			if (!Clear) break;
			Prev=P;
		}
		if (!Clear) continue;
		Anim->ResidentClips.Add(Clip);
		Driver.WalkIndex=VillageWalks.Add(FVillageWalk{Local,Home,Prev,Patrol?117.f:92.f,.18f*(Local%6)});
		if (TraceWalks()) UE_LOG(LogTemp,Display,TEXT("VillageWalk plan local=%d stop=%d span=%.0f %s"),
			Local,StopIndex,FVector::Dist2D(Home,Prev),*LocalNames[Local]);
		return;
	}
}

bool ADBWorld::StepVillageWalk(FResidentDriver& Driver,const FVector& Here,float Dt)
{
	auto& Walk=VillageWalks[Driver.WalkIndex];
	auto* Mesh=Driver.Mesh;
	auto* Anim=Cast<UDBAnimInstance>(Mesh->GetAnimInstance());
	if (!Anim || Anim->ResidentClips.Num()!=5) return false;
	auto& R=Anim->Resident;
	R.Layer.Active=true;
	FVector& Feet=LocalPositions[Walk.Local];
	const double Range=FVector::Dist2D(Feet,Here);
	// Stop outside the player's collision radius and stay still for a
	// conversation. Hysteresis avoids switching repeatedly on its edge.
	const bool Greeting=Range<(Walk.Greeting?416.:317.);
	if (Greeting!=Walk.Greeting && TraceWalks())
		UE_LOG(LogTemp,Display,TEXT("VillageWalk greeting local=%d near=%d distance=%.0f"),
			Walk.Local,int(Greeting),Range);
	Walk.Greeting=Greeting;
	if (Walk.Pause>0.f) Walk.Pause-=Dt;
	const FVector Goal=Walk.Returning ? Walk.Home : Walk.End;
	const FVector Direction=(Goal-Feet).GetSafeNormal2D();
	const double Desired=(Greeting ? (Here-Feet).Rotation().Yaw : Direction.Rotation().Yaw)-90.;
	const double Current=Mesh->GetComponentRotation().Yaw;
	const double Yaw=FMath::FixedTurn(Current,Desired,Dt*162.);
	Mesh->SetWorldRotation(FRotator(0.,Yaw,0.));
	if (Greeting || Walk.Pause>0.f || FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,Desired))>16.) return false;
	FVector Cart,Axis;
	if (CaravanPosition(Cart,Axis))
	{
		const FVector Gap=Feet-Cart;
		if (FMath::Abs(Gap|Axis)<525. && FMath::Abs((Gap^Axis).Z)<300.) return false;
	}
	const double Remaining=FVector::Dist2D(Feet,Goal);
	const double Step=FMath::Min(Remaining,Walk.Speed*double(Dt));
	Feet+=Direction*Step;
	Feet.Z=Elevation(Feet.X,Feet.Y)+2.;
	Mesh->SetWorldLocation(Feet);
	Walk.Travelled+=Step;
	if (Remaining-Step<.5)
	{
		Walk.Returning=!Walk.Returning;
		Walk.Pause=(bNight ? 1.2f : 2.7f)+.39f*(Walk.Local%5);
	}
	if (TraceWalks() && Walk.Travelled>=125. && Walk.Travelled-Step<125.)
		UE_LOG(LogTemp,Display,TEXT("VillageWalk moving local=%d distance=%.1f displacement=%.1f"),
			Walk.Local,Walk.Travelled,FVector::Dist2D(Feet,Walk.Home));
	// Keep the walk's arm swing and hip motion. Wren's authored walk
	// lowers the gaze 13–17 degrees, enough to hide the eyes under the
	// brim. Ease the neck out of the greeting while looking along the path.
	static const FName ShepherdWalkTag(TEXT("ShepherdDriver"));
	R.Layer.Active=Mesh->ComponentHasTag(ShepherdWalkTag);
	if(R.Layer.Active)
	{
		auto& J=R.Layer.Joints;
		for(auto& Joint:J) Joint.Turn=FQuat::Identity;
		R.Nod=FMath::FInterpTo(R.Nod,11.f,Dt,5.2f);
		R.Look=FMath::FInterpTo(R.Look,0.f,Dt,6.f);
		J[2].Turn=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(.31*R.Nod));
		J[3].Turn=FQuat(FVector::UpVector,FMath::DegreesToRadians(.55*R.Look))*
			FQuat(FVector::ForwardVector,FMath::DegreesToRadians(.69*R.Nod));
	}
	R.Time+=Dt*R.Tempo;
	Anim->Play(Anim->ResidentClips[4].Get(),.25f);
	// Both source walks cover 74 cm per 20 frames at 30 Hz. Match that
	// cadence to the route speed without changing the path or timing.
	Anim->Advance(Dt,Walk.Speed/(111.f*float(Mesh->GetComponentScale().X)),true);
	AnimateResidentFabric(R,Dt,float(Range));
	return true;
}
