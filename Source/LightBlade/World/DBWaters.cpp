#include "World/DBWorld.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "DBAssets.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Json.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "World/DBFrontierLayout.h"
#include "Settlement/DBHavenSquare.h"

using namespace DBFrontier;

namespace DBWaters
{
	constexpr double Overlap=160.;    // the sheet runs this far under each bank
	constexpr int Strips=12;          // across a river
	constexpr double Stride=800.;     // along it
	constexpr double Repeat=9.6;      // metres after which every M_Water map lines up again
	constexpr double Wade=125.;       // up to the ribs, and no deeper
	constexpr int Rings=7, Sides=22;
	constexpr double RingLife=1.25;

	uint8 Channel(double Value) { return uint8(FMath::RoundToInt(255.*FMath::Clamp(Value,0.,1.))); }
}

// Vertex red is depth, from nothing at the bank to two and a half metres.
// Vertex green is broken water, where the bed drops away downstream.
// The second UV follows the current in metres: x across, y downstream.
void ADBWorld::LayWaters(const TSharedPtr<FJsonObject>& Data)
{
	using namespace DBWaters;
	TArray<FVector> Points,Normals;
	TArray<FVector2D> UV,Flow;
	TArray<FColor> Colours;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Faces;
	auto Vertex=[&](const FVector& P,const FVector2D& Along,double Depth,double Broken)
	{
		Points.Add(P); Normals.Add(FVector::UpVector); UV.Add(FVector2D(P)/720.); Flow.Add(Along);
		Colours.Add(FColor(Channel(Depth/250.),Channel(Broken),0,255));
		Tangents.Add(FProcMeshTangent(1.f,0.f,0.f));
	};
	auto Read=[](const TSharedPtr<FJsonValue>& Entry)
	{
		const auto& A=Entry->AsArray();
		return FVector(A[0]->AsNumber(),A[1]->AsNumber(),A[2]->AsNumber());
	};
	RiverReaches.Reset();
	RuinStream.Reset();
	for(const auto& River:Data->GetObjectField(TEXT("rivers"))->Values)
	{
		const auto& Object=River.Value->AsObject();
		const auto& Path=Object->GetArrayField(TEXT("points"));
		const auto& Widths=Object->GetArrayField(TEXT("half_width"));
		TArray<FVector> Line,Bank;
		for(int I=0;I<Path.Num();++I) Line.Add(Read(Path[I]));
		for(int I=0;I<Line.Num();++I)
		{
			const FVector Along=Line[FMath::Min(I+1,Line.Num()-1)]-Line[FMath::Max(I-1,0)];
			Bank.Add(FVector(-Along.Y,Along.X,0.).GetSafeNormal()*(Widths[I]->AsNumber()+Overlap));
		}
		auto Break=[&Line](int Reach)
		{
			Reach=FMath::Clamp(Reach,0,Line.Num()-2);
			const FVector Fall=Line[Reach+1]-Line[Reach];
			return FMath::SmoothStep(.022,.13,FMath::Abs(Fall.Z)/FMath::Max(1.,Fall.Size2D()));
		};
		double Run=0.;
		for(int I=0;I<Line.Num()-1;++I)
		{
			const FVector Step=Line[I+1]-Line[I];
			const double Length=Step.Size2D();
			if(Length<1.) continue;
			if(FMath::Abs(Step.Z)>1.5*Length)                             // a fall: its own model hangs here
			{
				Run+=Length;
				continue;
			}
			RiverReaches.Add({Line[I],Line[I+1],Bank[I],Bank[I+1]});
			if(TakeRapids(RiverReaches.Last()))                           // drawn in steps by DBRuins.cpp
			{
				Run+=Length;
				continue;
			}
			// White water swells and fades into its neighbours, never in a hard line.
			const double Own=Break(I),Above=.5*(Own+Break(I-1)),Below=.5*(Own+Break(I+1));
			const int Cuts=FMath::Max(1,FMath::CeilToInt(Length/Stride));
			// Map coordinates are stored in 16 bits, so start each reach again near
			// zero, a whole number of repeats further on.
			const double Down=FMath::Fmod(Run/100.,Repeat);
			int Last=INDEX_NONE;
			for(int K=0;K<=Cuts;++K)
			{
				const double T=double(K)/Cuts;
				const FVector Middle=FMath::Lerp(Line[I],Line[I+1],T), Side=FMath::Lerp(Bank[I],Bank[I+1],T);
				const double Broken=T<.5 ? FMath::Lerp(Above,Own,2.*T) : FMath::Lerp(Own,Below,2.*T-1.);
				const int First=Points.Num();
				for(int S=0;S<=Strips;++S)
				{
					const double U=2.*S/Strips-1.;
					const FVector P=Middle+Side*U;
					Vertex(P,FVector2D(U*Side.Size()/100.,Down+Length*T/100.),P.Z-Elevation(P.X,P.Y),Broken);
				}
				if(Last!=INDEX_NONE) for(int S=0;S<Strips;++S)
				{
					const int A=Last+S,B=First+S;
					Faces.Append({A,A+1,B,B,A+1,B+1});
				}
				Last=First;
			}
			Run+=Length;
		}
	}
	const int J=Points.Num();
	for(const FVector& P:{FVector(-1400000,-1400000,0),FVector(-1400000,1400000,0),FVector(1400000,-1400000,0),FVector(1400000,1400000,0)})
		Vertex(P,FVector2D(P)/100.,250.,0.);
	Faces.Append({J,J+1,J+2,J+2,J+1,J+3});
	// Shallow water fills the cathedral aisles. The centre causeway stays dry.
	// Once the great cathedral stands, its whole floor is under water instead.
	ArenaPools([&](const FVector& A,const FVector& B,const FVector& C,const FVector& D,double Depth)
	{
		const int Base=Points.Num();
		for(const FVector& P:{A,B,C,D}) Vertex(P,FVector2D(P)/100.,Depth,0.);
		const bool Flip=((B-A)^(C-A)).Z>0.;
		if(Flip) Faces.Append({Base,Base+2,Base+1,Base+1,Base+2,Base+3});
		else Faces.Append({Base,Base+1,Base+2,Base+2,Base+1,Base+3});
	});
	if(Stops.IsValidIndex(16) && !HasArenas())
	{
		const FVector Centre=Stops[16].Position;
		for(int Side:{-1,1}) for(int Row=0;Row<10;++Row)
		{
			const int Base=Points.Num();
			for(int End:{0,1}) for(int Rim:{0,1})
			{
				FVector P=Centre+FVector(-700+(Row+End)*470,Side*(235+Rim*1190),0);
				P.Z=Elevation(P.X,P.Y)+7;
				Vertex(P,FVector2D(P-Centre)/100.,70.,0.);
			}
			Faces.Append({Base,Base+1,Base+2,Base+2,Base+1,Base+3});
		}
	}
	UMaterialInterface* Surface=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Water"));
	if(!Surface) Surface=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Current"));
	Ground->CreateMeshSection(0,Points,Faces,Normals,UV,Flow,TArray<FVector2D>(),TArray<FVector2D>(),Colours,Tangents,false);
	Ground->SetCastShadow(false);
	Ground->SetMaterial(0,Surface);
	UE_LOG(LogTemp,Display,TEXT("Waters reaches=%d triangles=%d"),RiverReaches.Num(),Faces.Num()/3);
}

