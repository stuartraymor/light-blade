#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "Settlement/DBCaravan.h"
#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace DBTraffic
{
	// Travel in the same coordinate frame as the cart ruts. Reserve room
	// for the draft handles, gate posts, the public hearth and home spawns.
	struct FRun { int Stop; double Begin, End, Turn, First; };
	constexpr FRun Runs[] = {
		{1, -2560., 10300., 172., 2050.}, // Sunfield to the west gate
		{2, -1790., 4850., 154., 2270.},
		{6, 175., 5690., 170., 2580.}, // Turn in the square east of the Greenvale bakehouse
		{9, -1680., 4760., 148., 1820.},
		{10, -1800., 6650., 175., 3260.},
		{17, -1120., 135., 141., -680.}, // Leave room for the lead guard outside Alder Hollow's palisade
		{22, -1140., 10050., 206., 2970.},
		// Paved market streets follow local +X between the stall rows.
		{3, -310., 3990., 194., 2040.},
		{7, -285., 3260., 179., 1575.},
		{8, -300., 3425., 179., 1720.}
	};

	struct FJourney
	{
		FRun Route;
		const DBFrontier::FCartway* Track = nullptr;
		FVector Origin, Along, Right;
		double Progress = 0., Speed = 118.;

		double Length() const { return 2.*(Route.End-Route.Begin+UE_PI*Route.Turn); }

		// Two semicircles join opposite lanes with a continuous tangent.
		// Narrow to the centre of the worn track outside the turning bays.
		FVector Sample(double S) const
		{
			const double R=Route.Turn, L=Route.End-Route.Begin, Arc=UE_PI*R;
			S=FMath::Fmod(S+Length(), Length());
			double X=0., Y=0.;
			if (S<L || (S>=L+Arc && S<2.*L+Arc))
			{
				const bool Outbound=S<L;
				X=Outbound ? Route.Begin+S : Route.End-(S-L-Arc);
				const double Ends=FMath::Min(X-Route.Begin,Route.End-X);
				Y=(Outbound?-1.:1.)*FMath::Lerp(R,39.,FMath::SmoothStep(0.,750.,Ends));
			}
			else
			{
				const bool FarEnd=S<L+Arc;
				const double Angle=(FarEnd ? S-L : S-2.*L-Arc)/R;
				X=(FarEnd ? Route.End : Route.Begin)+(FarEnd?R:-R)*FMath::Sin(Angle);
				Y=(FarEnd?-R:R)*FMath::Cos(Angle);
			}
			return Origin+Along*X+Right*(Y+(Track ? Track->Centre(X) : 0.));
		}
	};

#if !UE_BUILD_SHIPPING
	// Probe a complete circuit while the test world is still stationary.
	// Ground collision uses both the trunk grid and individual building meshes.
	void CheckClearance(const ADBWorld& Land, const FJourney& Path)
	{
		int Samples=0, Blocked=0, Trees=0;
		double Crossfall=0.;
		int DivertedCount=0, EscortHits=0, SwingHits=0, BendSamples=0;
		double HullGap=DBL_MAX, PersonGap=DBL_MAX;
		FVector Previous[3]={FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
		FCollisionQueryParams Query(NAME_None,true);
		for (double S=0.; S<Path.Length(); S+=55.)
		{
			const FVector P=Path.Sample(S);
			const FVector Axis=(Path.Sample(S+46.)-Path.Sample(S-46.)).GetSafeNormal2D();
			const FVector Side(-Axis.Y,Axis.X,0.);
			const FVector Left=P-Side*78., Right=P+Side*78.;
			Crossfall=FMath::Max(Crossfall,FMath::Abs(Land.Elevation(Left.X,Left.Y)-Land.Elevation(Right.X,Right.Y)));
			// The moving company uses projected yaw change per cm. Sample
			// the same curve here, including both semicircular turnarounds.
			const FVector Prior=(Path.Sample(S+41.)-Path.Sample(S-51.)).GetSafeNormal2D();
			const double Curve=FMath::Atan2((Prior^Axis).Z, Prior|Axis)/5.;
			BendSamples+=int(FMath::Abs(Curve)>.0012);
			const FVector Centre(P.X,P.Y,Land.Elevation(P.X,P.Y));
			FVector Stations[4]={{233.,0.,0.}};
			for(int Slot=1;Slot<=3;++Slot)
			{
				bool Diverted=false;
				FVector& Q=Stations[Slot];
				const bool Clear=ADBCaravan::EscortStation(Land,Centre,Axis,Slot,Curve,Q,Diverted);
				DivertedCount+=int(Diverted);
				FVector Here=Centre+Axis*Q.X+Side*Q.Y;
				Here.Z=Land.Elevation(Here.X,Here.Y)+91.;
				// Detect corner cuts between neighbouring samples as well
				// as blocked destinations. These are coarse 55 cm chords.
				const FVector& Start=Previous[Slot-1];
				const bool Swing=Samples>0 && (Land.TrunkFraction(Start,Here)<.999 ||
					Land.GetWorld()->SweepTestByChannel(Start,Here,FQuat::Identity,ECC_Visibility,
						FCollisionShape::MakeSphere(34.f),Query));
				if((!Clear || Swing) && EscortHits+SwingHits<3)
					UE_LOG(LogTemp,Display,TEXT("EscortOverlap stop=%d s=%.0f slot=%d station=%d swing=%d %s"),
						Path.Route.Stop,S,Slot,int(!Clear),int(Swing),*Here.ToString());
				EscortHits+=int(!Clear);
				SwingHits+=int(Swing);
				Previous[Slot-1]=Here;
				const double DX=FMath::Max(0.,FMath::Abs(Q.X)-106.);
				const double DY=FMath::Max(0.,FMath::Abs(Q.Y)-92.);
				HullGap=FMath::Min(HullGap,FMath::Sqrt(DX*DX+DY*DY)-34.);
				for(int J=0;J<Slot;++J)
					PersonGap=FMath::Min(PersonGap,FVector::Dist2D(Q,Stations[J])-68.);
			}
			++Samples;
			for (double Offset : {-75.,0.,75.})
			{
				FVector Mid=P+Side*Offset;
				Mid.Z=Land.Elevation(Mid.X,Mid.Y)+102.;
				const FVector Start=Mid-Axis*95., End=Mid+Axis*95.;
				FHitResult Hit;
				const bool Tree=Land.TrunkFraction(Start,End)<.999;
				if(!Tree && !Land.GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Query)) continue;
				if (Blocked<3)
				{
					const auto* Item=Cast<UStaticMeshComponent>(Hit.GetComponent());
					const FString Obstacle=Tree ? TEXT("trunk") : GetNameSafe(Item ? Item->GetStaticMesh() : nullptr);
					UE_LOG(LogTemp,Display,TEXT("RouteOverlap stop=%d s=%.0f offset=%.0f object=%s %s"),Path.Route.Stop,S,Offset,*Obstacle,*Mid.ToString());
				}
				++Blocked;
				Trees+=int(Tree);
				break;
			}
		}
		UE_LOG(LogTemp,Display,TEXT("RouteClearance stop=%d samples=%d blocked=%d trees=%d crossfall=%.1f"),Path.Route.Stop,Samples,Blocked,Trees,Crossfall);
		UE_LOG(LogTemp,Display,TEXT("EscortClearance stop=%d probes=%d bends=%d diverted=%d blocked=%d swings=%d hullGap=%.1f personGap=%.1f"),
			Path.Route.Stop,Samples*3,BendSamples,DivertedCount,EscortHits,SwingHits,HullGap,PersonGap);
	}
#endif
}

