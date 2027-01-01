#include "World/DBDeepwood.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "World/DBFrontierLayout.h"
#include "World/DBSpiderLair.h"
#include "World/DBWorld.h"

using namespace DBFrontier;

namespace
{
	// One row per tree. To add a tree, import its mesh under World/Deepwood
	// and give it a row. Sizes are those of the mesh itself, in cm. A name with
	// a folder is read from World/Deepwood, a plain one from the first kit.
	//   Far     optional separate distance mesh, or nullptr if the mesh has LODs
	//   Trunk   radius at chest height, Foot widens it to the upright roots
	//   Edge, Middle, Heart  chance weights inside each band of the forest
	enum class ERole : uint8 { Giant, Canopy, Young, Titan, Haunted };
	#define ANCIENT(Name) TEXT("GiantTrees/StaticMeshes/") TEXT(Name)
	#define HAUNTED(Name) TEXT("HauntedTrees/StaticMeshes/") TEXT(Name)
	#define EXTRA(Name) TEXT("ExtraTrees/StaticMeshes/") TEXT(Name)
	#define GROWN(Name) TEXT("Undergrowth/StaticMeshes/") TEXT(Name)
	struct FTimber
	{
		const TCHAR* Mesh;
		const TCHAR* Far;
		ERole Role;
		double Height,Trunk,Foot,Crown;
		double Low,High;                // planted height range
		double Edge,Middle,Heart;
		const TCHAR* Moss;
		bool Broadleaf;
	};
	constexpr FTimber Timbers[]={
		{TEXT("CrownOak"),nullptr,ERole::Giant,3238.,138.,1.42,1500.,4500.,5700.,1.,1.,1.1,TEXT("CrownOak_Moss"),true},
		{TEXT("ArchOak"),nullptr,ERole::Giant,2508.,124.,1.42,1150.,3900.,4700.,.6,.4,.3,TEXT("ArchOak_Moss"),true},
		{TEXT("NeedleSpire"),nullptr,ERole::Giant,3400.,76.,1.30,470.,4700.,6000.,.1,.4,.6,nullptr,false},
		{TEXT("CrownOak"),nullptr,ERole::Canopy,3238.,138.,1.42,1500.,2600.,3500.,.7,.45,.3,TEXT("CrownOak_Moss"),true},
		{TEXT("ArchOak"),nullptr,ERole::Canopy,2508.,124.,1.42,1150.,2500.,3200.,.7,.45,.3,TEXT("ArchOak_Moss"),true},
		{TEXT("HollowRoad"),nullptr,ERole::Canopy,2138.,114.,1.42,980.,2350.,2950.,.6,.4,.3,TEXT("HollowRoad_Moss"),true},
		{TEXT("WidowOak"),nullptr,ERole::Canopy,2041.,106.,1.42,1000.,2350.,2900.,.5,.3,.2,TEXT("WidowOak_Moss"),true},
		{TEXT("NeedleSpire"),nullptr,ERole::Canopy,3400.,76.,1.22,470.,2700.,3500.,.6,.9,1.,nullptr,false},
		{TEXT("BlackFir"),nullptr,ERole::Canopy,2900.,78.,1.22,560.,2600.,3500.,.8,.9,1.,nullptr,false},
		{TEXT("WindPine"),nullptr,ERole::Canopy,2600.,73.,1.22,480.,2600.,3400.,.8,.8,.8,nullptr,false},
		{TEXT("Copse"),nullptr,ERole::Young,1089.,31.,1.22,400.,680.,1350.,1.,.8,.6,nullptr,true},
		{TEXT("YoungFir"),nullptr,ERole::Young,500.,17.,1.22,130.,310.,640.,1.,1.,.8,nullptr,false},
		// Ancients carry their own moss, ivy and ferns. Their arms grow along +X.
		{ANCIENT("ancient0"),nullptr,ERole::Giant,4264.,260.,1.,1700.,3900.,4800.,.5,1.3,1.9,nullptr,true},
		{ANCIENT("ancient1"),nullptr,ERole::Giant,5169.,340.,1.,1950.,4700.,5700.,.3,1.1,1.7,nullptr,true},
		{ANCIENT("ancient2"),nullptr,ERole::Giant,3583.,290.,1.,1950.,3300.,4100.,.5,1.2,1.6,nullptr,true},
		{ANCIENT("canopy0"),nullptr,ERole::Canopy,3236.,90.,1.,850.,2900.,3700.,1.1,1.5,1.7,nullptr,true},
		{ANCIENT("canopy1"),nullptr,ERole::Canopy,3673.,110.,1.,1000.,3300.,4200.,.8,1.4,1.7,nullptr,true},
		{ANCIENT("canopy2"),nullptr,ERole::Canopy,2893.,75.,1.,800.,2600.,3300.,1.2,1.3,1.2,nullptr,true},
		{ANCIENT("titan0"),nullptr,ERole::Titan,8655.,420.,1.,1900.,8000.,9200.,1.,1.,1.,nullptr,false},
		{ANCIENT("titan1"),nullptr,ERole::Titan,10180.,510.,1.,2300.,9200.,10800.,.8,.8,.8,nullptr,false},
		{EXTRA("ancient3"),nullptr,ERole::Giant,4350.,315.,1.,1950.,3900.,4900.,.4,1.2,1.7,nullptr,true},
		{EXTRA("ancient4"),nullptr,ERole::Giant,4150.,235.,1.,1950.,3700.,4700.,.5,1.2,1.7,nullptr,true},
		// The scary old trees of the dark heart. Their faces look along +X.
		{HAUNTED("haunted0"),nullptr,ERole::Haunted,2960.,220.,1.,1250.,2650.,3400.,0.,0.,0.,nullptr,true},
		{HAUNTED("haunted1"),nullptr,ERole::Haunted,3360.,270.,1.,1400.,3000.,3800.,0.,0.,0.,nullptr,true},
		{HAUNTED("haunted2"),nullptr,ERole::Haunted,2750.,250.,1.,1200.,2500.,3200.,0.,0.,0.,nullptr,true},
		{EXTRA("haunted3"),nullptr,ERole::Haunted,3240.,260.,1.,1300.,2900.,3700.,0.,0.,0.,nullptr,true},
		{EXTRA("haunted4"),nullptr,ERole::Haunted,2450.,290.,1.,1250.,2200.,2900.,0.,0.,0.,nullptr,true},
		{HAUNTED("deadtree0"),nullptr,ERole::Haunted,1950.,160.,1.,650.,1700.,2250.,0.,0.,0.,nullptr,false},
		// Young firs have no weight, so only the undergrowth step plants them.
		{GROWN("fir0"),nullptr,ERole::Canopy,520.,11.,1.,140.,300.,640.,0.,0.,0.,nullptr,false},
		{GROWN("fir1"),nullptr,ERole::Canopy,1150.,19.,1.,300.,650.,1400.,0.,0.,0.,nullptr,false}};
	constexpr int32 Kinds=UE_ARRAY_COUNT(Timbers);
	constexpr int32 FirstAncient=12,FirstCanopy=15,FirstExtra=20,FirstHaunted=22,DeadTree=27,FirstFir=28;
	// Trees that may stand beside the trail with their arms over the path.
	constexpr int32 Ancestors[]={12,13,14,20,21};
	bool IsNew(int32 Kind) { return Kind>=FirstAncient; }
	constexpr double FarFrom=6500.;     // swap to Far at this distance

	int32 Choose(ERole Role,double Deep,float Roll,bool Ancients)
	{
		double Total=0.,Weights[Kinds];
		for(int32 I=0;I<Kinds;++I)
		{
			const auto& T=Timbers[I];
			Weights[I]=T.Role!=Role || (IsNew(I) && !Ancients) ? 0. : Deep<.55 ? FMath::Lerp(T.Edge,T.Middle,FMath::SmoothStep(.12,.55,Deep))
				: FMath::Lerp(T.Middle,T.Heart,FMath::SmoothStep(.55,.90,Deep));
			Total+=Weights[I];
		}
		double Left=Roll*Total;
		int32 Last=INDEX_NONE;
		for(int32 I=0;I<Kinds;++I) if(Weights[I]>0.) { Last=I; if((Left-=Weights[I])<0.) return I; }
		return Last;
	}

	UStaticMesh* ForestMesh(const FString& Name)
	{
		return DBAssets::Find<UStaticMesh>(TEXT("World/Deepwood/")+
			(Name.Contains(TEXT("/")) ? Name : TEXT("DeepForest/StaticMeshes/")+Name));
	}

	struct FStem { FVector P; double Radius,Crown; bool Giant; };

	// Night in the dark heart, as multiples of the open-air values. Console
	// variables, so a picture can be matched in one run of the game.
	TAutoConsoleVariable<float> WoodExposure(TEXT("db.Wood.Exposure"),1.4f,TEXT("Stops added at night"));
	TAutoConsoleVariable<float> WoodSky(TEXT("db.Wood.Sky"),1.f,TEXT("Night sky light"));
	TAutoConsoleVariable<float> WoodMoon(TEXT("db.Wood.Moon"),.7f,TEXT("Night moonlight"));
	TAutoConsoleVariable<float> WoodGap(TEXT("db.Wood.Gap"),130.f,TEXT("Candela of each moon gap"));
	TAutoConsoleVariable<float> WoodShaft(TEXT("db.Wood.Shaft"),1.f,TEXT("Glow of the air inside each moon shaft"));
	TAutoConsoleVariable<int32> WoodShadows(TEXT("db.Wood.Shadows"),1,TEXT("Nearest moon shaft and trail lantern cast shadows in Beautiful mode"));
	TAutoConsoleVariable<float> WoodDay(TEXT("db.Wood.Day"),1.f,TEXT("Contrast and warm green air under the trees by day"));
	TAutoConsoleVariable<float> WoodDayLift(TEXT("db.Wood.DayLift"),.65f,TEXT("Stops added by day in the outer forest, never in the dark hearts"));
	TAutoConsoleVariable<float> WoodDayWarm(TEXT("db.Wood.DayWarm"),1.f,TEXT("Warm sun instead of green shade by day in the outer forest"));
	TAutoConsoleVariable<float> WoodDaySun(TEXT("db.Wood.DaySun"),1.f,TEXT("Stronger warm sun and less green shade under the trees by day, 0 is the older look"));
	TAutoConsoleVariable<int32> WoodSmall(TEXT("db.Wood.SmallShadows"),1,TEXT("Ferns, shrubs, logs and limbs cast shadows in Beautiful mode. Read once, when the forest is planted"));
	TAutoConsoleVariable<float> WoodPits(TEXT("db.Wood.Pits"),1.f,TEXT("How far the light falls in the black stretches"));
	TAutoConsoleVariable<float> WoodSilver(TEXT("db.Wood.Silver"),1.f,TEXT("Moonlit mist far behind the trunks"));
	TAutoConsoleVariable<float> WoodVeil(TEXT("db.Wood.Veil"),2.4f,TEXT("Faint mist between the trunks that turns the nearer ones into outlines, 0 for none"));
	TAutoConsoleVariable<float> WoodVeilBody(TEXT("db.Wood.VeilBody"),.65f,TEXT("How much of what lies behind it that mist hides"));
	TAutoConsoleVariable<int32> WoodPass(TEXT("db.Wood.Pass"),0,TEXT("Set to 1 to send the large shadow through the nearest moon shaft now"));
	TAutoConsoleVariable<float> WoodMist(TEXT("db.Wood.Mist"),.027f,TEXT("Night mist brightness"));
	TAutoConsoleVariable<float> WoodFog(TEXT("db.Wood.Fog"),1.f,TEXT("Night distance haze"));
	TAutoConsoleVariable<float> WoodReach(TEXT("db.Wood.Reach"),190.f,TEXT("Metres to which trees are drawn from inside the wood, 0 for no limit"));
	TAutoConsoleVariable<float> WoodRoots(TEXT("db.Wood.Roots"),1.f,TEXT("Draw range of root pieces inside the wood, 1 is the full range"));
	TAutoConsoleVariable<float> WoodVignette(TEXT("db.Wood.Vignette"),.32f,TEXT("Added night vignette"));

	// Buckets for spacing trees, painting shade and finding a trunk to climb.
	class FStems
	{
		TMap<FIntPoint,TArray<FStem>> Cells;
		static constexpr double Size=1500.;
	public:
		void Add(const FStem& Stem)
		{
			Cells.FindOrAdd(FIntPoint(FMath::FloorToInt(Stem.P.X/Size),FMath::FloorToInt(Stem.P.Y/Size))).Add(Stem);
		}
		template<class Visitor> void Near(double X,double Y,double Reach,Visitor Visit) const
		{
			for(int A=FMath::FloorToInt((X-Reach)/Size);A<=FMath::FloorToInt((X+Reach)/Size);++A)
			for(int B=FMath::FloorToInt((Y-Reach)/Size);B<=FMath::FloorToInt((Y+Reach)/Size);++B)
				if(const auto* Group=Cells.Find(FIntPoint(A,B)))
					for(const FStem& Stem:*Group) Visit(Stem,FMath::Sqrt(FMath::Square(Stem.P.X-X)+FMath::Square(Stem.P.Y-Y)));
		}
		bool Room(const FVector& P,double Radius,double Gap) const
		{
			bool Free=true;
			Near(P.X,P.Y,900.+Radius+Gap,[&](const FStem& Stem,double D){ if(D<Stem.Radius+Radius+Gap) Free=false; });
			return Free;
		}
	};
}

bool ADBWorld::HasDeepwood() const
{
	// Decide once, before the regular forest makes room for the new trees.
	static const TWeakObjectPtr<UStaticMesh> Probe=ForestMesh(Timbers[0].Mesh);
	return bFrontier && Stops.IsValidIndex(DBDeepwood::LairSite) && Probe.IsValid();
}