// How far below the surface a point is, in centimetres. Negative on dry
// land and on a bridge, because the height of the point itself is used.
double ADBWorld::WaterDepth(const FVector& P) const
{
	double Depth=-P.Z; // the sea lies at 0, so dry land is as far below the water as it stands above it
	for(const FReach& R:RiverReaches)
	{
		const FVector2D Line(R.End.X-R.Start.X,R.End.Y-R.Start.Y), Offset(P.X-R.Start.X,P.Y-R.Start.Y);
		const double T=(Offset|Line)/Line.SizeSquared();
		if(T<-.02 || T>1.02) continue;
		const FVector Bank=FMath::Lerp(R.StartBank,R.EndBank,FMath::Clamp(T,0.,1.));
		if((Offset-Line*T).SizeSquared()>Bank.SizeSquared2D()) continue;
		Depth=FMath::Max(Depth,FMath::Lerp(R.Start.Z,R.End.Z,T)-P.Z);
	}
	return Depth;
}

float ADBWorld::Footing(const FVector& P,const FVector& Way) const
{
	if(!bFrontier || InTown(P)) return 1.f;
	float Pace=1.f;
	const double Depth=WaterDepth(P);
	if(Depth>12.) Pace*=FMath::Lerp(.92f,.46f,float(FMath::SmoothStep(12.,DBWaters::Wade,Depth)));
	else if(!SnowMask.IsEmpty() && RoadMask[Index(P.X,P.Y)]<90)
		Pace*=1.f-.14f*FMath::SmoothStep(90.f,200.f,float(SnowMask[Index(P.X,P.Y)]));
	// Gentle hills cost nothing. A climb steeper than about 14 degrees does.
	const FVector Ahead=P+Way.GetSafeNormal2D()*160.;
	const double Grade=(Elevation(Ahead.X,Ahead.Y)-Elevation(P.X,P.Y))/160.;
	return Pace*(1.f-.42f*float(FMath::SmoothStep(.25,.85,Grade)));
}