struct FDBRoadTraffic
{
	TArray<DBTraffic::FJourney> Journeys;
	TWeakObjectPtr<ADBCaravan> Company;
	int Active=INDEX_NONE;
	double Hold=0., Pace=0., Clock=0.;
	FVector Centre=FVector::ZeroVector, Direction=FVector::ForwardVector;
};

void ADBWorld::StartRoadTraffic()
{
	const bool Test=FParse::Param(FCommandLine::Get(), TEXT("FrontierTest"));
	if (Test && !FParse::Param(FCommandLine::Get(), TEXT("PatrolTest"))) return;
	Traffic=MakeShared<FDBRoadTraffic>();
	FRandomStream Random(Test ? 7421 : int32(FPlatformTime::Cycles()));
	for (const auto& Run : DBTraffic::Runs)
	{
		if (!Stops.IsValidIndex(Run.Stop)) continue;
		const auto& Stop=Stops[Run.Stop];
		const FVector Axis=FRotator(0,Stop.Yaw,0).Vector();
		DBTraffic::FJourney Route{Run,nullptr,Stop.Position,Axis,FVector(-Axis.Y,Axis.X,0.)};
		for (const auto& Lane : DBFrontier::Cartways)
			if (Lane.Stop==Run.Stop) Route.Track=&Lane;
		Route.Speed=Random.FRandRange(104.f,124.f);
		Route.Progress=Run.First-Run.Begin+Random.FRandRange(-275.f,275.f);
		Traffic->Journeys.Add(Route);
#if !UE_BUILD_SHIPPING
		if(Test) DBTraffic::CheckClearance(*this,Route);
#endif
	}
	// The stops are kilometres apart. Reuse the same physical rig when the
	// player changes regions, leaving only a distance counter on other roads.
	Traffic->Company=GetWorld()->SpawnActor<ADBCaravan>();
	if (auto* Cart=Traffic->Company.Get()) Cart->SetActorHiddenInGame(true);
	UE_LOG(LogTemp, Display, TEXT("Caravan routes %d physical companies %d"), Traffic->Journeys.Num(), int32(Traffic->Company.IsValid()));
}