void ADBWorld::GrowDeepwood()
{
	if(!HasDeepwood())
	{
		UE_LOG(LogTemp,Warning,TEXT("Deepwood kit missing. Run build-deepwood.bat. Keeping the regular forest."));
		return;
	}
	const FVector Arrival=Stops[DBDeepwood::LairSite].Position;
	const FVector Cave=Stops.IsValidIndex(14) ? Stops[14].Position : FVector(1.e9,0,0);
	FRandomStream Random(480213);
	// Without the giant tree kit the first forest still grows on its own.
	const bool Ancients=ForestMesh(Timbers[FirstAncient].Mesh)!=nullptr;
	if(!Ancients) UE_LOG(LogTemp,Warning,TEXT("Giant trees missing. Run build-gianttrees.bat."));
	constexpr int32 Plants=33;
	// The scanned roots, moss and leaves came with the second kit.
	const bool Dressed=ForestMesh(ANCIENT("litter0"))!=nullptr;
	TArray<FTransform> Trees[Kinds],Brush[Plants],Fungus,Sunbeams;
	TArray<FTransform> Boulders[2];
	TArray<TPair<FVector,int32>> Lined;     // trees beside the trail and their shapes
	FStems Stems;
	TArray<TPair<FVector,FVector2D>> Watchers;
	int32 Haunts=0,Giants=0,Canopy=0,Young=0,Arches=0,Titans=0;
	double Tallest=0.;

	auto Land=[&](double X,double Y){ return FVector(X,Y,Elevation(X,Y)); };
	auto Soil=[&](const FVector& P,double Margin)
	{
		if(P.Z<620. || RoadMask[Index(P.X,P.Y)]>12) return false;
		// Keep the village aisle, both arrivals and the first hunts open.
		const FVector A=P-Arrival;
		if(A.X>-1700. && A.X<5400. && FMath::Abs(A.Y)<860.+Margin) return false;
		if(FVector::DistSquared2D(P,Cave)<FMath::Square(3300.+Margin)) return false;
		return true;
	};
	auto Steep=[&](const FVector& P)
	{
		return FMath::Abs(P.Z-Elevation(P.X+180.,P.Y))>120. || FMath::Abs(P.Z-Elevation(P.X,P.Y+180.))>120.;
	};
	auto Plant=[&](int32 Kind,const FVector& P,double Height,bool Giant,double Facing=-1.)
	{
		const FTimber& Type=Timbers[Kind];
		const double Scale=Height/Type.Height;
		// Old trunks thicken faster than they climb.
		const double Girth=Scale*(IsNew(Kind) ? Random.FRandRange(.88f,1.16f) :
			Giant ? Random.FRandRange(1.12f,1.30f) : Random.FRandRange(.98f,1.22f));
		const double Lean=Giant ? (IsNew(Kind) ? 2.4 : 1.1) : 3.2;
		const double Turn=Random.FRandRange(0.f,360.f);
		const FRotator Pose(Random.FRandRange(-Lean,Lean),Facing<0. ? Turn : Facing,Random.FRandRange(-Lean,Lean));
		const FTransform At(Pose,P-FVector(0.,0.,16.+14.*Scale),FVector(Girth,Girth,Scale));
		Trees[Kind].Add(At);
		const double Radius=Type.Trunk*Girth*Type.Foot;
		AddTree(P,float(Radius),Giant ? 900.f : 480.f);
		Stems.Add({P,Radius,Type.Crown*Girth,Giant});
		Tallest=FMath::Max(Tallest,Height);
	};
	auto Each=[&](double Step,auto Visit)
	{
		for(const auto& Heart:DBDeepwood::Hearts)
		{
			const double Reach=Heart.Rim+1800.;
			for(double Y=Heart.Y-Reach;Y<Heart.Y+Reach;Y+=Step) for(double X=Heart.X-Reach;X<Heart.X+Reach;X+=Step)
			{
				const double PX=X+Random.FRandRange(-.42f,.42f)*Step,PY=Y+Random.FRandRange(-.42f,.42f)*Step;
				const float Chance=Random.FRand();
				// The rims overlap between the hearts. Plant that strip once.
				if(&Heart!=&DBDeepwood::Hearts[0] && FMath::Square(PX-DBDeepwood::Hearts[0].X)+
					FMath::Square(PY-DBDeepwood::Hearts[0].Y)<FMath::Square(DBDeepwood::Hearts[0].Rim+1800.)) continue;
				const double Deep=DBDeepwood::Depth(PX,PY);
				if(Deep>.015) Visit(Land(PX,PY),Deep,double(Chance));
			}
		}
	};

	// The same shape never stands twice within 25 metres along the trail.
	auto Fresh=[&](const FVector& P,TConstArrayView<int32> From)
	{
		TArray<int32> Free;
		for(int32 Kind:From)
		{
			bool Used=!ForestMesh(Timbers[Kind].Mesh);
			for(const auto& Other:Lined) if(Other.Value==Kind && FVector::DistSquared2D(Other.Key,P)<FMath::Square(3000.)) Used=true;
			if(!Used) Free.Add(Kind);
		}
		return Free.IsEmpty() ? int32(INDEX_NONE) : Free[Random.RandRange(0,Free.Num()-1)];
	};
	const bool Haunted=Ancients && ForestMesh(Timbers[FirstHaunted].Mesh)!=nullptr;
	constexpr int32 Faces5[]={22,23,24,25,26};
	auto Toward=[](const FVector2D& D){ return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X))+720.,360.); };
	if(Haunted)
	{
		// Every lair has a landmark of its own, facing the hollow.
		for(int32 I=0;I<UE_ARRAY_COUNT(DBDeepwood::Lairs);++I)
		{
			const FVector2D Den(DBDeepwood::Lairs[I].X,DBDeepwood::Lairs[I].Y);
			auto Stand=[&](int32 Kind,double Angle,double Out,double Height)
			{
				const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(Angle)),FMath::Sin(FMath::DegreesToRadians(Angle)));
				const FVector P=Land(Den.X+Way.X*Out,Den.Y+Way.Y*Out);
				const double Radius=Timbers[Kind].Trunk*Height/Timbers[Kind].Height*1.16;
				if(!Soil(P,100.) || Steep(P) || DBDeepwood::TrailGap(P.X,P.Y)<Radius+230. || !Stems.Room(P,Radius,120.)) return;
				Plant(Kind,P,Height,true,Toward(-Way));
				++Haunts;
			};
			const double Turn=I*51.;
			switch(I)
			{
			case 0: for(int32 K=0;K<8;++K) Stand(DeadTree,Turn+K*45.,1260.+90.*FMath::Sin(K*2.7),1650.+K%3*260.); break;    // ring of the dead
			case 1: Stand(26,Turn,1500.,4000.); break;                                                                     // the watcher
			case 2: Stand(23,Turn-19.,1480.,3500.); Stand(25,Turn+19.,1480.,3300.); break;                                 // a gate of two
			case 3: Stand(24,Turn,1420.,3000.); Stand(DeadTree,Turn+120.,1300.,2200.); Stand(DeadTree,Turn+240.,1300.,1800.); break;
			case 4: for(int32 K=0;K<4;++K) Stand(Faces5[K],Turn+K*90.,1500.,2700.+K*180.); break;                          // the council
			case 5: Stand(22,Turn,1430.,3700.); break;
			default: for(int32 K=0;K<5;++K) Stand(DeadTree,Turn+K*32.,1300.,1700.+K*130.); Stand(25,Turn+210.,1500.,4100.); break;
			}
		}
		// Two fallen trees lie across the trail, high enough to walk under.
		for(const FVector2D& Mark:{FVector2D(.55,4),FVector2D(.40,10)})
		{
			const int32 Leg=int32(Mark.Y);
			const FVector2D A(DBDeepwood::Trail[Leg][0],DBDeepwood::Trail[Leg][1]),B(DBDeepwood::Trail[Leg+1][0],DBDeepwood::Trail[Leg+1][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Side(-Way.Y,Way.X),Mid=A+(B-A)*Mark.X;
			const FVector Root=Land(Mid.X-Side.X*1050.,Mid.Y-Side.Y*1050.);
			if(Steep(Root) || DBDeepwood::LairGap(Root.X,Root.Y)<1300. || !Stems.Room(Root,160.,60.)) continue;
			const FVector Over(Side.X*FMath::Cos(.48),Side.Y*FMath::Cos(.48),FMath::Sin(.48));
			Trees[FirstCanopy+1].Emplace(FQuat::FindBetweenNormals(FVector::UpVector,Over),Root-Over*80.,FVector(.95,.95,.80));
			for(int32 K=0;K<4;++K) AddTree(Root+FVector(Side.X,Side.Y,0.)*(K*150.),130.f,float(180.+K*70.));
			Stems.Add({Root,170.,300.,false});
		}
		// Twisted trees with faces crowd both sides of the trail in the dark.
		// Outside it a rare one stands as a warning.
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			for(int32 Side:{-1,1}) for(double Next=Side>0 ? 300. : 1150.;Next<(B-A).Size();Next+=Random.FRandRange(1500.f,2300.f))
			{
				const FVector2D At=A+Way*Next+Left*(Side*Random.FRandRange(660.f,790.f));
				const FVector P=Land(At.X,At.Y);
				const double Deep=DBDeepwood::Depth(P);
				if(Random.FRand()>(Deep>.62 ? 1.f : Deep>.25 ? .10f : 0.f) || !Soil(P,300.) || Steep(P) || DBDeepwood::LairGap(P.X,P.Y)<1250.) continue;
				const int32 Kind=Random.FRand()<.14f ? DeadTree : Fresh(P,Faces5);
				if(Kind==INDEX_NONE) continue;
				const double Height=Random.FRandRange(float(Timbers[Kind].Low),float(Timbers[Kind].High));
				const double Radius=Timbers[Kind].Trunk*Height/Timbers[Kind].Height*1.16;
				if(DBDeepwood::TrailGap(P.X,P.Y)<Radius+210. || !Stems.Room(P,Radius,260.)) continue;
				// Turn the face to the path and a little toward whoever walks in.
				Plant(Kind,P,Height,true,FMath::Fmod(Toward(Left*-Side-Way*.55)+Random.FRandRange(-12.f,12.f)+360.,360.));
				Lined.Emplace(P,Kind);
				if(Kind!=DeadTree) Watchers.Emplace(P+FVector(0.,0.,Height*.13),Left*-Side);
				++Haunts;
			}
		}
	}
	// Four old oaks a side replace the carved trunks of the village aisle.
	for(int Side:{-1,1}) for(int K=0;K<4;++K)
	{
		const FVector P=Land(Arrival.X-650.+K*1430.+Side*190.,Arrival.Y+Side*(1290.+140.*FMath::Sin(K*2.3)));
		Plant(K%2 ? 1 : 0,P,K%2 ? 3300. : 4700.,true);
		++Giants;
	}
	// A few titans stand above every other crown and mark the wood from afar.
	TArray<FVector> Landmarks;
	if(Ancients) Each(4300.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Deep<.05 || Deep>.70 || Chance>.80 || !Soil(P,700.) || Steep(P)) return;
		if(DBDeepwood::TrailGap(P.X,P.Y)<1050. || DBDeepwood::LairGap(P.X,P.Y)<1500. || !Stems.Room(P,520.,700.)) return;
		for(const FVector& Other:Landmarks) if(FVector::DistSquared2D(P,Other)<FMath::Square(9500.)) return;
		const int32 Kind=Choose(ERole::Titan,Deep,Random.FRand(),true);
		Plant(Kind,P,Random.FRandRange(float(Timbers[Kind].Low),float(Timbers[Kind].High)),true);
		Landmarks.Add(P);
		++Titans;
	});
	// Ancients line the hunting trail on alternate sides, arms over the path.
	if(Ancients)
	{
		double Next=400.;
		int32 Side=1;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			const double Length=(B-A).Size();
			for(;Next<Length;Next+=Random.FRandRange(1250.f,1950.f))
			{
				const int32 Kind=Fresh(Land(A.X+Way.X*Next,A.Y+Way.Y*Next),Ancestors);
				if(Kind==INDEX_NONE) continue;
				const double Height=Random.FRandRange(float(Timbers[Kind].Low),float(Timbers[Kind].High));
				const double Radius=Timbers[Kind].Trunk*Height/Timbers[Kind].Height*1.1;
				Side=-Side;
				const FVector2D At=A+Way*Next+Left*(Side*(Radius+Random.FRandRange(330.f,560.f)));
				const FVector P=Land(At.X,At.Y);
				if(DBDeepwood::Depth(P)<.13 || !Soil(P,300.) || Steep(P) || DBDeepwood::LairGap(P.X,P.Y)<1250.) continue;
				// A bend can bring the next stretch of path up to this trunk.
				if(DBDeepwood::TrailGap(P.X,P.Y)<Radius+230. || !Stems.Room(P,Radius,420.)) continue;
				const FVector2D In=Left*-Side;
				const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(In.Y,In.X))+Random.FRandRange(-24.f,24.f);
				Plant(Kind,P,Height,true,FMath::Fmod(Yaw+720.,360.));
				Lined.Emplace(P,Kind);
				++Arches;
			}
			Next-=Length;
		}
	}
	// Then the giants, so every smaller tree makes room for them.
	Each(2350.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Chance>.10+.86*FMath::SmoothStep(.18,.80,Deep) || !Soil(P,420.) || Steep(P)) return;
		if(DBDeepwood::TrailGap(P.X,P.Y)<640. || DBDeepwood::LairGap(P.X,P.Y)<1250. || !Stems.Room(P,300.,Ancients ? 900. : 760.)) return;
		const int32 Kind=Choose(ERole::Giant,Deep,Random.FRand(),Ancients);
		Plant(Kind,P,Random.FRandRange(float(Timbers[Kind].Low),float(Timbers[Kind].High)),true);
		++Giants;
	});
	Each(880.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Chance>.50+.46*FMath::SmoothStep(.05,.60,Deep) || !Soil(P,120.) || Steep(P)) return;
		if(DBDeepwood::TrailGap(P.X,P.Y)<430. || DBDeepwood::LairGap(P.X,P.Y)<820.) return;
		const int32 Kind=Choose(ERole::Canopy,Deep,Random.FRand(),Ancients);
		const auto& Type=Timbers[Kind];
		if(!Stems.Room(P,Type.Trunk*1.45,Type.Broadleaf ? 330. : 215.)) return;
		Plant(Kind,P,Random.FRandRange(float(Type.Low),float(Type.High))*(.90+.10*Deep),false);
		++Canopy;
	});
	Each(1050.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Chance>.52-.20*Deep || !Soil(P,0.) || Steep(P)) return;
		if(DBDeepwood::TrailGap(P.X,P.Y)<370. || DBDeepwood::LairGap(P.X,P.Y)<700. || !Stems.Room(P,45.,130.)) return;
		const int32 Kind=Choose(ERole::Young,Deep,Random.FRand(),Ancients);
		Plant(Kind,P,Random.FRandRange(float(Timbers[Kind].Low),float(Timbers[Kind].High)),false);
		++Young;
	});

	// 0 hazel, 1 ivy, 2 tall bracken, 3 low bracken, 4 log, 5 stump, 6 bough, 7 copper leaves
	// 8 broad fern, 9 low fern, 10 ivy bed, 11 shrub, 12 tall shrub, 13 long log, 14 short log,
	// 15 path roots, 16 pale caps, 17 two roots, 18 fine roots, 19 stones, 20 pebbles,
	// 21 moss cushion, 22 leaf drift, 23 few leaves, 24 creeper, 25 fallen sticks
	auto Low=[&](int32 Kind,FVector P,double Sink,double Small,double Large,double Yaw=-1.)
	{
		const FVector Up=FVector(P.Z-Elevation(P.X+100.,P.Y),P.Z-Elevation(P.X,P.Y+100.),100.).GetSafeNormal();
		const double Size=Random.FRandRange(float(Small),float(Large));
		const double Turn=Yaw<0. ? Random.FRandRange(0.f,360.f) : Yaw;
		Brush[Kind].Emplace(FQuat::FindBetweenNormals(FVector::UpVector,Up)*FRotator(0.,Turn,0.).Quaternion(),
			P-FVector(0.,0.,Sink),FVector(Size));
	};
	// Roots and stones lie stiff, so they only fit where the ground is even.
	auto Even=[&](const FVector& P)
	{
		constexpr double Arm=140.;
		const double East=Elevation(P.X+Arm,P.Y),West=Elevation(P.X-Arm,P.Y),South=Elevation(P.X,P.Y+Arm),North=Elevation(P.X,P.Y-Arm);
		return FMath::Abs(East+West-2.*P.Z)<12. && FMath::Abs(South+North-2.*P.Z)<12.;
	};
	Each(520.,[&](const FVector& P,double Deep,double Chance)
	{
		const double Path=DBDeepwood::TrailGap(P.X,P.Y);
		if(Path<195. || !Soil(P,-430.) || !Stems.Room(P,20.,15.)) return;
		const double Lair=DBDeepwood::LairGap(P.X,P.Y);
		const float Pick=Random.FRand();
		// Ferns gather in drifts and thin out where the least light falls.
		const double Drift=.5+.5*FMath::PerlinNoise2D(FVector2D(P.X*.0011,P.Y*.0011));
		if(Chance<.44+.50*Drift-.10*Deep)
		{
			const int32 Count=Drift>.55 ? 4 : 3;
			for(int32 K=0;K<Count;++K)
			{
				const FVector F=Land(P.X+Random.FRandRange(-190.f,190.f),P.Y+Random.FRandRange(-190.f,190.f));
				if(DBDeepwood::TrailGap(F.X,F.Y)>185.) Low(K ? 3 : 2,F,3.,1.15,2.15);
			}
		}
		else if(Pick<.17f && Path>330. && Lair>650.) Low(0,P,5.,.95,1.75);
		else if(Pick<.56f) { if(Dressed) Low(22,P,-1.,.8,1.5); else Low(7,P,-2.,1.2,2.8); }
		else if(Pick<.70f && Path>300.) Low(6,P,1.,1.1,1.9);
	});
	Each(1900.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Chance>.42+.30*Deep || !Soil(P,150.) || Steep(P)) return;
		if(DBDeepwood::TrailGap(P.X,P.Y)<760. || DBDeepwood::LairGap(P.X,P.Y)<900. || !Stems.Room(P,150.,60.)) return;
		const bool Log=Random.FRand()<.7f;
		const double Yaw=Random.FRandRange(0.f,360.f);
		Low(Log ? 4 : 5,P,Log ? 12. : 38.,Log ? 1.05 : .55,Log ? 1.55 : .85,Yaw);
		const double Size=Brush[Log ? 4 : 5].Last().GetScale3D().X;
		if(!Log) AddTree(P,float(95.*Size),float(140.*Size));
		else for(int32 K=0;K<5;++K)
		{
			// Short overlapping circles follow the fallen trunk.
			const FVector Q=P+FRotator(0.,Yaw,0.).Vector()*(Size*(60.+K*118.));
			AddTree(Q,float(58.*Size),float(95.*Size));
		}
	});
	if(Ancients)
	{
		// Fern, ivy and roots gather round the feet of the great trees.
		for(int32 Kind=0;Kind<Kinds;++Kind) if(Timbers[Kind].Role==ERole::Giant || Timbers[Kind].Role==ERole::Titan || Timbers[Kind].Role==ERole::Haunted)
			for(const FTransform& Tree:Trees[Kind])
		{
			const FVector P=Tree.GetLocation();
			const double Stem=Timbers[Kind].Trunk*Tree.GetScale3D().X*Timbers[Kind].Foot;
			auto Around=[&](double Near,double Far,double Clear,auto Put)
			{
				const double Turn=Random.FRandRange(0.f,2.f*PI),Out=Stem+Random.FRandRange(float(Near),float(Far));
				const FVector Q=Land(P.X+FMath::Cos(Turn)*Out,P.Y+FMath::Sin(Turn)*Out);
				if(DBDeepwood::TrailGap(Q.X,Q.Y)>Clear && Soil(Q,-430.)) Put(Q);
			};
			for(int32 K=0;K<7;++K) Around(20.,330.,190.,[&](const FVector& Q){ Low(K%3 ? 8 : 9,Q,-4.,1.05,1.75); });
			for(int32 K=0;K<3;++K) Around(60.,420.,170.,[&](const FVector& Q){ Low(10,Q,Dressed ? 1. : -37.,.85,1.35); });
			for(int32 K=0;K<2;++K) Around(120.,380.,0.,[&](const FVector& Q)
			{
				constexpr int32 Roots[]={15,17,19,20};
				const int32 Pick=Random.RandRange(0,3);
				if(Dressed) { if(Even(Q)) Low(Roots[Pick],Q,0.,.8,1.3); }
				else Low(15,Q,1.,.9,1.45);
			});
			if(Dressed) for(int32 K=0;K<5;++K) Around(-10.,260.,95.,[&](const FVector& Q){ Low(21,Q,1.,.8,1.9); });
			if(Random.FRand()<.6f) Around(90.,420.,330.,[&](const FVector& Q){ Low(Random.FRand()<.5f ? 11 : 12,Q,4.,.8,1.25); });
			if(DBDeepwood::Depth(P)>.6 && Random.FRand()<.12f) Around(5.,90.,150.,[&](const FVector& Q){ Low(16,Q,1.,.5,.9); });
		}
		// Closer cover beside the trail, where the walker sees the ground.
		Each(400.,[&](const FVector& P,double Deep,double Chance)
		{
			const double Path=DBDeepwood::TrailGap(P.X,P.Y);
			if(Path>2300. || Deep<.06 || !Soil(P,-430.) || DBDeepwood::LairGap(P.X,P.Y)<500.) return;
			if(Path<170.)
			{
				// Roots cross the trail. They are too low to trip the walker.
				if(Chance<.34 && !Dressed) Low(15,P,7.,.75,1.1);
				return;
			}
			if(!Stems.Room(P,20.,25.)) return;
			if(Chance<.40) for(int32 K=0;K<2;++K)
			{
				const FVector Q=Land(P.X+Random.FRandRange(-150.f,150.f),P.Y+Random.FRandRange(-150.f,150.f));
				if(DBDeepwood::TrailGap(Q.X,Q.Y)>200.) Low(K ? 9 : 8,Q,-4.,.9,1.6);
			}
			else if(Chance<.56) Low(10,P,Dressed ? 1. : -37.,.9,1.4);
			else if(Chance<.63 && Path>360.) Low(11,P,4.,.7,1.1);
			else if(Chance<.72) { if(!Dressed || Even(P)) Low(Dressed && Chance>.675 ? 19 : 15,P,Dressed ? 0. : 2.,.8,1.3); }
		});
		Each(1500.,[&](const FVector& P,double Deep,double Chance)
		{
			if(Chance>.40 || Deep<.12 || !Soil(P,150.) || Steep(P) || DBDeepwood::TrailGap(P.X,P.Y)<720.) return;
			if(DBDeepwood::LairGap(P.X,P.Y)<1000. || !Stems.Room(P,330.,60.)) return;
			const bool Long=Random.FRand()<.55f;
			const double Yaw=Random.FRandRange(0.f,360.f);
			Low(Long ? 13 : 14,P,9.,.9,1.3,Yaw);
			const double Size=Brush[Long ? 13 : 14].Last().GetScale3D().X;
			for(int32 K=-3;K<=3;++K)
				AddTree(P+FRotator(0.,Yaw,0.).Vector()*(Size*K*(Long ? 140. : 95.)),float((Long ? 62. : 44.)*Size),float((Long ? 125. : 85.)*Size));
		});
	}
	// Mossy boulders, half sunk. Never in a lair or on the path.
	if(auto* Stone=DBAssets::Mesh(TEXT("boulder_01"))) Each(1450.,[&](const FVector& P,double Deep,double Chance)
	{
		if(Chance>.42 || Deep<.08 || !Soil(P,150.) || DBDeepwood::LairGap(P.X,P.Y)<1050.) return;
		const double Radius=Random.FRandRange(55.f,215.f);
		if(DBDeepwood::TrailGap(P.X,P.Y)<Radius+250. || !Stems.Room(P,Radius,40.)) return;
		const auto Shape=Stone->GetBounds();
		const double Size=Radius/FMath::Max(Shape.BoxExtent.X,Shape.BoxExtent.Y);
		const FRotator Pose(Random.FRandRange(-14.f,14.f),Random.FRandRange(0.f,360.f),Random.FRandRange(-14.f,14.f));
		Boulders[0].Emplace(Pose,P-Pose.RotateVector(Shape.Origin*Size)+FVector(0.,0.,Shape.BoxExtent.Z*Size*.45),FVector(Size,Size,Size*Random.FRandRange(.8f,1.15f)));
		AddTree(P,float(Radius*.86),float(Shape.BoxExtent.Z*Size*1.4));
		Stems.Add({P,Radius*.8,Radius,false});
	});
	// Climbers and pale bracket fungus belong to real trunks only.
	for(int32 Kind=0;Kind<Kinds;++Kind) if(Timbers[Kind].Role!=ERole::Young) for(const FTransform& Tree:Trees[Kind])
	{
		const FVector P=Tree.GetLocation();
		const double Deep=DBDeepwood::Depth(P);
		const double Stem=Timbers[Kind].Trunk*Tree.GetScale3D().X;
		const double Path=DBDeepwood::TrailGap(P.X,P.Y);
		if(Timbers[Kind].Broadleaf && !IsNew(Kind) && Random.FRand()<.24+.36*Deep) for(int32 K=0;K<2;++K)
		{
			const double Yaw=Random.FRandRange(0.f,360.f);
			const FVector Out=FRotator(0.,Yaw,0.).Vector();
			const FVector Q=P+Out*(Stem*1.34);
			Brush[1].Emplace(FRotator(0.,Yaw+Random.FRandRange(-40.f,40.f),0.),
				FVector(Q.X,Q.Y,P.Z+Random.FRandRange(-10.f,190.f)),FVector(Random.FRandRange(1.f,1.7f)));
		}
		if(Deep>.66 && Path<2100. && Timbers[Kind].Trunk<200. && Random.FRand()<.09f)
		{
			// Face the walker so the faint light reads from the trail.
			double Best=1.e12,Yaw=0.;
			for(int32 K=0;K<12;++K)
			{
				const FVector Out=FRotator(0.,K*30.,0.).Vector();
				const double D=DBDeepwood::TrailGap(P.X+Out.X*300.,P.Y+Out.Y*300.);
				if(D<Best) { Best=D; Yaw=K*30.; }
			}
			Yaw+=Random.FRandRange(-24.f,24.f);
			const FVector Q=P+FRotator(0.,Yaw,0.).Vector()*(Stem*(IsNew(Kind) ? .84 : .96));
			Fungus.Emplace(FRotator(0.,Yaw,0.),FVector(Q.X,Q.Y,P.Z+Random.FRandRange(30.f,120.f)),FVector(Random.FRandRange(.55f,.95f)));
		}
	}

	// Young firs, banks of moss, fern beds, and on the trunks dead mossy limbs and
	// fir boughs over the path, as in Sunbeams on the Mossy Trail. It draws from
	// its own numbers, so nothing planted before this moves.
	if(Dressed && ForestMesh(GROWN("fir0")) && ForestMesh(GROWN("bough0")))
	{
		FRandomStream Wild(41117);
		auto Bed=[&](int32 Piece,const FVector& Spot,double Sunk,double Scale,double Heading)
		{
			const FVector Lean=FVector(Spot.Z-Elevation(Spot.X+100.,Spot.Y),Spot.Z-Elevation(Spot.X,Spot.Y+100.),100.).GetSafeNormal();
			Brush[Piece].Emplace(FQuat::FindBetweenNormals(FVector::UpVector,Lean)*FRotator(0.,Heading,0.).Quaternion(),
				Spot-FVector(0.,0.,Sunk),FVector(Scale));
		};
		int32 Firs=0,Banks=0,Limbs=0;
		Each(820.,[&](const FVector& P,double Deep,double Chance)
		{
			const double Path=DBDeepwood::TrailGap(P.X,P.Y);
			if(Chance>(Path<2600. ? .36 : .17)*(1.-.5*FMath::SmoothStep(.70,.90,Deep)) || Deep<.06) return;
			if(Path<340. || !Soil(P,-100.) || Steep(P) || DBDeepwood::LairGap(P.X,P.Y)<1150.) return;
			const int32 Fir=Wild.FRand()<(Path<700. ? .12f : .38f) ? FirstFir+1 : FirstFir;
			const double Tall=Wild.FRandRange(.55f,1.22f),Broad=Tall*Wild.FRandRange(.90f,1.18f),Foot=Timbers[Fir].Trunk*Broad;
			if(Path<Timbers[Fir].Crown*Broad+150. || !Stems.Room(P,Foot,90.)) return;
			Trees[Fir].Emplace(FRotator(Wild.FRandRange(-3.f,3.f),Wild.FRandRange(0.f,360.f),Wild.FRandRange(-3.f,3.f)),P-FVector(0.,0.,6.),FVector(Broad,Broad,Tall));
			AddTree(P,float(Foot*1.4),float(260.*Tall));
			Stems.Add({P,Foot,Timbers[Fir].Crown*Broad,false});
			++Firs;
		});
		// Moss lies thick round the feet of the trees and ferns stand between it.
		for(int32 Kind=FirstAncient;Kind<FirstFir;++Kind) for(const FTransform& Tree:Trees[Kind])
		{
			const FVector P=Tree.GetLocation();
			const double Path=DBDeepwood::TrailGap(P.X,P.Y),Deep=DBDeepwood::Depth(P);
			if(Path>4200. || Deep<.05 || Tree.GetUnitAxis(EAxis::Z).Z<.9) continue;
			const double Stem=Timbers[Kind].Trunk*Tree.GetScale3D().X;
			const bool Slender=Timbers[Kind].Role==ERole::Canopy,Huge=Timbers[Kind].Role==ERole::Titan;
			for(int32 K=0;K<(Slender ? 4 : 8);++K)
			{
				const double Angle=FMath::DegreesToRadians(Wild.FRandRange(0.f,360.f)),Out=Stem*(Slender ? 1.5 : 1.3)+Wild.FRandRange(20.f,Slender ? 190.f : 330.f);
				const FVector Q=Land(P.X+FMath::Cos(Angle)*Out,P.Y+FMath::Sin(Angle)*Out);
				const double Scale=Wild.FRandRange(.65f,1.6f);
				const bool Fern=K%4==3;
				if(DBDeepwood::TrailGap(Q.X,Q.Y)<130.+100.*Scale || !Soil(Q,-430.)) continue;
				Bed(Fern ? 28 : K%2 ? 27 : 26,Q,Fern ? 3. : 2.,Fern ? Scale*.75 : Scale,Wild.FRandRange(0.f,360.f));
				++Banks;
			}
			if(Path>3000. || !(Slender || Huge)) continue;
			// Limbs start inside the trunk, so the joint never shows.
			auto Hang=[&](int32 Piece,double Height,double Scale)
			{
				const double Heading=Wild.FRandRange(0.f,360.f);
				const FVector Side=FRotator(0.,Heading,0.).Vector();
				Brush[Piece].Emplace(FRotator(Wild.FRandRange(-9.f,7.f),Heading,Wild.FRandRange(-14.f,14.f)),
					Tree.TransformPosition(FVector(0.,0.,Height/Tree.GetScale3D().Z))+Side*(Stem*(Huge ? .72 : .58)),FVector(Scale));
				++Limbs;
			};
			for(int32 K=0;K<(Huge ? 7 : 3);++K) Hang(29,Wild.FRandRange(260.f,Huge ? 1500.f : 1000.f),Wild.FRandRange(.75f,1.3f)*(Huge ? 1.8 : 1.));
			for(int32 K=0;K<(Huge ? 5 : 2);++K) if(Wild.FRand()<.75f) Hang(30,Wild.FRandRange(560.f,Huge ? 1900.f : 1250.f),Wild.FRandRange(.85f,1.35f)*(Huge ? 1.6 : 1.));
		}
		// Great crooked limbs reach from the nearest trunks over the path and close above it.
		int32 Arched=0;
		for(int32 Kind=FirstAncient;Kind<FirstHaunted;++Kind) for(const FTransform& Tree:Trees[Kind])
		{
			const FVector P=Tree.GetLocation();
			const double Path=DBDeepwood::TrailGap(P.X,P.Y),Stem=Timbers[Kind].Trunk*Tree.GetScale3D().X;
			if(Path>1250.+Stem || DBDeepwood::Depth(P)<.05 || Tree.GetUnitAxis(EAxis::Z).Z<.9) continue;
			// The way to the path is where the distance to it falls fastest.
			const FVector2D Fall(DBDeepwood::TrailGap(P.X-120.,P.Y)-DBDeepwood::TrailGap(P.X+120.,P.Y),DBDeepwood::TrailGap(P.X,P.Y-120.)-DBDeepwood::TrailGap(P.X,P.Y+120.));
			if(Fall.SizeSquared()<1.) continue;
			const double Inward=FMath::RadiansToDegrees(FMath::Atan2(Fall.Y,Fall.X));
			const int32 Count=Timbers[Kind].Role==ERole::Canopy ? 2 : 3;
			for(int32 K=0;K<Count;++K)
			{
				const double Heading=Inward+(K-(Count-1)*.5)*44.+Wild.FRandRange(-18.f,18.f);
				const double Scale=FMath::Clamp((Path-Stem*.6+Wild.FRandRange(100.f,420.f))/700.,.75,1.7);
				// The moss below the limb stays above head height.
				const double Height=Wild.FRandRange(560.f,980.f)+190.*(Scale-.75);
				const FVector Side=FRotator(0.,Heading,0.).Vector();
				Brush[Wild.FRand()<.5f ? 31 : 32].Emplace(FRotator(Wild.FRandRange(0.f,9.f),Heading,Wild.FRandRange(-20.f,20.f)),
					Tree.TransformPosition(FVector(0.,0.,Height/Tree.GetScale3D().Z))+Side*(Stem*.60),FVector(Scale));
				++Arched;
			}
		}
		UE_LOG(LogTemp,Display,TEXT("Deepwood arches=%d"),Arched);
		// Both sides of the trail, thickest at its edge.
		double Gone=0.,LogAt=2600.;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			const double Length=(B-A).Size();
			for(;Gone<Length;Gone+=46.)
			{
				for(int32 Flank:{-1,1})
				{
					const float Roll=Wild.FRand(),Far=Wild.FRand();
					const FVector2D At=A+Way*(Gone+Wild.FRandRange(-60.f,60.f))+Left*(Flank*(190.+1500.*Far*Far));
					const FVector P=Land(At.X,At.Y);
					const double Path=DBDeepwood::TrailGap(P.X,P.Y),Scale=Wild.FRandRange(.6f,1.5f),Heading=Wild.FRandRange(0.f,360.f);
					if(DBDeepwood::Depth(P)<.05 || !Soil(P,-430.) || Steep(P) || DBDeepwood::LairGap(P.X,P.Y)<520. || !Stems.Room(P,20.,10.)) continue;
					if(Roll<.52f) { if(Path>95.+95.*Scale) { Bed(Roll<.24f ? 26 : 27,P,2.,Scale,Heading); ++Banks; } }
					else if(Roll<.80f && Path>130.+110.*Scale) { Bed(28,P,3.,Scale*.85,Heading); ++Banks; }
				}
				LogAt-=46.;
				if(LogAt>0.) continue;
				LogAt=Wild.FRandRange(3800.f,7200.f);
				// A mossy log beside the path, lying roughly along it.
				const int32 Flank=Wild.FRand()<.5f ? -1 : 1;
				const FVector2D At=A+Way*Gone+Left*(Flank*Wild.FRandRange(430.f,640.f));
				const FVector P=Land(At.X,At.Y);
				const double Scale=Wild.FRandRange(.85f,1.15f),Heading=FMath::RadiansToDegrees(FMath::Atan2(Way.Y,Way.X))+Wild.FRandRange(-14.f,14.f);
				if(DBDeepwood::Depth(P)<.08 || !Soil(P,0.) || Steep(P) || DBDeepwood::LairGap(P.X,P.Y)<1100.) continue;
				const FVector Along=FRotator(0.,Heading,0.).Vector();
				bool Clear=true;
				for(int32 K=-2;K<=2;++K) Clear=Clear && Stems.Room(P+Along*(K*190.*Scale),70.,10.) && DBDeepwood::TrailGap(P.X+Along.X*K*220.,P.Y+Along.Y*K*220.)>260.;
				if(!Clear) continue;
				Bed(13,P,9.,Scale,Heading);
				for(int32 K=-3;K<=3;++K) AddTree(P+Along*(Scale*K*140.),float(62.*Scale),float(125.*Scale));
			}
			Gone-=Length;
		}
		UE_LOG(LogTemp,Display,TEXT("Deepwood firs=%d banks=%d limbs=%d"),Firs,Banks,Limbs);
	}

	// The path itself: leaves blown into drifts, roots that cross it, moss and
	// creepers closing in from both sides. Nothing here is high enough to trip
	// on or has collision. It draws from its own numbers.
	if(Dressed)
	{
		FRandomStream Fall(90210);
		auto Lay=[&](int32 Kind,const FVector& P,double Sink,float Small,float Large,double Yaw)
		{
			const FVector Up=FVector(P.Z-Elevation(P.X+100.,P.Y),P.Z-Elevation(P.X,P.Y+100.),100.).GetSafeNormal();
			Brush[Kind].Emplace(FQuat::FindBetweenNormals(FVector::UpVector,Up)*FRotator(0.,Yaw,0.).Quaternion(),
				P-FVector(0.,0.,Sink),FVector(Fall.FRandRange(Small,Large)));
		};
		double Next=0.;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			const double Length=(B-A).Size();
			for(;Next<Length;Next+=48.) for(int32 K=0;K<5;++K)
			{
				const FVector2D At=A+Way*(Next+Fall.FRandRange(-40.f,40.f))+Left*Fall.FRandRange(-360.f,360.f);
				const float Pick=Fall.FRand(),Yaw=Fall.FRandRange(0.f,360.f);
				const FVector P=Land(At.X,At.Y);
				const double Path=DBDeepwood::TrailGap(P.X,P.Y);
				if(DBDeepwood::Depth(P)<.05 || !Soil(P,-430.) || !Stems.Room(P,10.,0.)) continue;
				// Leaves gather in drifts and leave worn soil between them.
				const double Drift=FMath::PerlinNoise2D(FVector2D(P.X*.0043+11.,P.Y*.0043));
				if(Pick<.30f) { if(Drift>-.05) Lay(Fall.FRand()<.4f ? 22 : 23,P,-1.,.55f,1.05f,Yaw); }
				else if(Pick<.62f) { if(Path>70.+90.*Drift) Lay(21,P,1.,.5f,1.5f,Yaw); }
				else if(Pick<.80f) { if(Path>125.) Lay(24,P,0.,.7f,1.35f,Yaw); }
				else if(Pick<.88f) { if(Path>160.) Lay(9,P,-1.,.45f,.85f,Yaw); }
				else if(Pick<.905f) Lay(25,P,0.,.7f,1.2f,Yaw);
				else if(Pick<.920f) Lay(19,P,2.,.6f,1.1f,Yaw);
				else if(Pick<.950f) Lay(20,P,.5,.7f,1.4f,Yaw);
				else if(!Even(P)) continue;
				else if(Pick<.968f) Lay(18,P,0.,.8f,1.3f,Yaw);
				else
				{
					// Most roots cross the way at a slant, as they do from trees on both sides.
					const float Cross=float(FMath::RadiansToDegrees(FMath::Atan2(Left.Y,Left.X)))+Fall.FRandRange(-48.f,48.f)+(Yaw<180.f ? 180.f : 0.f);
					Lay(Pick<.985f ? 15 : 17,P,0.,.75f,1.2f,Cross);
				}
			}
			Next-=Length;
		}
	}

	int32 Added=0;
	auto Batch=[&](const FString& Name,const TArray<FTransform>& Poses,int32 Fade,int32 End,UStaticMesh* Given=nullptr)
	{
		UStaticMesh* Mesh=Poses.IsEmpty() ? nullptr : Given ? Given : ForestMesh(Name);
		if(!Mesh) return static_cast<UHierarchicalInstancedStaticMeshComponent*>(nullptr);
		auto* Layer=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Layer->SetupAttachment(RootComponent);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->SetStaticMesh(Mesh);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetCastShadow(false);
		Layer->SetCullDistances(Fade,End);
		return Layer;
	};
	// Grip is the trunk radius of a tree. Its roots reach well past that, so the
	// material bends its foot to the slope measured there. Fallen trees stay stiff.
	auto Finish=[&](const FString& Key,UHierarchicalInstancedStaticMeshComponent* Layer,const TArray<FTransform>& Poses,double Grip=0.)
	{
		if(!Layer) return;
		Batches.Add(TEXT("Deepwood_")+Key,Layer);
		// Value 0 tells the giant bark how wet this tree stands, 1 to 4 the ground under it.
		Layer->NumCustomDataFloats=5;
		Layer->RegisterComponent();
		Layer->AddInstances(Poses,false,true);
		for(int32 I=0;I<Poses.Num();++I)
		{
			const FVector P=Poses[I].GetLocation();
			const double Bed=Elevation(P.X,P.Y);
			double TiltX=0.,TiltY=0.,Settled=0.;
			if(Grip>0. && Poses[I].GetUnitAxis(EAxis::Z).Z>.9)
			{
				const double Span=FMath::Clamp(Grip*Poses[I].GetScale3D().X*2.,150.,900.);
				const double East=Elevation(P.X+Span,P.Y),West=Elevation(P.X-Span,P.Y),South=Elevation(P.X,P.Y+Span),North=Elevation(P.X,P.Y-Span);
				TiltX=FMath::Clamp((East-West)/(2.*Span),-.6,.6);
				TiltY=FMath::Clamp((South-North)/(2.*Span),-.6,.6);
				// On a rise the roots fall away on every side.
				Settled=FMath::Clamp((East+West+South+North)*.25-Bed,-60.,0.);
			}
			Layer->SetCustomDataValue(I,1,float(TiltX),false);
			Layer->SetCustomDataValue(I,2,float(TiltY),false);
			Layer->SetCustomDataValue(I,3,float(TiltX*P.X+TiltY*P.Y-Settled),false);
			Layer->SetCustomDataValue(I,4,float(Bed),false);
			Layer->SetCustomDataValue(I,0,float(FMath::SmoothStep(.30,.85,DBDeepwood::Depth(P))),I==Poses.Num()-1);
		}
		Added+=Poses.Num();
	};
	for(int32 Kind=0;Kind<Kinds;++Kind)
	{
		const auto& Type=Timbers[Kind];
		const FString Name=Type.Mesh,Key=FString::Printf(TEXT("%s_%d"),*FPaths::GetCleanFilename(Name),Kind);
		const bool Small=Type.Role==ERole::Young;
		const bool Tower=Type.Role==ERole::Titan;
		// The new trees have a fourth, very light level for the view from outside.
		const bool Wide=Dressed && bCinematicSky && IsNew(Kind);
		const int32 End=Small ? 7000 : Tower ? (Dressed ? 420000 : 90000) : Wide ? 110000 : 19000;
		auto* Near=Batch(Name,Trees[Kind],Small ? 5200 : Tower ? (Dressed ? 380000 : 80000) : Wide ? 95000 : 15500,End);
		if(Type.Far && Near)
		{
			// Separate distance meshes take over with a short dithered overlap.
			Near->SetCullDistances(int32(FarFrom),int32(FarFrom)+900);
			auto* Far=Batch(Type.Far,Trees[Kind],15500,End);
			if(Far)
			{
				Far->MinDrawDistance=float(FarFrom);
				Finish(Key+TEXT("_Far"),Far,Trees[Kind],Type.Trunk);
			}
		}
		Finish(Key,Near,Trees[Kind],Type.Trunk);
		if(Type.Moss) Finish(Key+TEXT("_Moss"),Batch(Type.Moss,Trees[Kind],4300,5600),Trees[Kind]);
		if(Small || Trees[Kind].IsEmpty()) continue;
		// Real shadows come from the few nearest trees, drawn with the most
		// reduced crown and never submitted to the main view.
		auto* Shade=Batch(Type.Far ? Type.Far : Type.Mesh,Trees[Kind],bCinematicSky ? 8000 : 4200,bCinematicSky ? 9500 : 5200);
		if(!Shade) continue;
		if(!Type.Far) Shade->SetForcedLodModel(3);
		Shade->SetHiddenInGame(true);
		Shade->SetCastShadow(true);
		Shade->bCastHiddenShadow=true;
		Finish(Key+TEXT("_Shade"),Shade,Trees[Kind],Type.Trunk);
	}
	const TCHAR* Names[]={TEXT("HazelBrake"),TEXT("TrailingIvy"),TEXT("Bracken15"),TEXT("Bracken9"),
		TEXT("NurseLog"),TEXT("SplitStump"),TEXT("ShedBough"),TEXT("CopperLitter"),
		ANCIENT("fernbig0"),ANCIENT("fernbig1"),ANCIENT("ivybed"),ANCIENT("shrub0"),ANCIENT("shrub1"),
		ANCIENT("log0"),ANCIENT("log1"),GROWN("rootweb0"),ANCIENT("glowcaps"),GROWN("rootweb1"),GROWN("rootweb2"),
		GROWN("stones0"),GROWN("stones1"),ANCIENT("mosstuft0"),GROWN("leaffall0"),GROWN("leaffall1"),ANCIENT("creeper0"),ANCIENT("debris0"),
		GROWN("mossbank0"),GROWN("mossbank1"),GROWN("fernbank0"),GROWN("snag0"),GROWN("bough0"),GROWN("arch0"),GROWN("arch1")};
	constexpr int32 Ranges[]={5200,4600,4300,3600,7600,7600,3800,2900,4600,3600,3600,5600,6400,7600,6400,3400,3800,
		3400,2600,3200,3200,2000,3400,2800,2600,2400,
		5600,4200,6400,8000,13000,12000,12000};
	static_assert(UE_ARRAY_COUNT(Names)==Plants && UE_ARRAY_COUNT(Ranges)==Plants);
	constexpr int32 Solid[]={0,4,5,6,8,9,11,12,13,14,15,17,19,26,28,29,30,31,32};
	for(int32 K=0;K<Plants;++K)
	{
		auto* Layer=Batch(Names[K],Brush[K],Ranges[K]*3/4,Ranges[K]);
		if(Layer && bCinematicSky && WoodSmall.GetValueOnGameThread()>0) for(int32 Which:Solid) if(Which==K) Layer->SetCastShadow(true);
		Finish(FPaths::GetCleanFilename(Names[K]),Layer,Brush[K]);
	}
	Finish(TEXT("Shelves"),Batch(TEXT("Shelves"),Fungus,4200,5200),Fungus);

	if(auto* Stone=Boulders[0].IsEmpty() ? nullptr : DBAssets::Mesh(TEXT("boulder_01")))
	{
		auto* Layer=Batch(TEXT("boulder_01"),Boulders[0],9000,11500,Stone);
		if(bCinematicSky) Layer->SetCastShadow(true);
		if(auto* Mossed=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantStone"))) Layer->SetMaterial(0,Mossed);
		Finish(TEXT("Boulders"),Layer,Boulders[0]);
	}

	// Leaf litter follows the two metre height raster exactly, so it cannot
	// drift off the landscape. Vertex red is the painted shade under crowns.
	auto* Litter=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantFloor"));
	if(!Litter) Litter=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/M_DeepFloor"));
	int32 FloorTriangles=0;
	constexpr int32 Patch=24;
	constexpr double Metre2=200.,Span=Patch*Metre2;
	TSet<FIntPoint> Laid;
	if(Litter) for(const auto& Heart:DBDeepwood::Hearts)
	for(int32 TY=FMath::FloorToInt((Heart.Y-Heart.Rim-1800.)/Span);TY<=FMath::FloorToInt((Heart.Y+Heart.Rim+1800.)/Span);++TY)
	for(int32 TX=FMath::FloorToInt((Heart.X-Heart.Rim-1800.)/Span);TX<=FMath::FloorToInt((Heart.X+Heart.Rim+1800.)/Span);++TX)
	{
		bool Known=false;
		Laid.Add(FIntPoint(TX,TY),&Known);
		if(Known) continue;
		const FVector Origin=Land((TX+.5)*Span,(TY+.5)*Span);
		if(DBDeepwood::Depth(Origin)<=0. && DBDeepwood::Depth(Origin.X-Span*.5,Origin.Y-Span*.5)<=0. &&
			DBDeepwood::Depth(Origin.X+Span*.5,Origin.Y+Span*.5)<=0. && DBDeepwood::TrailGap(Origin.X,Origin.Y)>Span) continue;
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FColor> Paint;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		for(int32 Y=0;Y<=Patch;++Y) for(int32 X=0;X<=Patch;++X)
		{
			const double PX=TX*Span+X*Metre2,PY=TY*Span+Y*Metre2;
			const FVector P=Land(PX,PY);
			const double Deep=DBDeepwood::Depth(PX,PY),Path=DBDeepwood::TrailGap(PX,PY);
			const double Broken=FMath::PerlinNoise2D(FVector2D(PX*.0013,PY*.0013));
			const double Fine=FMath::PerlinNoise2D(FVector2D(PX*.0051,PY*.0051));
			double Cover=0.,Contact=1.,Rooted=0.;
			Stems.Near(PX,PY,1900.,[&](const FStem& Stem,double D)
			{
				Cover+=.62*(1.-FMath::SmoothStep(Stem.Crown*.45,Stem.Crown*1.05,D));
				Rooted=FMath::Max(Rooted,1.-FMath::SmoothStep(Stem.Radius*1.2,Stem.Radius*2.6+260.,D));
				Contact*=1.-.50*(1.-FMath::SmoothStep(Stem.Radius*.8,Stem.Radius*2.1+90.,D));
			});
			const double Track=1.-FMath::SmoothStep(95.,245.,Path);
			const double Worn=Track*(.30+.70*FMath::SmoothStep(-.22,.26,Fine+.6*Broken));
			// Broken pools of light at the edge, almost none in the hearts.
			const double Dapple=FMath::SmoothStep(-.12,.42,Broken+.55*Fine)*(1.-.78*Deep);
			const double Shade=FMath::Clamp((1.-.36*FMath::Min(1.,Cover*.55)-.12*Deep+.34*Dapple)*Contact*(1.+.22*Track),.26,1.);
			const double Damp=FMath::Clamp(.80*Worn+.55*FMath::SmoothStep(.10,.55,-Broken)*Deep,0.,1.);
			const double Laying=FMath::Max(FMath::SmoothStep(.02,.30,Deep+.16*Broken),
				Track*(1.-FMath::SmoothStep(-1400.,-300.,Arrival.X-PX)));
			const double Road=1.-FMath::SmoothStep(8.,60.,double(RoadMask[Index(PX,PY)]));
			Points.Add(P-Origin+FVector(0.,0.,3.2-2.*Track));
			Normals.Add(FVector(Elevation(PX-100.,PY)-Elevation(PX+100.,PY),Elevation(PX,PY-100.)-Elevation(PX,PY+100.),200.).GetSafeNormal());
			Tangents.Emplace(FVector::ForwardVector,false);
			// Moss creeps out from the roots and lies in soft banks between them,
			// but never where feet keep the path bare.
			const double Mossy=FMath::Max(.95*Rooted,.90*FMath::SmoothStep(-.02,.34,FMath::PerlinNoise2D(FVector2D(PX*.0019-7.,PY*.0019))+.30*Fine));
			UV.Emplace(Mossy*(1.-.92*Worn)*FMath::SmoothStep(.04,.22,Deep),0.);
			const double Water=FMath::SmoothStep(.16,.42,FMath::PerlinNoise2D(FVector2D(PX*.0023+31.,PY*.0023))+.18*Fine)*
					FMath::SmoothStep(.12,.50,Deep)*FMath::Clamp(.35+Damp,0.,1.);
				Paint.Add(FColor(uint8(255.*Shade),uint8(255.*FMath::Max(Damp,Water)),uint8(255.*Water),uint8(255.*FMath::Clamp(Laying*Road,0.,1.))));
		}
		for(int32 Y=0;Y<Patch;++Y) for(int32 X=0;X<Patch;++X)
		{
			const int32 A=Y*(Patch+1)+X,B=A+1,C=A+Patch+1,D=C+1;
			if(FMath::Max(FMath::Max(Paint[A].A,Paint[B].A),FMath::Max(Paint[C].A,Paint[D].A))<50) continue;
			Faces.Append({A,D,B,A,C,D});
		}
		if(Faces.IsEmpty()) continue;
		auto* Floor=NewObject<UProceduralMeshComponent>(this);
		Floor->SetupAttachment(RootComponent);
		Floor->SetRelativeLocation(Origin);
		Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Floor->SetCanEverAffectNavigation(false);
		Floor->SetCastShadow(false);
		Floor->SetCullDistance(15000.f);
		Floor->CreateMeshSection(0,Points,Faces,Normals,UV,Paint,Tangents,false);
		Floor->SetMaterial(0,Litter);
		Floor->RegisterComponent();
		FloorTriangles+=Faces.Num()/3;
	}

	// Pale beams lean along the day sun. Two crossed, feathered sheets each.
	if(auto* Beam=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight")))
	{
		const FVector Ray=FRotator(-31.,97.,0.).Vector();
		const FVector Anchor=Arrival;
		TArray<FVector> V;
		TArray<FColor> C;
		TArray<int32> F;
		FRandomStream Light(6607);
		int32 Beams=0;
		// Fourteen single beams a stretch, then sets of three to five that fall
		// together beside the trail, only outside the dark hearts.
		constexpr int32 Single=14,Sets=5,Together=5;
		double SetAt=0.,SetOff=0.;
		int32 SetSize=0;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I) for(int32 K=0;K<Single+Sets*Together;++K)
		{
			const bool Grouped=K>=Single;
			double T=0.,Off=0.;
			if(Grouped)
			{
				const int32 Of=(K-Single)%Together;
				if(Of==0)
				{
					SetAt=((K-Single)/Together+Light.FRandRange(.2f,.8f))/Sets;
					SetOff=Light.FRandRange(260.f,850.f)*(Light.FRand()<.5f ? -1. : 1.);
					SetSize=Light.RandRange(3,Together);
				}
				if(Of>=SetSize) continue;
				T=FMath::Clamp(SetAt+Light.FRandRange(-.045f,.045f),0.,1.);
				Off=SetOff+Light.FRandRange(-260.f,260.f);
			}
			else { T=Light.FRand(); Off=Light.FRandRange(500.f,1900.f)*(Light.FRand()<.5f ? -1. : 1.); }
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),At=A+(B-A)*T+FVector2D(-Way.Y,Way.X)*Off;
			const double Deep=DBDeepwood::Depth(At.X,At.Y);
			if(Deep<.10 || Deep>(Grouped ? .78 : .86) || !Soil(Land(At.X,At.Y),0.)) continue;
			const FVector Foot=Land(At.X,At.Y)-Anchor-FVector(0.,0.,20.);
			const FVector Head=Foot-Ray*Light.FRandRange(2500.f,3400.f);
			const double Wide=Light.FRandRange(150.f,380.f);
			const FVector Across=(Ray^FVector::UpVector).GetSafeNormal(),Tall=(Across^Ray).GetSafeNormal();
			const double Power=Grouped ? Light.FRandRange(1.f,1.9f)*(1.-FMath::SmoothStep(.70,.78,Deep)) : (1.-.65*Deep)*Light.FRandRange(.6f,1.f);
			for(const FVector& Side:{(Across+Tall*.35).GetSafeNormal(),(Tall-Across*.35).GetSafeNormal()})
			{
				const int32 Start=V.Num();
				constexpr double Lengths[]={0.,.16,.62,1.};
				constexpr double Along[]={.0,.62,1.,.0};
				for(int32 L=0;L<4;++L) for(int32 S=-2;S<=2;++S)
				{
					V.Add(FMath::Lerp(Foot,Head,Lengths[L])+Side*(S*.5*Wide*(1.-.35*Lengths[L])));
					const double Soft=S==0 ? 1. : FMath::Abs(S)==1 ? .52 : 0.;
					C.Add(FColor(15,13,8,uint8(FMath::RoundToInt(42.*Soft*Along[L]*Power))));
				}
				for(int32 L=0;L<3;++L) for(int32 S=0;S<4;++S)
				{
					const int32 J=Start+L*5+S;
					F.Append({J,J+5,J+1,J+1,J+5,J+6});
				}
			}
			++Beams;
		}
		if(!V.IsEmpty())
		{
			SunShafts=NewObject<UProceduralMeshComponent>(this);
			SunShafts->SetupAttachment(RootComponent);
			SunShafts->SetRelativeLocation(Anchor);
			SunShafts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SunShafts->SetCanEverAffectNavigation(false);
			SunShafts->SetCastShadow(false);
			SunShafts->CreateMeshSection(0,V,F,{},TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
			SunShafts->SetMaterial(0,Beam);
			SunShafts->RegisterComponent();
		}
		UE_LOG(LogTemp,Display,TEXT("Deepwood shafts=%d"),Beams);
	}
	// Broad soft sunbeams reach the trail through gaps in the roof, by day only.
	if(Ancients)
	{
		const FQuat Slant=FQuat::FindBetweenNormals(FVector::UpVector,-FRotator(-42.,97.,0.).Vector());
		FRandomStream Light(9151);
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I) for(int32 K=0;K<4;++K)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal();
			const FVector2D At=A+(B-A)*((K+Light.FRand())/4.)+FVector2D(-Way.Y,Way.X)*Light.FRandRange(-750.f,750.f);
			const double Deep=DBDeepwood::Depth(At.X,At.Y);
			const float Turn=Light.FRandRange(0.f,360.f),Size=Light.FRandRange(.85f,1.25f);
			if(Deep<.12 || Deep>.92 || !Soil(Land(At.X,At.Y),0.)) continue;
			Sunbeams.Emplace(Slant*FRotator(0.,Turn,0.).Quaternion(),Land(At.X,At.Y)-FVector(0.,0.,40.),FVector(Size));
		}
		Finish(TEXT("Beams"),Batch(ANCIENT("shaft0"),Sunbeams,7000,9000),Sunbeams);
	}
	// Low mist lies in the hollows either side of the trail, day and night.
	if(auto* Vapour=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantMist")))
	{
		TArray<FVector> V;
		TArray<FColor> C;
		TArray<int32> F;
		FRandomStream Drift(1187);
		constexpr int32 Columns=11,Rows=5;
		constexpr double Rise[]={-.20,.05,.42,.80,1.45},Body[]={0.,.06,.92,.46,0.};
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I) for(int32 K=0;K<26;++K)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Side(-Way.Y,Way.X);
			const double Off=FMath::Lerp(60.f,2100.f,FMath::Square(Drift.FRand()))*(Drift.FRand()<.5f ? -1. : 1.);
			const FVector2D Mid=A+(B-A)*((K+Drift.FRand())/26.)+Side*Off;
			const double Wide=Drift.FRandRange(380.f,1150.f),High=Drift.FRandRange(60.f,125.f),Skew=Drift.FRandRange(-.5f,.5f);
			const double Weight=FMath::SmoothStep(.28,.85,DBDeepwood::Depth(Mid.X,Mid.Y))*Drift.FRandRange(.6f,1.f);
			if(Weight<.05) continue;
			const int32 Start=V.Num();
			for(int32 X=0;X<Columns;++X)
			{
				const double U=2.*X/(Columns-1)-1.,Swell=FMath::Sin(U*5.1+K*1.7+I);
				const FVector2D P=Mid+Side*(U*Wide)+Way*(Skew*U*Wide+Swell*70.);
				const double Z=Elevation(P.X,P.Y);
				for(int32 Y=0;Y<Rows;++Y)
				{
					V.Add(FVector(P.X,P.Y,Z+High*Rise[Y]*(1.+.24*Swell))-Arrival);
					C.Add(FColor(5,8,9,uint8(FMath::RoundToInt(235.*Body[Y]*Weight*FMath::Square(1.-U*U)))));
				}
			}
			for(int32 X=0;X<Columns-1;++X) for(int32 Y=0;Y<Rows-1;++Y)
			{
				const int32 J=Start+X*Rows+Y;
				F.Append({J,J+1,J+Rows,J+Rows,J+1,J+Rows+1});
			}
		}
		if(!V.IsEmpty())
		{
			auto* Mist=NewObject<UProceduralMeshComponent>(this);
			Mist->SetupAttachment(RootComponent);
			Mist->SetRelativeLocation(Arrival);
			Mist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mist->SetCanEverAffectNavigation(false);
			Mist->SetCastShadow(false);
			Mist->CreateMeshSection(0,V,F,{},TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
			ForestMist=UMaterialInstanceDynamic::Create(Vapour,this);
			Mist->SetMaterial(0,ForestMist);
			Mist->RegisterComponent();
		}
	}
	// By night the moon finds a few gaps in the roof. Each sends one hard shaft
	// down, so the forest is black but for small cold pools: on the trail, on a
	// face in the bark, and behind whatever lives in a lair.
	FRandomStream Gap(733);
	TArray<FVector> GapV,ShaftV;
	TArray<FColor> GapC,ShaftC;
	TArray<int32> GapF,ShaftF;
	TArray<FVector> Pools;
	auto Moonbeam=[&](const FVector& Aim,const FVector2D& From,double Slope,float Power)
	{
		Pools.Add(Aim);
		constexpr double Reach=2050.;
		const double Rise=FMath::DegreesToRadians(Slope);
		const FVector Up=FVector(From.X*FMath::Cos(Rise),From.Y*FMath::Cos(Rise),FMath::Sin(Rise)),Source=Aim+Up*Reach;
		auto* Moon=NewObject<USpotLightComponent>(this);
		Moon->SetupAttachment(RootComponent);
		Moon->SetRelativeLocation(Source);
		Moon->SetRelativeRotation((-Up).Rotation());
		Moon->SetIntensityUnits(ELightUnits::Candelas);
		Moon->SetIntensity(WoodGap.GetValueOnGameThread()*Power);
		Moon->SetLightColor(FLinearColor(.60f,.80f,.92f));
		Moon->SetAttenuationRadius(3600.f);
		Moon->SetInnerConeAngle(8.f);
		Moon->SetOuterConeAngle(17.f);
		Moon->SetSourceRadius(25.f);
		Moon->SetVolumetricScatteringIntensity(.35f);
		Moon->SetSpecularScale(.55f);
		Moon->SetCastShadows(false);
		Moon->MaxDrawDistance=7500.f;
		Moon->MaxDistanceFadeRange=1500.f;
		Moon->SetVisibility(false);
		Moon->RegisterComponent();
		MoonGaps.Add(Moon);
		MoonPower.Add(Power);
		// The lit air of the shaft: three soft sheets round its axis.
		const FVector Flat=FVector::CrossProduct(Up,FVector::UpVector).GetSafeNormal(),Tall=FVector::CrossProduct(Up,Flat);
		for(int32 Sheet=0;Sheet<3;++Sheet)
		{
			const double Turn=Sheet*PI/3.;
			const FVector Side=Flat*FMath::Cos(Turn)+Tall*FMath::Sin(Turn);
			const int32 Start=ShaftV.Num();
			constexpr double Along[]={-.10,.12,.45,.80,1.},Body[]={0.,.75,1.,.8,.25};
			for(int32 L=0;L<5;++L) for(int32 K=-3;K<=3;++K)
			{
				const double Wide=FMath::Lerp(400.,95.,FMath::Max(0.,Along[L]));
				ShaftV.Add(Aim+Up*(Reach*Along[L])+Side*(Wide*K/3.)-Arrival);
				ShaftC.Add(FColor(255,255,255,uint8(FMath::RoundToInt(150.*Body[L]*Power/FMath::Max(1.f,Power)*FMath::Square(1.-FMath::Square(K/3.))))));
			}
			for(int32 L=0;L<4;++L) for(int32 K=0;K<6;++K)
			{
				const int32 J=Start+L*7+K;
				ShaftF.Append({J,J+7,J+1,J+1,J+7,J+8});
			}
		}
		// The gap itself, a small torn patch of pale sky behind the leaves.
		const FVector Hole=Source+Up*120.;
		const int32 Start=GapV.Num();
		GapV.Add(Hole);
		GapC.Add(FColor(255,255,255,255));
		for(int32 K=0;K<18;++K) for(double Ring:{.45,1.})
		{
			const double Turn=K*PI/9.,Out=Ring*(190.+60.*FMath::Sin(Turn*3.+Aim.X));
			GapV.Add(Hole+Flat*(FMath::Cos(Turn)*Out)+Tall*(FMath::Sin(Turn)*Out));
			GapC.Add(FColor(255,255,255,Ring<.9 ? 150 : 0));
		}
		for(int32 K=0;K<18;++K)
		{
			const int32 In=Start+1+K*2,On=Start+1+(K+1)%18*2;
			GapF.Append({Start,In,On,In,In+1,On+1,In,On+1,On});
		}
	};
	for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
	{
		const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
		const FVector2D Way=(B-A).GetSafeNormal(),Side(-Way.Y,Way.X);
		for(double Next=700.;Next<(B-A).Size();Next+=Gap.FRandRange(4600.f,6400.f))
		{
			const FVector2D At=A+Way*Next+Side*(Gap.FRandRange(120.f,520.f)*(Gap.FRand()<.5f ? -1. : 1.));
			if(DBDeepwood::Depth(At.X,At.Y)<.22) continue;
			Moonbeam(Land(At.X,At.Y),(Way+Side*Gap.FRandRange(-.5f,.5f)).GetSafeNormal(),Gap.FRandRange(52.f,62.f),Gap.FRandRange(.75f,1.1f));
		}
	}
	// Every third face in the bark is caught from one side, half of it black.
	for(int32 I=1;I<Watchers.Num();I+=3)
	{
		const FVector2D In=Watchers[I].Value,Across(-In.Y,In.X);
		Moonbeam(Watchers[I].Key+FVector(In.X,In.Y,0.)*150.,(In*.35+Across*(I%2 ? 1. : -1.)).GetSafeNormal(),48.,.55f);
	}
	// A lair is lit from its far side, so its keeper is an outline first.
	for(const auto& Lair:DBDeepwood::Lairs)
	{
		FVector2D Out(1.,0.);
		double Best=1.e12;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I) for(int32 K=0;K<=12;++K)
		{
			const FVector2D On=FMath::Lerp(FVector2D(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),FVector2D(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]),K/12.);
			const FVector2D Off=FVector2D(Lair.X,Lair.Y)-On;
			if(Off.SizeSquared()<Best) { Best=Off.SizeSquared(); Out=Off.GetSafeNormal(); }
		}
		Moonbeam(Land(Lair.X,Lair.Y),Out,46.,1.25f);
	}
	// Through the broken roof of the spiders' cave onto their eggs.
	if(HasSpiderLair())
	{
		const FVector2D Heap=DBSpiderLair::Spot(48.6,2.4),Lean=DBSpiderLair::Spot(.33,.94)-FVector2D(DBSpiderLair::X,DBSpiderLair::Y);
		Moonbeam(Land(Heap.X,Heap.Y),Lean.GetSafeNormal(),66.,1.3f);
	}
	// Lanterns mark the first stretch of the trail. Whoever hung them went no
	// further: past the last one there is only the moon.
	{
		double Next=500.;
		int32 Hand=1;
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			for(;Next<(B-A).Size() && TrailLamps.Num()<8;Next+=Gap.FRandRange(1900.f,2500.f))
			{
				const FVector2D At=A+Way*Next+Left*(Hand*300.);
				const FVector P=Land(At.X,At.Y);
				if(DBDeepwood::Depth(P)>.62) { Next=1.e9; break; }
				if(!Stems.Room(P,30.,40.) || InLamplight(P)) continue;
				Waylamp(P,Toward(Left*-Hand),true);
				StreetLights.Last()->SetAttenuationRadius(905.f);     // a dimmer wick, see LanternPower
				TrailLamps.Add(StreetLights.Last());
				Hand=-Hand;
			}
			Next-=(B-A).Size();
			if(Next>1.e8) break;
		}
		// The last one hangs dead, and the one before it is failing.
		if(TrailLamps.Num()>3)
		{
			TrailLamps.Last()->ComponentTags.Add(TEXT("DBDead"));
			TrailLamps.Last(1)->ComponentTags.Add(TEXT("DBFailing"));
		}
	}
	// The dark is uneven. Black air stands between the trunks on one stretch,
	// where nothing at all can be made out, and on the next a far bank of moonlit
	// mist turns the trunks into cut-out shapes.
	if(auto* Air=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantMist")))
	{
		struct FSheets { TArray<FVector> V; TArray<FColor> C; TArray<int32> F; } Black,Silver;
		TArray<FSheets> Veils;
		auto Hang=[&](FSheets& Set,const FVector2D& Mid,const FVector2D& Along,double Half,double High,double Weight,double Apart=800.,bool Lifted=false)
		{
			constexpr double Rise[]={-.06,.12,.40,.72,1.},Low[]={.85,1.,.95,.55,0.},Raised[]={0.,.30,1.,.62,0.};
			// Lifted mist leaves the ground below it as black as it was.
			const double* Body=Lifted ? Raised : Low;
			const FVector2D Out(-Along.Y,Along.X);
			const int32 Start=Set.V.Num();
			for(int32 X=0;X<=8;++X)
			{
				const double U=X/4.-1.;
				const FVector2D P=Mid+Along*(U*Half)+Out*(90.*FMath::Sin(U*4.+Mid.X));
				const double Z=Elevation(P.X,P.Y);
				// A sheet must never cut the path, where its edge would show.
				const double Clear=Apart<=0. ? 1. : FMath::SmoothStep(Apart*.8,Apart*1.5,DBDeepwood::TrailGap(P.X,P.Y));
				for(int32 Y=0;Y<5;++Y)
				{
					Set.V.Add(FVector(P.X,P.Y,Z+High*Rise[Y])-Arrival);
					Set.C.Add(FColor(255,255,255,uint8(FMath::RoundToInt(255.*Weight*Body[Y]*Clear*(1.-FMath::Pow(FMath::Abs(U),3.))))));
				}
			}
			for(int32 X=0;X<8;++X) for(int32 Y=0;Y<4;++Y)
			{
				const int32 J=Start+X*5+Y;
				Set.F.Append({J,J+1,J+5,J+5,J+1,J+6});
			}
		};
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			for(int32 Side:{-1,1}) for(double Next=300.;Next<(B-A).Size();Next+=850.)
			{
				const FVector2D On=A+Way*Next;
				const double Deep=DBDeepwood::Depth(On.X,On.Y);
				if(Deep<.45) continue;
				if(FMath::PerlinNoise2D(On*.00052+FVector2D(Side*3.7,I*.31))<.06)
				{
					for(double Off:{1250.,1800.})
					{
						const FVector2D P=On+Left*(Side*(Off+Gap.FRandRange(-120.f,160.f)));
						bool Clear=DBDeepwood::LairGap(P.X,P.Y)>2100. && DBDeepwood::TrailGap(P.X,P.Y)>950.;
						for(const FVector& Pool:Pools) if(FVector::DistSquared2D(Pool,FVector(P,0.))<FMath::Square(900.)) Clear=false;
						if(Clear) Hang(Black,P,Way,820.,Gap.FRandRange(800.f,1150.f),1.);
					}
				}
				else if(Gap.FRand()<.55f)
				{
					const FVector2D P=On+Left*(Side*Gap.FRandRange(2700.f,3500.f));
					if(DBDeepwood::TrailGap(P.X,P.Y)>2000.) Hang(Silver,P,Way,1500.,Gap.FRandRange(520.f,820.f),Gap.FRandRange(.6f,1.f),1300.);
				}
			}
			// Past each bend the trail seems to run on into pale mist.
			const FVector2D End=B+Way*2300.;
			if(DBDeepwood::Depth(End.X,End.Y)>.40 && DBDeepwood::TrailGap(End.X,End.Y)>1500.) Hang(Silver,End,Left,1700.,760.,1.,1300.);
		}
		// Thin patches hang across the way between the trunks, one behind the other,
		// some fifteen metres apart. Whatever stands before one is an outline. They
		// keep out of the black stretches, and every third place stays empty.
		FRandomStream Thin(4409);
		for(int32 I=1;I<UE_ARRAY_COUNT(DBDeepwood::Trail);++I)
		{
			const FVector2D A(DBDeepwood::Trail[I-1][0],DBDeepwood::Trail[I-1][1]),B(DBDeepwood::Trail[I][0],DBDeepwood::Trail[I][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X);
			FSheets Veil;
			for(int32 Side:{-1,1}) for(double Next=Side<0 ? 350. : 1050.;Next<(B-A).Size();Next+=Thin.FRandRange(1250.f,1850.f))
			{
				const FVector2D On=A+Way*Next;
				const double Deep=FMath::SmoothStep(.50,.85,DBDeepwood::Depth(On.X,On.Y));
				const bool Empty=Thin.FRand()<.34f,Far=Thin.FRand()<.45f;
				const double Off=Thin.FRandRange(750.f,1450.f),Out=Thin.FRandRange(2000.f,3000.f),Skew=Thin.FRandRange(-.35f,.35f);
				const double Half=Thin.FRandRange(620.f,1050.f),High=Thin.FRandRange(430.f,780.f),Weight=Thin.FRandRange(.55f,1.f);
				if(Deep<.05 || FMath::PerlinNoise2D(On*.00052+FVector2D(Side*3.7,I*.31))<.06) continue;
				// Brighter where a moon gap is near, as if lit from behind.
				double Moon=1.e12;
				for(const FVector& Pool:Pools) Moon=FMath::Min(Moon,FVector2D::DistSquared(FVector2D(Pool),On+Left*(Side*Off)));
				const double Lit=Deep*Weight*FMath::Lerp(1.,.55,FMath::SmoothStep(1200.,3200.,FMath::Sqrt(Moon)));
				if(!Empty) Hang(Veil,On+Left*(Side*Off),(Left+Way*Skew).GetSafeNormal(),Half,High,Lit,330.,true);
				if(Far) Hang(Veil,On+Left*(Side*Out),(Left*(.6*Side)+Way).GetSafeNormal(),Half*1.4,High*1.15,Lit*.8,330.,true);
			}
			if(!Veil.V.IsEmpty()) Veils.Add(MoveTemp(Veil));
		}
		// Two long straight stretches end in mist, and something stands in it.
		TArray<FSheets> Banks;
		if(auto* Paint=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint"))) for(int32 Leg:{3,10})
		{
			const FVector2D A(DBDeepwood::Trail[Leg][0],DBDeepwood::Trail[Leg][1]),B(DBDeepwood::Trail[Leg+1][0],DBDeepwood::Trail[Leg+1][1]);
			const FVector2D Way=(B-A).GetSafeNormal(),Left(-Way.Y,Way.X),P=B-Way*500.+Left*70.;
			// Its own bank of mist thins out with it as the hero walks up.
			FSheets Bank;
			Hang(Bank,B+Way*300.,Left,900.,620.,1.,0.);
			Banks.Add(MoveTemp(Bank));
			constexpr double High[]={0.,45.,100.,142.,158.,168.,180.,196.,207.,212.},Wide[]={36.,31.,23.,30.,24.,10.,13.,13.5,8.,0.};
			TArray<FVector> V,N;
			TArray<FColor> C;
			TArray<int32> F;
			for(int32 Ring=0;Ring<10;++Ring) for(int32 K=0;K<12;++K)
			{
				const double Turn=K*PI/6.,Lean=Ring>4 ? 7. : 0.;
				const FVector Out(FMath::Cos(Turn)*.68,FMath::Sin(Turn),0.);
				V.Add(Out*Wide[Ring]*(Ring<2 ? 1.+.12*FMath::Sin(K*2.7) : 1.)+FVector(-Lean,Lean*.6,High[Ring]*1.12));
				N.Add(Out.GetSafeNormal());
				C.Add(FColor(5,5,6,255));
				if(Ring<9)
				{
					const int32 J=Ring*12+K,M=Ring*12+(K+1)%12;
					F.Append({J,J+12,M,M,J+12,M+12});
				}
			}
			auto* Figure=NewObject<UProceduralMeshComponent>(this);
			Figure->SetupAttachment(RootComponent);
			Figure->SetRelativeLocationAndRotation(Land(P.X,P.Y)-FVector(0.,0.,4.),FRotator(0.,Toward(Way),0.));
			Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Figure->SetCanEverAffectNavigation(false);
			Figure->SetCastShadow(false);
			Figure->CreateMeshSection(0,V,F,N,TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
			Figure->SetMaterial(0,Paint);
			Figure->SetVisibility(false);
			Figure->RegisterComponent();
			Figures.Add(Figure);
		}
		auto Raise=[&](const FSheets& Set,const FLinearColor& Tint,float Body,int32 Order,bool Veil=false)
		{
			auto* Sheet=NewObject<UProceduralMeshComponent>(this);
			Sheet->SetupAttachment(RootComponent);
			Sheet->SetRelativeLocation(Arrival);
			Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sheet->SetCanEverAffectNavigation(false);
			Sheet->SetCastShadow(false);
			Sheet->SetTranslucentSortPriority(Order);
			Sheet->CreateMeshSection(0,Set.V,Set.F,{},TArray<FVector2D>(),Set.C,TArray<FProcMeshTangent>(),false);
			auto* Look=UMaterialInstanceDynamic::Create(Air,this);
			Look->SetVectorParameterValue(TEXT("Tint"),Tint);
			Look->SetScalarParameterValue(TEXT("Body"),Body);
			Sheet->SetMaterial(0,Look);
			Sheet->SetVisibility(false);
			Sheet->RegisterComponent();
			if(!Veil) { NightAir.Add(Sheet); return; }
			Sheet->SetCullDistance(16000.f);
			VeilAir.Add(Sheet);
			VeilLook.Add(Look);
		};
		const FLinearColor Pale=FLinearColor(.020f,.028f,.033f)*WoodSilver.GetValueOnGameThread();
		for(const auto& Bank:Banks) Raise(Bank,Pale*1.25f,.62f,-3);      // first, so they share the figures' order
		if(!Silver.V.IsEmpty()) Raise(Silver,Pale,.62f,-3);
		if(!Black.V.IsEmpty()) Raise(Black,FLinearColor::Black,1.f,-2);
		int32 Hung=0;
		for(const auto& Veil:Veils) { Raise(Veil,FLinearColor::Black,0.f,-3,true); Hung+=Veil.V.Num()/45; }
		UE_LOG(LogTemp,Display,TEXT("Deepwood dark=%d silver=%d veils=%d lanterns=%d"),Black.V.Num()/45,Silver.V.Num()/45,Hung,TrailLamps.Num());
	}
	// What the keepers of the lairs have dragged home.
	for(int32 I:{0,2,5})
	{
		const auto& Lair=DBDeepwood::Lairs[I];
		const double Turn=Gap.FRandRange(0.f,360.f);
		auto Around=[&](double Angle,double Out) { const double T=FMath::DegreesToRadians(Turn+Angle); return Land(Lair.X+FMath::Cos(T)*Out,Lair.Y+FMath::Sin(T)*Out); };
		if(auto* Cart=Landmark(TEXT("cart"),Around(0.,760.),Turn+40.,FVector::OneVector,false))
			Cart->SetRelativeLocationAndRotation(Around(0.,760.)+FVector(0.,0.,70.),FRotator(12.,Turn+40.,78.));
		if(auto* Fence=Landmark(TEXT("picket_fence"),Around(35.,900.),Turn+100.,FVector::OneVector,false))
			Fence->SetRelativeLocationAndRotation(Around(35.,900.)+FVector(0.,0.,14.),FRotator(5.,Turn+100.,74.));
		UE_LOG(LogTemp,Display,TEXT("Deepwood wreck lair=%d cart=%.0f,%.0f lair=%.0f,%.0f"),I,Around(0.,760.).X,Around(0.,760.).Y,double(Lair.X),double(Lair.Y));
		Landmark(TEXT("sack"),Around(14.,690.),Turn,FVector::OneVector,false);
		Landmark(TEXT("@wooden_bucket_01"),Around(-13.,640.),Turn+70.,FVector::OneVector,false);
	}
	// Now and then something large passes in front of the moon. Only its shadow is seen.
	if(auto* Shape=DBAssets::Shape(TEXT("Sphere")))
	{
		Passer=NewObject<UStaticMeshComponent>(this);
		Passer->SetupAttachment(RootComponent);
		Passer->SetMobility(EComponentMobility::Movable);
		Passer->SetStaticMesh(Shape);
		Passer->SetRelativeScale3D(FVector(4.2,1.5,.9));
		Passer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Passer->SetCanEverAffectNavigation(false);
		Passer->SetHiddenInGame(true);
		Passer->SetCastHiddenShadow(true);
		Passer->SetVisibility(false);
		Passer->RegisterComponent();
	}
	if(auto* Air=ShaftV.IsEmpty() ? nullptr : DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantMist")))
	{
		MoonAir=UMaterialInstanceDynamic::Create(Air,this);
		MoonShafts=NewObject<UProceduralMeshComponent>(this);
		MoonShafts->SetupAttachment(RootComponent);
		MoonShafts->SetRelativeLocation(Arrival);
		MoonShafts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MoonShafts->SetCanEverAffectNavigation(false);
		MoonShafts->SetCastShadow(false);
		MoonShafts->CreateMeshSection(0,ShaftV,ShaftF,{},TArray<FVector2D>(),ShaftC,TArray<FProcMeshTangent>(),false);
		MoonShafts->SetMaterial(0,MoonAir);
		MoonShafts->SetVisibility(false);
		MoonShafts->RegisterComponent();
	}
	if(auto* Pale=GapV.IsEmpty() ? nullptr : DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantMist")))
	{
		auto* Glow=UMaterialInstanceDynamic::Create(Pale,this);
		Glow->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.115f,.150f,.165f));
		Glow->SetScalarParameterValue(TEXT("Body"),.9f);
		MoonHoles=NewObject<UProceduralMeshComponent>(this);
		MoonHoles->SetupAttachment(RootComponent);
		MoonHoles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MoonHoles->SetCanEverAffectNavigation(false);
		MoonHoles->SetCastShadow(false);
		MoonHoles->CreateMeshSection(0,GapV,GapF,{},TArray<FVector2D>(),GapC,TArray<FProcMeshTangent>(),false);
		MoonHoles->SetMaterial(0,Glow);
		MoonHoles->SetVisibility(false);
		MoonHoles->RegisterComponent();
	}
	// Faint paired glints among the trunks round each lair. See HauntDeepwood.
	if(auto* Glint=DBAssets::Find<UMaterialInterface>(TEXT("World/Deepwood/GiantTrees/M_GiantEyes")))
		for(const auto& Lair:DBDeepwood::Lairs)
	{
		TArray<FTransform> Pairs;
		for(int32 K=0;K<5;++K)
		{
			const double Angle=2.*PI*(K+Gap.FRand()*.6)/5.,Out=Gap.FRandRange(950.f,1350.f),Wide=Gap.FRandRange(4.5f,8.f);
			const FVector P=Land(Lair.X+FMath::Cos(Angle)*Out,Lair.Y+FMath::Sin(Angle)*Out)+FVector(0.,0.,Gap.FRandRange(60.f,210.f));
			const FVector Across(-FMath::Sin(Angle),FMath::Cos(Angle),0.);
			for(int32 Eye:{-1,1}) Pairs.Emplace(FRotator::ZeroRotator,P+Across*(Eye*Wide),FVector(.026,.034,.022));
		}
		auto* Eyes=Batch(TEXT("Sphere"),Pairs,7000,8000,DBAssets::Shape(TEXT("Sphere")));
		Eyes->SetMaterial(0,Glint);
		Eyes->SetVisibility(false);
		Finish(FString::Printf(TEXT("Eyes_%d"),LairEyes.Num()),Eyes,Pairs);
		LairEyes.Add(Eyes);
	}
	int32 Cover=0;
	for(const auto& Kind:Brush) Cover+=Kind.Num();
	UE_LOG(LogTemp,Display,TEXT("Deepwood haunted=%d boulders=%d moongaps=%d giants=%d arches=%d titans=%d canopy=%d young=%d tallest=%.0f plants=%d fungus=%d floor=%d total=%d"),
		Haunts,Boulders[0].Num(),MoonGaps.Num(),Giants,Arches,Titans,Canopy,Young,Tallest,Cover,
		Fungus.Num(),FloorTriangles,Added);
}

// Dusk under the crowns. The light follows the walker's own cover, so the
// change is gradual on foot and costs nothing outside these woods.
void ADBWorld::ShadeDeepwood(const FVector& At,float Blend)
{
	const double Cave=HasDeepwood() && HasSpiderLair() ? DBSpiderLair::Shade(At) : 0.;
	const double Under=HasDeepwood() ? FMath::Max(DBDeepwood::Depth(At),.30*Cave) : 0.;
	// The cathedral's vault and the storm over the terrace close the sky like the crowns do.
	const float Goal=FMath::Max3(HasDeepwood() ? float(FMath::Max(FMath::SmoothStep(.10,1.,DBDeepwood::Depth(At)),Cave)) : 0.f,.86f*ArenaRoof,ArenaGloom);
	CanopyShade=FMath::Abs(Goal-CanopyShade)<.002f ? Goal : FMath::Lerp(CanopyShade,Goal,Blend);
	// Each step rebuilds light and fog state. Sixty four steps are not
	// visible while walking and stop entirely when the hero stands still.
	const float Step=FMath::GridSnap(CanopyShade,1.f/64.f);
	// By day the air turns warm and green, and the shadows close, with the first
	// trees. The deep shade that follows has its own, slower curve.
	const float Tone=bCinematicSky ? float(FMath::SmoothStep(-.02,.30,Under))*WoodDay.GetValueOnGameThread() : 0.f;
	WoodTone=FMath::Abs(Tone-WoodTone)<.004f ? Tone : FMath::Lerp(WoodTone,Tone,Blend);
	// Some stretches of the trail lie in pitch dark, lit only from the next one.
	// They come round about every sixty metres of path, and wherever else the
	// noise puts one, so a black stretch is never far and never expected.
	const double Stretch=FMath::Max(FMath::SmoothStep(-.03,.24,double(FMath::PerlinNoise2D(FVector2D(At.X,At.Y)*.00033+FVector2D(11.3,4.1)))),
		FMath::SmoothStep(.10,.62,FMath::Sin(DBDeepwood::TrailRun(At.X,At.Y)*2.*PI/6300.+.6)));
	// The lair has its own lights, and no black stretches. The great ones' arenas have none either.
	const float Pit=ArenaRoof+ArenaGloom>.01f ? 0.f : CanopyShade*float(Stretch*(1.-FMath::Min(1.,2.*Cave)));
	WoodPit=FMath::Abs(Pit-WoodPit)<.004f ? Pit : FMath::Lerp(WoodPit,Pit,Blend);
	const float Black=WoodBlack();
	const float Air=WoodAir();
	const float Tuning=WoodVeil.GetValueOnGameThread()*11.f+WoodVeilBody.GetValueOnGameThread()*13.f+WoodSky.GetValueOnGameThread()*3.f+WoodMoon.GetValueOnGameThread()*5.f+WoodGap.GetValueOnGameThread()*7.f+
		WoodMist.GetValueOnGameThread()*11.f+WoodFog.GetValueOnGameThread()*13.f+WoodShaft.GetValueOnGameThread()*17.f+Air*19.f+Black*23.f+WoodDayWarm.GetValueOnGameThread()*29.f+WoodDaySun.GetValueOnGameThread()*31.f;
	WoodRise=WoodDayLift.GetValueOnGameThread();
	// UpdateZone brings these in with the night.
	WoodLift=WoodExposure.GetValueOnGameThread()*FMath::Sqrt(CanopyShade)*(1.12f-.12f*CanopyShade);
	WoodEdges=WoodVignette.GetValueOnGameThread()*CanopyShade;
	if(Step==AppliedShade && Tuning==AppliedTuning) return;
	AppliedTuning=Tuning;
	LayDaylight(Step);
}

// How black this stretch of the trail is, and how warm the air under the trees.
// The first belongs to the night and the second to the day.
float ADBWorld::WoodBlack() const
{
	return OpenAir.Dark()*FMath::Clamp(FMath::GridSnap(WoodPit,1.f/32.f)*WoodPits.GetValueOnGameThread(),0.f,1.f);
}

float ADBWorld::WoodAir() const
{
	return (1.f-OpenAir.Dark())*FMath::Clamp(FMath::GridSnap(WoodTone,1.f/32.f),0.f,1.f);
}

// The outer forest by day, as in Sunbeams on the Mossy Trail. Nothing of it
// is left in the dark hearts or at night.
float ADBWorld::WoodOuter() const
{
	return WoodAir()*(1.f-float(FMath::SmoothStep(.80f,.94f,FMath::GridSnap(CanopyShade,1.f/64.f))));
}

// The only place that writes the key light, the fill and the fog colours. The
// clock calls it as the hour moves, and ShadeDeepwood as the hero walks in or out.
// OpenAir holds the open sky at this hour. The forest blends from it to its own
// look by depth, and keeps no copy of the open values.
void ADBWorld::LayDaylight(float Step)
{
	AppliedShade=Step;
	const float Dark=OpenAir.Dark();
	LightSpiderLair();
	// Hearthhaven Training Square: strong warm sun, clear shadows and rich
	// colour between the houses. Only by day; lamps do this work at night.
	AppliedTown=TownWeight;
	AppliedForest=ForestWeight;
	// Lanternwood Night Trail: between the lamps the outer woods are blue, not
	// brown. The deep forest (Step) keeps its own black.
	const float Blue=ForestWeight*OpenAir.Night*(1.f-TownWeight);
	const float Town=TownWeight*(1.f-Dark)*(1.f-Step);
	AppliedVeil=MoonVeil;
	AppliedFlash=Flash;
	const float Hard=HardLight()*(1.f-Step);
	// Hearthhaven at Night: the walls between the lamps are dim, not lost.
	const float TownDim=(bCinematicSky ? 1.7f-1.2f*ColdAir : .5f)*TownWeight*OpenAir.Night;
	const float Veil=FMath::Lerp(1.f,MoonVeil,OpenAir.Night);
	const float Black=WoodBlack(),Air=WoodAir(),Warm=FMath::Clamp(WoodOuter()*WoodDayWarm.GetValueOnGameThread(),0.f,1.f);

	// The moon comes through the crowns as the last twilight goes.
	const float Moonlit=float(FMath::SmoothStep(.35f,1.f,OpenAir.Night));
	const bool Moons=Moonlit>.01f && Step>.05f;
	if(const auto* Beams=Batches.Find(TEXT("Deepwood_Beams"))) (*Beams)->SetVisibility(OpenAir.Day>.5f && Weather.Cloud<.5f);
	for(int32 I=0;I<MoonGaps.Num();++I)
	{
		MoonGaps[I]->SetVisibility(Moons);
		// While something crosses a shaft, HauntDeepwood has hold of its light.
		if(MoonGaps[I]!=PassMoon.Get()) MoonGaps[I]->SetIntensity(WoodGap.GetValueOnGameThread()*MoonPower[I]*Moonlit);
	}
	// The sheets of black air wait for real darkness. In the dusk they would show.
	for(auto& Sheet:NightAir) Sheet->SetVisibility(OpenAir.Night>.8f && Step>.05f);
	const float Veiling=WoodVeil.GetValueOnGameThread();
	for(auto& Sheet:VeilAir) Sheet->SetVisibility(Veiling>.01f && OpenAir.Night>.8f && Step>.05f);
	for(auto& Look:VeilLook)
	{
		Look->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.0115f,.0215f,.0225f)*Veiling);
		Look->SetScalarParameterValue(TEXT("Body"),WoodVeilBody.GetValueOnGameThread());
	}
	if(MoonShafts)
	{
		MoonShafts->SetVisibility(Moons);
		MoonAir->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.034f,.047f,.054f)*(WoodShaft.GetValueOnGameThread()*Moonlit));
		MoonAir->SetScalarParameterValue(TEXT("Body"),.42f);
	}
	if(MoonHoles) MoonHoles->SetVisibility(Moons);
	if(bCinematicSky)
	{
		// Real air carries the day sun. At night the same volume would glow
		// with sky light and lift every black, so it thins almost away.
		Fog->SetVolumetricFogExtinctionScale(ArenaAir().Thin*FMath::Lerp(FMath::Lerp(FMath::Lerp(1.05f,.52f,Air),.36f,Step),.22f,Dark)*(1.f-.45f*Hard));
		Sky->SetVolumetricScatteringIntensity(FMath::Lerp(FMath::Lerp(1.f,.45f,Step),.10f,Dark));
	}
	if(ForestMist)
	{
		ForestMist->SetVectorParameterValue(TEXT("Tint"),FMath::Lerp(FLinearColor(.16f,.19f,.17f),FLinearColor(.70f,.93f,1.f)*WoodMist.GetValueOnGameThread(),Dark));
		ForestMist->SetScalarParameterValue(TEXT("Body"),FMath::Lerp(.20f,.62f,Dark));
	}

	// The core by day takes a share of the open sky, so weather and evening
	// reach it. By night it has its own fixed light, whatever the moon does.
	// The moving sky's night is 1.52 times brighter than the painted one that
	// the forest values were tuned under, see prepare_daylight.py.
	const float Painted=SkyDome ? 1.f/1.52f : 1.f;
	const float Sunny=FMath::Clamp(WoodDaySun.GetValueOnGameThread(),0.f,2.f);
	const float WoodKey=FMath::Lerp(OpenAir.Key*(.29f+.17f*Warm+Sunny*(.05f+.27f*Warm)),.585f*WoodMoon.GetValueOnGameThread()*float(FMath::SmoothStep(.2f,1.f,OpenAir.Night))*(1.f-.45f*Black),Dark);
	const float WoodFill=FMath::Lerp(OpenAir.Fill*(.83f-.10f*Sunny),2.43f*Painted*WoodSky.GetValueOnGameThread()*(1.f-.76f*Black),Dark);
	Post->Settings.ColorSaturation=FVector4(.99,1.,.97,OpenAir.Saturation+.08f*Town);
	// Lightning borrows the moon's light and its long shadows. Little of it gets
	// through the crowns, and the camera is wide open there.
	const FArenaAir Arena=ArenaAir();
	auto Foul=[&Arena](const FLinearColor& C,const FLinearColor& Goal){ return FMath::Lerp(C,Goal,Arena.Share); };
	Sun->SetIntensity(Arena.Key*FMath::Lerp(OpenAir.Key*(1.f+.30f*Town+.25f*Hard)*Veil,WoodKey,Step)+4.2f*Flash*FMath::Lerp(1.f,.16f,Step));
	Sun->SetLightColor(Foul(FMath::Lerp(OpenAir.KeyColour*FMath::Lerp(FLinearColor::White,FLinearColor(1.f,.95f,.84f),Town),
		FMath::Lerp(FMath::Lerp(FMath::Lerp(FLinearColor(.80f,.95f,.82f),FLinearColor(.98f,.94f,.80f),FMath::Min(Sunny,1.f)),FLinearColor(1.f,.90f,.72f),Warm),FLinearColor(.48f,.74f,.95f),Dark),Step),Arena.Tone));
	Sky->SetIntensity(Arena.Fill*(1.f-.62f*Indoors)*(1.f-ArenaVault())*SkyScale*FMath::Lerp(OpenAir.Fill*(1.f+.12f*Town-(bGreatCard ? .20f : .50f)*Hard+TownDim+1.9f*Blue)*FMath::Lerp(1.f,Veil,.4f),WoodFill,Step));
	Sky->SetLightColor(Foul(FMath::Lerp(FMath::Lerp(FMath::Lerp(OpenAir.FillColour,FLinearColor(.93f,.94f,.96f),.6f*Town),FLinearColor(.36f,.72f,1.f),.5f*Blue),
		FMath::Lerp(FMath::Lerp(FMath::Lerp(FLinearColor(.58f,.90f,.88f),FLinearColor(.76f,.86f,.84f),FMath::Min(Sunny,1.f)),FLinearColor(.84f,.86f,.80f),Warm),FLinearColor(.60f,.78f,.84f),Dark),Step),Arena.Tone));
	Fog->SetFogInscatteringColor(Foul(FMath::Lerp(FMath::Lerp(OpenAir.Haze*(1.f+1.2f*Blue),FLinearColor(.150f,.172f,.118f)*OpenAir.Day,Air),
		FMath::Lerp(FMath::Lerp(FLinearColor(.085f,.128f,.120f),FMath::Lerp(FMath::Lerp(FLinearColor(.074f,.098f,.066f),FLinearColor(.088f,.095f,.070f),FMath::Min(Sunny,1.f)),FLinearColor(.108f,.112f,.086f),Warm),Air)*OpenAir.Day,FLinearColor(.0052f,.0090f,.0100f)*(WoodFog.GetValueOnGameThread()*(1.f-.65f*Black)),Dark),Step),Arena.Haze*FMath::Max(OpenAir.Day,.35f)));
	Fog->SetDirectionalInscatteringColor(FMath::Lerp(OpenAir.Glow,FMath::Lerp(FLinearColor(.105f,.110f,.080f),FLinearColor(.002f,.004f,.006f),Dark),Step)*(1.f-Arena.Share));
	Fog->SetSkyAtmosphereAmbientContributionColorScale(OpenAir.Ambient*((1.f-.70f*FMath::Max(Step,Air))*(1.f-.85f*Arena.Share)));
	LayBounce(Step);
	LayGreatCard(Step);
}