bool ADBWorld::TooDeep(const FVector& From,const FVector& To) const
{
	if(!bFrontier) return false;
	const double Next=WaterDepth(To);
	// Always allow a step towards the bank, so nobody can be stranded.
	return Next>DBWaters::Wade && Next>WaterDepth(From)+.01;
}

// Rings spread from the legs of someone wading. They share the additive
// fire material and one section, and cost nothing on dry land.
void ADBWorld::UpdateWake(const FVector& At,float DeltaSeconds)
{
	using namespace DBWaters;
	const double Now=GetWorld()->GetTimeSeconds();
	const double Depth=WaterDepth(At);
	const double Moved=FVector::Dist2D(At,WakeFrom);
	if(Depth>5. && Depth<220. && Moved>(Moved>900. ? 0. : 62.))
	{
		if(Moved<900.)
		{
			Wake[WakeNext]=FWakeRing{FVector(At.X,At.Y,At.Z+Depth+1.6),Now};
			WakeNext=(WakeNext+1)%Rings;
		}
		WakeFrom=At;
	}
	else if(Depth<=5.) WakeFrom=At;
	bool Any=false;
	for(const auto& Ring:Wake) Any|=Now-Ring.Born<RingLife;
	if(!Any)
	{
		if(WakeMesh && WakeMesh->IsVisible()) WakeMesh->SetVisibility(false);
		return;
	}
	if(!WakeMesh)
	{
		auto* Material=DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight"));
		if(!Material) return;
		WakeMesh=NewObject<UProceduralMeshComponent>(this);
		WakeMesh->SetupAttachment(RootComponent);
		WakeMesh->SetCastShadow(false);
		WakeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WakeMesh->SetCanEverAffectNavigation(false);
		WakeMesh->SetMaterial(0,Material);
		WakeMesh->RegisterComponent();
	}
	WakeMesh->SetVisibility(true);
	WakeMesh->SetWorldLocation(At);
	TArray<FVector> Points;
	TArray<FColor> Colours;
	const double Bright=FMath::Lerp(150.,34.,double(OpenAir.Dark()));
	for(const auto& Ring:Wake)
	{
		const double Age=FMath::Clamp((Now-Ring.Born)/RingLife,0.,1.);
		const double Radius=16.+98.*FMath::Sqrt(Age), Width=5.+9.*Age;
		const uint8 Alpha=Channel(Bright/255.*(1.-Age)*(1.-Age));
		for(int S=0;S<=Sides;++S)
		{
			const double Angle=2.*PI*S/Sides;
			const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0.);
			const FVector Middle=Ring.At-At;
			for(int Band:{-1,0,1})
			{
				Points.Add(Middle+Out*(Radius+Band*Width));
				Colours.Add(FColor(150,176,190,Band ? 0 : Alpha));
			}
		}
	}
	if(WakeMesh->GetNumSections())
	{
		WakeMesh->UpdateMeshSection(0,Points,{}, {},Colours,{});
		return;
	}
	TArray<int32> Faces;
	const int Row=3*(Sides+1);
	for(int R=0;R<Rings;++R) for(int S=0;S<Sides;++S) for(int Band=0;Band<2;++Band)
	{
		const int A=R*Row+S*3+Band,B=A+3;
		Faces.Append({A,A+1,B,B,A+1,B+1});
	}
	WakeMesh->CreateMeshSection(0,Points,Faces,{}, {},Colours,{},false);
}