bool ADBWorld::CaravanPosition(FVector& Position, FVector& Forward) const
{
	if (!Traffic || Traffic->Active==INDEX_NONE || !Traffic->Company.IsValid()) return false;
	Position=Traffic->Centre;
	Forward=Traffic->Direction;
	return true;
}

int ADBWorld::NearbyCaravan(const FVector& Here) const
{
	FVector Centre, Forward;
	if (!CaravanPosition(Centre,Forward)) return INDEX_NONE;
	const FVector Closest=Centre+Forward*FMath::Clamp(FVector::DotProduct(Here-Centre,Forward),-165.,330.);
	return FVector::DistSquared(Here, Closest)<FMath::Square(330.) ? Traffic->Journeys[Traffic->Active].Route.Stop : INDEX_NONE;
}

void ADBWorld::HailCaravan()
{
	if(Traffic && Traffic->Active!=INDEX_NONE) Traffic->Hold=6.;
}

void ADBWorld::UpdateRoadTraffic(const FVector& Hero, float DeltaSeconds)
{
	if (!Traffic || !Traffic->Company.IsValid()) return;
	auto& State=*Traffic;
	auto* Cart=State.Company.Get();
	const double Dt=FMath::Clamp(double(DeltaSeconds),0.,.15);
	State.Hold=FMath::Max(0., State.Hold-Dt);
	int Visible=INDEX_NONE;
	FVector Here=FVector::ZeroVector;
	for (int I=0; I<State.Journeys.Num(); ++I)
	{
		auto& Journey=State.Journeys[I];
		const double Cruise=Journey.Speed*(bNight?.91:1.);
		double Speed=Cruise;
		if (I==State.Active)
		{
			const FVector Gap=Hero-State.Centre;
			const double Along=Gap | State.Direction;
			const bool InWay=Along>0. && Along<550. && FMath::Abs((Gap ^ State.Direction).Z)<145.;
			State.Pace=FMath::FInterpConstantTo(State.Pace,(InWay || State.Hold>0.)?0.:Cruise,Dt,215.);
			Speed=State.Pace;
		}
		Journey.Progress+=Dt*Speed;
		if (Journey.Progress>Journey.Length()) Journey.Progress-=Journey.Length();
		if (FVector::DistSquared2D(Hero,Journey.Origin)>FMath::Square(Journey.Route.End+10600.)) continue;
		const FVector P=Journey.Sample(Journey.Progress);
		if (FVector::DistSquared2D(Hero,P)<FMath::Square(I==State.Active ? 10000. : 9450.))
		{
			Visible=I;
			Here=P;
		}
	}
	if (Visible!=State.Active)
	{
		State.Active=Visible;
		State.Hold=0.;
		Cart->SetActorHiddenInGame(Visible==INDEX_NONE);
		if (Visible!=INDEX_NONE)
		{
			State.Pace=State.Journeys[Visible].Speed;
			UE_LOG(LogTemp,Display,TEXT("Caravan approach %s"),*Stops[State.Journeys[Visible].Route.Stop].Label);
		}
	}
	if (Visible==INDEX_NONE) return;
	const auto& Run=State.Journeys[Visible];
	State.Direction=(Run.Sample(Run.Progress+46.)-Run.Sample(Run.Progress-46.)).GetSafeNormal2D();
	const FVector Rear=Here-State.Direction*105., Front=Here+State.Direction*105.;
	const double Rise=Elevation(Front.X, Front.Y)-Elevation(Rear.X, Rear.Y);
	FRotator Facing=State.Direction.Rotation();
	Facing.Pitch=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Rise,210.)),-14.,14.);
	Here.Z=Elevation(Here.X, Here.Y);
	State.Centre=Here;
	State.Clock+=Dt;
	Cart->UpdateConvoy(*this,Here,Facing,float(State.Clock),float(State.Pace),bNight);
}