// Small frights near a lair that is still held: glints between the trunks that
// go out when the hero comes close, far growls, groaning wood, then silence.
void ADBWorld::HauntDeepwood(const FVector& At,float DeltaSeconds)
{
	HauntClock-=DeltaSeconds;
	HauntSound-=DeltaSeconds;
	PassClock-=DeltaSeconds;
	if(WoodPass.GetValueOnGameThread() && !PassMoon.IsValid())
	{
		WoodPass->Set(0,ECVF_SetByConsole);
		PassClock=-.01f;
	}
	if(Passer && PassClock<0.f)
	{
		// Cross a shaft the player is looking at in a second and a half, then stay away a while.
		constexpr float Crossing=1.5f;
		const APlayerController* Viewer=GetWorld()->GetFirstPlayerController();
		if(!PassMoon.IsValid() && OpenAir.Night>.95f && bCinematicSky && Viewer && Viewer->PlayerCameraManager)
		{
			const FVector Eye=Viewer->PlayerCameraManager->GetCameraLocation(),Sight=Viewer->PlayerCameraManager->GetCameraRotation().Vector();
			double Least=3600.;
			for(const auto& Moon:MoonGaps)
			{
				const FVector Pool=Moon->GetComponentLocation()+Moon->GetForwardVector()*2050.;
				const double Far=FVector::Dist(Eye,Pool);
				if(Far<Least && ((Pool-Eye).GetSafeNormal()|Sight)>.86) { Least=Far; PassMoon=Moon.Get(); }
			}
			if(PassMoon.IsValid())
			{
				PassMoon->SetCastShadows(true);
				UE_LOG(LogTemp,Display,TEXT("Deepwood passer crosses a shaft %.0f cm away"),Least);
			}
		}
		if(!PassMoon.IsValid()) PassClock=6.f;
		else if(PassClock<-Crossing)
		{
			const int32 Index=MoonGaps.IndexOfByKey(PassMoon.Get());
			if(MoonPower.IsValidIndex(Index)) PassMoon->SetIntensity(WoodGap.GetValueOnGameThread()*MoonPower[Index]);
			PassMoon.Reset();
			Passer->SetVisibility(false);
			PassClock=FMath::FRandRange(55.f,170.f);
		}
		else
		{
			const FTransform Pose=PassMoon->GetComponentTransform();
			const double Along=-2.*PassClock/Crossing-1.;
			if(!Passer->IsVisible()) DBAssets::Play(this,TEXT("wind"),Pose.GetLocation(),.20f,.52f);
			Passer->SetWorldLocationAndRotation(Pose.TransformPosition(FVector(1150.,Along*760.,60.*Along)),Pose.Rotator()+FRotator(0.,90.,0.));
			Passer->SetVisibility(true);
			// Its bulk also takes most of the light as it goes by.
			const int32 Index=MoonGaps.IndexOfByKey(PassMoon.Get());
			if(MoonPower.IsValidIndex(Index)) PassMoon->SetIntensity(WoodGap.GetValueOnGameThread()*MoonPower[Index]*(1.f-.75f*float(FMath::SmoothStep(.35,1.,1.-FMath::Abs(Along)))));
		}
	}
	if(HauntClock>0.f) return;
	HauntClock=.12f;
	const double Deep=HasDeepwood() ? DBDeepwood::Depth(At) : 0.;
	double Nearest=1.e12;
	const double Now=GetWorld()->GetTimeSeconds();
	// The far crowns matter from the open land only. Among the trunks nothing
	// past the reach can be seen, so it is not sent to the card. One layer
	// changes at a time, and between the two depths all stay as they are.
	if(bCinematicSky && (Deep>.45 || Deep<.25) && Batches.Contains(TEXT("Deepwood_rootscan0")))
	{
		const bool Within=Deep>.45;
		const float Metres=WoodReach.GetValueOnGameThread(),Share=FMath::Clamp(WoodRoots.GetValueOnGameThread(),.2f,1.f);
		auto Reach=[&](const FString& Key,int32 Fade,int32 End)
		{
			auto* Found=Batches.Find(Key);
			UHierarchicalInstancedStaticMeshComponent* Layer=Found ? Found->Get() : nullptr;
			if(!Layer || int32(Layer->InstanceEndCullDistance)==End) return false;
			Layer->SetCullDistances(Fade,End);
			return true;
		};
		bool Moved=false;
		for(int32 Kind=FirstAncient;Kind<Kinds && !Moved;++Kind)
		{
			if(Timbers[Kind].Role==ERole::Titan || Timbers[Kind].Role==ERole::Young) continue;
			const int32 End=Within && Metres>0.f ? FMath::Clamp(int32(Metres*100.f),8000,110000) : 110000;
			Moved=Reach(FString::Printf(TEXT("Deepwood_%s_%d"),*FPaths::GetCleanFilename(FString(Timbers[Kind].Mesh)),Kind),
				End==110000 ? 95000 : End*4/5,End);
		}
		const TCHAR* Woody[]={TEXT("Deepwood_tangle0"),TEXT("Deepwood_tangle1"),TEXT("Deepwood_tangle2"),TEXT("Deepwood_rootscan0"),TEXT("Deepwood_rootscan1")};
		constexpr int32 Spans[]={3400,3400,2600,3200,3200};
		for(int32 K=0;K<UE_ARRAY_COUNT(Woody) && !Moved;++K)
		{
			const int32 End=Within ? int32(Spans[K]*Share) : Spans[K];
			Moved=Reach(Woody[K],End*3/4,End);
		}
	}
	// One shadow for the nearest shaft and one for the nearest trail lantern.
	// The rest are too far off for the missing shadow to be noticed.
	auto Nearby=[&](const auto& Lights,double Reach)
	{
		ULightComponent* Best=nullptr;
		double Least=FMath::Square(Reach);
		const bool On=bNight && bCinematicSky && WoodShadows.GetValueOnGameThread()>0;
		if(On) for(const auto& Light:Lights)
		{
			// The one already casting keeps the task until another is clearly nearer.
			const double D=FVector::DistSquared2D(At,Light->GetComponentLocation())*(Light==PassMoon.Get() ? 0. : Light->CastShadows ? .7 : 1.);
			if(D<Least) { Least=D; Best=Light; }
		}
		for(const auto& Light:Lights) if(Light->CastShadows!=(Light==Best)) Light->SetCastShadows(Light==Best);
	};
	Nearby(MoonGaps,4200.);
	Nearby(TrailLamps,1900.);
	// The figure is there from far off, and is not there when anyone comes near.
	FigureRest.SetNumZeroed(Figures.Num());
	for(int32 I=0;I<Figures.Num();++I)
	{
		const double Far=FVector::Dist2D(At,Figures[I]->GetComponentLocation());
		const bool Shown=Figures[I]->IsVisible();
		if(NightAir.IsValidIndex(I)) if(auto* Bank=Cast<UMaterialInstanceDynamic>(NightAir[I]->GetMaterial(0)))
			Bank->SetScalarParameterValue(TEXT("Body"),.62f*float(FMath::SmoothStep(900.,2700.,Far)));
		if(Shown && (OpenAir.Night<.8f || Far<2500.))
		{
			Figures[I]->SetVisibility(false);
			FigureRest[I]=Now+FMath::FRandRange(260.f,600.f);
		}
		else if(!Shown && OpenAir.Night>.8f && Far>3600. && Far<9000. && Now>FigureRest[I]) Figures[I]->SetVisibility(true);
	}
	const auto* Viewer=GetWorld()->GetFirstPlayerController();
	const FVector Eye=Viewer && Viewer->PlayerCameraManager ? Viewer->PlayerCameraManager->GetCameraLocation() : At;
	const FVector Sight=Viewer && Viewer->PlayerCameraManager ? Viewer->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
	EyeStare.SetNumZeroed(LairEyes.Num());
	for(int32 I=0;I<LairEyes.Num();++I)
	{
		const FVector Den(DBDeepwood::Lairs[I].X,DBDeepwood::Lairs[I].Y,At.Z);
		const double Gap=FVector::Dist2D(At,Den);
		bool Held=false;
		if(Gap<8000.) for(TActorIterator<ADBMonster> It(GetWorld());It && !Held;++It)
			Held=It->Alive() && FVector::DistSquared2D(It->GetActorLocation(),Den)<FMath::Square(1700.);
		if(Held) Nearest=FMath::Min(Nearest,Gap);
		const bool Blink=FMath::Fmod(Now+I*1.7,5.3)<.17;
		// They sit at the corner of the eye. Look straight at them for a moment
		// and they are gone, until well after the hero has looked away.
		const bool Watched=FVector::DotProduct(Sight.GetSafeNormal2D(),(Den-Eye).GetSafeNormal2D())>.955;
		EyeStare[I]=Watched ? FMath::Min(EyeStare[I]+.12f,4.f) : FMath::Max(EyeStare[I]-.03f,0.f);
		LairEyes[I]->SetVisibility(bNight && Held && Gap>2300. && !Blink && EyeStare[I]<.8f);
	}
	if(HauntSound>0.f || Deep<.45) return;
	// Near a held lair even the wood falls quiet.
	if(Nearest<3800.) { HauntSound=4.f; return; }
	const double Turn=FMath::FRandRange(0.,2.*PI);
	const FVector From=At+FVector(FMath::Cos(Turn),FMath::Sin(Turn),.1)*2600.;
	switch(FMath::RandRange(0,3))
	{
	case 0: DBAssets::Play(this,TEXT("growl9"),From,.10f,.58f); break;
	case 1: DBAssets::Play(this,TEXT("growl5"),From,.07f,.34f); break;      // slow enough to pass for creaking timber
	case 2: DBAssets::Play(this,TEXT("growl13"),From,.08f,.50f); break;
	default: DBAssets::Play(this,TEXT("wind"),From,.16f,.72f); break;
	}
	// Long silences, now and then two sounds close together, never a beat.
	HauntSound=FMath::FRand()<.18f ? FMath::FRandRange(2.f,5.f) : FMath::FRandRange(bNight ? 24.f : 40.f,bNight ? 95.f : 120.f);
}

#undef EXTRA
#undef HAUNTED
#undef ANCIENT