// Trodden earth around the hearth at Alder Hollow, with a paved heart and a
// worn line to every door. Grass reads the same AlderWear function.
void ADBWorld::LayAlderYard()
{
	if(!Stops.IsValidIndex(AlderStop)) return;
	const FVector Site=Stops[AlderStop].Position;
	auto* Yard=NewObject<UProceduralMeshComponent>(this);
	Yard->SetupAttachment(RootComponent);
	Yard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Yard->SetCastShadow(false);
	Yard->SetCullDistance(13500);
	Yard->RegisterComponent();
	auto Section=[&](int Id,double Low,double High,double Across,double Step,double Lift,bool Stone,UMaterialInterface* Material)
	{
		if(!Material) return;
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		const int NX=FMath::CeilToInt((High-Low)/Step),NY=FMath::CeilToInt(2.*Across/Step);
		TArray<uint8> Laid;
		for(int X=0;X<=NX;++X) for(int Y=0;Y<=NY;++Y)
		{
			const FVector2D Local(Low+X*Step,-Across+Y*Step);
			FVector P=Site+FVector(Local.X,Local.Y,0.);
			const double Grit=FMath::PerlinNoise2D(FVector2D(P)*.037),Patch=FMath::PerlinNoise2D(FVector2D(P)*.006);
			const double Wear=AlderWear(Local);
			P.Z=Elevation(P.X,P.Y)+Lift+(Stone ? 0. : .9*Grit);
			Points.Add(P-Site);
			Normals.Add(FVector(Elevation(P.X-60.,P.Y)-Elevation(P.X+60.,P.Y),Elevation(P.X,P.Y-60.)-Elevation(P.X,P.Y+60.),120.).GetSafeNormal());
			Tangents.Add(FProcMeshTangent(1.f,0.f,0.f));
			// Keep these numbers small. Map coordinates are stored in 16 bits and
			// smear into stripes when they start at the world origin.
			UV.Add(Local/(Stone ? 300. : 273.));
			// M_Cart: damp soil, grassy shoulder, loose stones, coverage.
			Colours.Add(Stone ? FColor::White : FColor(DBWaters::Channel(.16+.34*Patch+.14*Grit),DBWaters::Channel(1.15-1.5*Wear),
				DBWaters::Channel(.16+.7*Grit),DBWaters::Channel(.10+.62*Wear+.16*Grit)));
			const double Ragged=(Local-AlderHearth).Size()+92.*Patch+64.*Grit;
			Laid.Add(Stone ? Ragged<590. : Wear>.02);
		}
		for(int X=0;X<NX;++X) for(int Y=0;Y<NY;++Y)
		{
			const int A=X*(NY+1)+Y,B=A+NY+1;
			const int Count=Laid[A]+Laid[A+1]+Laid[B]+Laid[B+1];
			if(Count<(Stone ? 4 : 1)) continue;
			Faces.Append({A,A+1,B,B,A+1,B+1});
		}
		Yard->CreateMeshSection(Id,Points,Faces,Normals,UV,Colours,Tangents,false);
		Yard->SetMaterial(Id,Material);
	};
	Yard->SetWorldLocation(Site);
	Section(0,-1500.,6200.,2500.,34.,1.7,false,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart")));
	Section(1,AlderHearth.X-760.,AlderHearth.X+760.,760.,38.,3.4,true,DBAssets::Material(TEXT("cobblestone")));
}

// Mud and straw trodden over the cobbles of Hearthhaven's square, as in
// Hearthhaven Training Square. The paving belongs to the saved map, so feel for
// its real height and leave steps, wells and walls clean.
void ADBWorld::LayMarketEarth()
{
	if(DBHaven::Ready()) return; // the new ground brings its own mud
	auto* Material=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart"));
	if(!Material) return;
	const FVector Square(225474.,23718.,6866.);
	constexpr double Half=2600.,Step=52.; // Cuts steps span both halves
	constexpr int Cuts=100;
	TArray<FVector> Points,Normals;
	TArray<FVector2D> UV;
	TArray<FColor> Colours;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Faces;
	TArray<uint8> Laid;
	FCollisionQueryParams Query(NAME_None,true);
	for(int X=0;X<=Cuts;++X) for(int Y=0;Y<=Cuts;++Y)
	{
		const FVector2D Local(X*Step-Half,Y*Step-Half);
		const FVector P=Square+FVector(Local.X,Local.Y,0.);
		FHitResult Hit;
		const bool Flat=GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,70),P-FVector(0,0,70),ECC_Visibility,Query)
			&& Hit.ImpactNormal.Z>.985 && FMath::Abs(Hit.ImpactPoint.Z-Square.Z)<45.;
		const double Broad=FMath::PerlinNoise2D(Local*.0023+FVector2D(7.3,2.1)),Grit=FMath::PerlinNoise2D(Local*.021);
		// Two crossing ways through the square carry the most mud.
		const double Way=FMath::Min(FMath::Abs(Local.Y+190.*FMath::Sin(Local.X*.0013)),FMath::Abs(Local.X-300.+220.*FMath::Sin(Local.Y*.0017)));
		const double Rim=1.-FMath::SmoothStep(1900.,Half,Local.Size());
		const double Mud=Rim*FMath::Clamp(.30*(1.-FMath::SmoothStep(110.,420.,Way))+1.15*FMath::SmoothStep(.02,.55,Broad)+.22*Grit-.04,0.,.80);
		Points.Add(FVector(Local.X,Local.Y,(Flat ? Hit.ImpactPoint.Z-Square.Z : 0.)+.8));
		Normals.Add(FVector::UpVector);
		Tangents.Add(FProcMeshTangent(1.f,0.f,0.f));
		UV.Add(Local/273.);
		Colours.Add(FColor(DBWaters::Channel(.22+.3*Broad+.14*Grit),0,DBWaters::Channel(.25+.6*Grit),DBWaters::Channel(Mud)));
		Laid.Add(Flat ? (Mud>.02 ? 2 : 1) : 0);
	}
	for(int X=0;X<Cuts;++X) for(int Y=0;Y<Cuts;++Y)
	{
		const int A=X*(Cuts+1)+Y,B=A+Cuts+1;
		if(!Laid[A] || !Laid[A+1] || !Laid[B] || !Laid[B+1]) continue;
		if(Laid[A]+Laid[A+1]+Laid[B]+Laid[B+1]==4) continue;
		// Never drape a sheet over a kerb.
		const double Low=FMath::Min(FMath::Min(Points[A].Z,Points[A+1].Z),FMath::Min(Points[B].Z,Points[B+1].Z));
		const double High=FMath::Max(FMath::Max(Points[A].Z,Points[A+1].Z),FMath::Max(Points[B].Z,Points[B+1].Z));
		if(High-Low>4.) continue;
		Faces.Append({A,A+1,B,B,A+1,B+1});
	}
	UE_LOG(LogTemp,Display,TEXT("Market earth triangles=%d"),Faces.Num()/3);
	if(Faces.IsEmpty()) return;
	auto* Earth=NewObject<UProceduralMeshComponent>(this);
	Earth->SetupAttachment(RootComponent);
	Earth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Earth->SetCastShadow(false);
	Earth->SetCullDistance(13500);
	Earth->RegisterComponent();
	Earth->SetWorldLocation(Square);
	Earth->CreateMeshSection(0,Points,Faces,Normals,UV,Colours,Tangents,false);
	Earth->SetMaterial(0,Material);
}
