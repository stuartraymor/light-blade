#include "World/DBWorld.h"
#include "DBAssets.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Distances from the two road entrances, in centimetres. Banks alternate
	// along the verges, leaving gaps across the path for the lead attackers.
	struct FDrift
	{
		double Along, Across, HalfWidth, Skew, Height;
	};
	constexpr FDrift Banks[]={
		{960.,-1190.,720., .26,  78.}, {1380.,1260.,920.,-.26,105.},
		{1690.,-390.,940.,-.16,  84.}, {2230., 720.,1080.,.36,108.},
		{2530.,-1540.,1170.,.21,126.}, {2840.,2120.,1160.,-.32,110.},
		{3010.,-460.,1480.,-.13,115.}, {3530., 960.,1450.,.12,132.},
		{3940.,-2060.,1620.,-.45,145.},{4270., 80.,1950.,.35,157.},
		{4790.,1970.,1820.,-.26,136.}, {5250.,-1680.,2150.,.24,186.},
		{5730.,1030.,2130.,-.21,152.}, {6500.,-1210.,2270.,.08,182.},
		{6900.,2170.,2200.,-.34,216.}
	};
	constexpr int Columns=15;
	constexpr double Edge[]={-.20, .05, .26, .50, .82, 1.28, 1.64};
	constexpr double Density[]={0., .47, .93, 1., .56, .12, 0.};
	constexpr int Rows=UE_ARRAY_COUNT(Edge);
	static_assert(Rows==UE_ARRAY_COUNT(Density));
}

// Locally scattered moonlight under the distant canopy and across the moor.
// Share the lantern update clock and the additive shader. One depth-tested
// draw, no particles, light actors, camera-facing billboards or collisions.
void ADBWorld::UpdateNightMist(const FVector& At,double Time)
{
	if(!Stops.IsValidIndex(27)) return;
	// The graveyard and the fallen cloister share the banks of the pine road.
	int32 Nearest=26;
	double Gap=FVector::DistSquared2D(Stops[26].Position,At);
	for(int32 Site:{27,23,25})
	{
		if(Site<26 && !HasRuins()) continue;
		const double Other=FVector::DistSquared2D(Stops[Site].Position,At);
		if(Other<Gap) { Gap=Other; Nearest=Site; }
	}
	const bool Hollowpine=Nearest!=27;
	const FVector& Entrance=Stops[Nearest].Position;
	if(Gap>FMath::Square(15000.))
	{
		if(NightMist && NightMist->IsVisible()) NightMist->SetVisibility(false);
		return;
	}
	if(!NightMist)
	{
		auto* Material=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight"));
		if(!Material) return;
		NightMist=NewObject<UProceduralMeshComponent>(this);
		NightMist->SetupAttachment(RootComponent);
		NightMist->SetCastShadow(false);
		NightMist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NightMist->SetCanEverAffectNavigation(false);
		NightMist->SetMaterial(0,Material);
		NightMist->RegisterComponent();
		MistPoints.SetNumUninitialized(UE_ARRAY_COUNT(Banks)*Rows*Columns);
		MistColours.SetNumUninitialized(MistPoints.Num());
	}
	NightMist->SetVisibility(true);
	NightMist->SetWorldLocation(Entrance);
	const FVector Local=At-Entrance;
	int32 Index=0;
	for(const auto& Bank:Banks)
	{
		const double Phase=Bank.Along*.017;
		const double Wind=97.*sin(.195*Time+Phase);
		for(int Column=0;Column<Columns;++Column)
		{
			const double U=2.*Column/(Columns-1)-1.;
			const double Swell=sin(U*5.4+Phase+Time*.27);
			const double Curl=cos(U*10.3-Phase-Time*.49);
			const double X=Bank.Along+Bank.Skew*Bank.HalfWidth*U+Swell*66.;
			const double Y=Bank.Across+Bank.HalfWidth*U+Wind;
			const double Z=Elevation(Entrance.X+X,Entrance.Y+Y)-Entrance.Z;
			const double Distance=FVector::Dist2D(Local,FVector(X,Y,Z));
			// Dissolve close to the player, well outside melee range. Keep
			// the densest mist behind the second rank at normal camera height.
			const double Range=FMath::SmoothStep(590.,1730.,Distance)*(1.-FMath::SmoothStep(5200.,7800.,Distance));
			double Fade=Range*(1.-U*U)*(1.-U*U)*(.80+.17*Swell+.14*Curl);
			double Height=Bank.Height*(.94-.18*U*U+.23*Swell+.14*Curl);
			double Shear=42.;
			if(Hollowpine)
			{
				// Shallow on the open approach, deeper among the roots and
				// behind the pack. Let the tops curl away from the still base.
				const double Verge=FMath::SmoothStep(365.,1230.,FMath::Abs(Y));
				const double Shelter=FMath::Max(.76*Verge,FMath::SmoothStep(1960.,4210.,X));
				Fade*=.90+.54*Shelter;
				Height*=1.+Shelter*(.36+.18*Curl);
				Shear+=Shelter*(Wind*.52+33.*Swell);
			}
			for(int Row=0;Row<Rows;++Row)
			{
				MistPoints[Index]=FVector(X,Y+Edge[Row]*Shear,Z+Height*Edge[Row]);
				const double Weight=Fade*Density[Row];
				// Additive light uses RGB times alpha. Redistribute the same
				// moonlight over 36 alpha steps to avoid pulsing at low density.
				MistColours[Index++]=Hollowpine
					? FColor(2,3,4,uint8(FMath::RoundToInt(36.*Weight)))
					: FColor(9,15,21,uint8(FMath::RoundToInt(7.*Weight)));
			}
		}
	}
	if(NightMist->GetNumSections())
	{
		NightMist->UpdateMeshSection(0,MistPoints,{}, {},MistColours,{});
		return;
	}
	TArray<int32> Faces;
	Faces.Reserve(UE_ARRAY_COUNT(Banks)*(Columns-1)*(Rows-1)*6);
	for(int Start=0;Start<Index;Start+=Rows*Columns)
		for(int Col=0;Col<Columns-1;++Col)
			for(int Row=0;Row<Rows-1;++Row)
			{
				const int I=Start+Col*Rows+Row;
				Faces.Append({I,I+1,I+Rows,I+Rows,I+1,I+Rows+1});
			}
	NightMist->CreateMeshSection(0,MistPoints,Faces,{}, {},MistColours,{},false);
}
