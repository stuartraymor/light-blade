// The river through Rivers Bend, the gorge around Ironridge, the cleft at Frostmere and Alder Hollow's stream:
// rock faces, falling water, bridges to walk on, and edges that hold people back. Places come from
// SourceAssets/world/gorge.json, written by tools/pack_gorge.py from the same land as height.png.
#include "World/DBWorld.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "Json.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "World/DBFrontierLayout.h"

using namespace DBFrontier;

namespace DBGorge
{
	constexpr double CellSize=3200.;
	constexpr double Sheer=1.2;       // rise over run. Nobody walks onto ground steeper than this near a cliff
	constexpr double Drop=160.;       // nor steps down further than this at once
	constexpr double Aloft=150.;      // someone this far under a deck is below the bridge, not on it

	FVector Read(const TSharedPtr<FJsonValue>& Entry)
	{
		const auto& A=Entry->AsArray();
		return FVector(A[0]->AsNumber(),A[1]->AsNumber(),A[2]->AsNumber());
	}
	FIntPoint Square(const FVector& P)
	{
		return FIntPoint(FMath::FloorToInt(P.X/CellSize),FMath::FloorToInt(P.Y/CellSize));
	}
}

double ADBWorld::FDeck::Floor(double Along) const
{
	const double T=FMath::Clamp(Along/Length,0.,1.);
	return FMath::Lerp(StartZ,EndZ,T)+4.*Crown*T*(1.-T);
}

const ADBWorld::FDeck* ADBWorld::DeckAt(const FVector& P,double Margin,double& Along,double& Across) const
{
	for(const FDeck& D:Decks)
	{
		const FVector2D Offset(P.X-D.Start.X,P.Y-D.Start.Y);
		Along=Offset|D.Way;
		Across=Offset|FVector2D(-D.Way.Y,D.Way.X);
		if(Along>=-D.Apron && Along<=D.Length+D.Apron && FMath::Abs(Across)<=D.Half+Margin) return &D;
	}
	return nullptr;
}

// Uphill direction times steepness, measured over two metres.
FVector2D ADBWorld::Incline(const FVector& P) const
{
	return FVector2D(Elevation(P.X+100.,P.Y)-Elevation(P.X-100.,P.Y),Elevation(P.X,P.Y+100.)-Elevation(P.X,P.Y-100.))/200.;
}

bool ADBWorld::NearCliff(const FVector& P) const
{
	return CliffCells.Contains(DBGorge::Square(P));
}

// Is this a place where a boulder or a post would hang over an edge, or stand in a bridge's way?
bool ADBWorld::OnBrink(const FVector& P,double Reach) const
{
	double Along,Across;
	if(DeckAt(P,Reach+300.,Along,Across)) return true;
	if(!NearCliff(P)) return false;
	double Low=P.Z,High=P.Z;
	for(int K=0;K<8;++K)
	{
		const double A=K*UE_DOUBLE_PI/4., Z=Elevation(P.X+Reach*FMath::Cos(A),P.Y+Reach*FMath::Sin(A));
		Low=FMath::Min(Low,Z); High=FMath::Max(High,Z);
	}
	return High-Low>450.;
}

// The last word on a step. Bridges carry whoever is on them and keep them between the rails. A cliff edge
// turns a step along the rim. P comes in at its new height and may be changed. False means stay put.
bool ADBWorld::HoldEdge(const FVector& From,FVector& P) const
{
	using namespace DBGorge;
	if(Decks.IsEmpty() && CliffCells.IsEmpty()) return true;
	double Along,Across;
	const FDeck* Deck=DeckAt(From,40.,Along,Across);
	if(Deck && FMath::Abs(From.Z-Deck->Floor(Along))<110.)
	{
		const FVector2D Offset(P.X-Deck->Start.X,P.Y-Deck->Start.Y), Left(-Deck->Way.Y,Deck->Way.X);
		const double Next=Offset|Deck->Way, Side=Offset|Left;
		if(Next>=-Deck->Apron && Next<=Deck->Length+Deck->Apron)
		{
			const FVector2D Spot=FVector2D(Deck->Start)+Deck->Way*Next+Left*FMath::Clamp(Side,-Deck->Half,Deck->Half);
			P=FVector(Spot.X,Spot.Y,Deck->Floor(Next));
			if(Next<0. || Next>Deck->Length) P.Z=FMath::Max(P.Z,Elevation(P.X,P.Y));   // the bank may rise beside the deck's end
			return true;
		}
	}
	else if((Deck=DeckAt(P,0.,Along,Across))!=nullptr)
	{
		const double Planks=Deck->Floor(Along);
		if(From.Z>Planks-Aloft)
		{
			P.Z=Along<0. || Along>Deck->Length ? FMath::Max(Planks,Elevation(P.X,P.Y)) : Planks;
			return true;
		}
	}
	if(!NearCliff(P)) return true;
	// A floor or a stair above the ground is somebody's building, not the rock.
	if(P.Z>Elevation(P.X,P.Y)+30.) return From.Z-P.Z<Drop;
	const FVector2D Rise=Incline(P);
	if(Rise.SizeSquared()<Sheer*Sheer && From.Z-P.Z<Drop) return true;
	// Someone already on the rock, from an old save or a push, may always leave it.
	if(Incline(From).SizeSquared()>=Sheer*Sheer) return true;
	const FVector2D Face=Rise.GetSafeNormal(), Step(P.X-From.X,P.Y-From.Y);
	const FVector2D Slide=Step-Face*(Step|Face);
	FVector Q(From.X+Slide.X,From.Y+Slide.Y,0.);
	Q.Z=Elevation(Q.X,Q.Y);
	if(FMath::Abs(Q.Z-From.Z)>48. || Incline(Q).SizeSquared()>=Sheer*Sheer) return false;
	P=Q;
	return true;
}

// Saves from before the gorge can wake in the river or halfway down a wall.
bool ADBWorld::RecoverGorge(FVector& Position) const
{
	double Along,Across;
	if(!NearCliff(Position) || DeckAt(Position,60.,Along,Across)) return false;
	FVector P=Position;
	P.Z=Elevation(P.X,P.Y);
	const FStop* Near=nullptr;
	double Best=FMath::Square(30000.);
	for(const FStop& Site:Stops)
	{
		const double D=FVector::DistSquared2D(Site.Position,P);
		if(D<Best){ Best=D; Near=&Site; }
	}
	if(!Near || (Incline(P).SizeSquared()<DBGorge::Sheer*DBGorge::Sheer && P.Z>Near->Position.Z-1300.)) return false;
	UE_LOG(LogTemp,Display,TEXT("Recovered gorge position %s at %s"),*Position.ToString(),*Near->Label);
	Position=Near->Position;
	Position.Z=Elevation(Position.X,Position.Y);
	return true;
}

// Reads the bridges and cliff edges. Must come before anything is placed along roads or around towns.
void ADBWorld::ReadGorges()
{
	Decks.Reset(); CliffCells.Reset(); GorgePlan.Reset();
	FString Raw;
	const FString File=FPaths::ProjectDir()/TEXT("SourceAssets/world/gorge.json");
	if(!FFileHelper::LoadFileToString(Raw,*File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),GorgePlan) || !GorgePlan)
	{
		UE_LOG(LogTemp,Warning,TEXT("No gorge.json: cliffs and new bridges are left out"));
		GorgePlan.Reset();
		return;
	}
	for(const auto& Entry:GorgePlan->GetArrayField(TEXT("cells")))
	{
		const auto& A=Entry->AsArray();
		CliffCells.Add(FIntPoint(int32(A[0]->AsNumber()),int32(A[1]->AsNumber())));
	}
	for(const auto& Entry:GorgePlan->GetArrayField(TEXT("bridges")))
	{
		const auto& B=*Entry->AsObject();
		const FVector A=DBGorge::Read(B.TryGetField(TEXT("start"))), E=DBGorge::Read(B.TryGetField(TEXT("end")));
		FDeck D;
		D.Start=A; D.StartZ=A.Z; D.EndZ=E.Z;
		D.Way=FVector2D(E-A).GetSafeNormal();
		D.Length=FVector::Dist2D(A,E);
		D.Half=B.GetNumberField(TEXT("half_walk"));
		D.Crown=B.GetNumberField(TEXT("crown"));
		D.Apron=B.GetNumberField(TEXT("apron"));
		Decks.Add(D);
	}
}

void ADBWorld::BuildGorges(const TSharedPtr<FJsonObject>& Data)
{
	using namespace DBGorge;
	if(!GorgePlan) return;
	int32 Missing=0,Shown=0;
	auto Put=[&](const FString& Model,const FVector& At,double Yaw,bool Shadow,double Far)
	{
		auto& Mesh=Kit.FindOrAdd(TEXT("Gorge/")+Model);
		if(!Mesh) Mesh=DBAssets::Find<UStaticMesh>(TEXT("World/Gorge/")+Model+TEXT("/StaticMeshes/")+Model);
		if(!Mesh){ ++Missing; return false; }
		auto* Item=NewObject<UStaticMeshComponent>(this);
		Item->SetupAttachment(RootComponent);
		Item->SetStaticMesh(Mesh);
		Item->SetRelativeTransform(FTransform(FRotator(0,Yaw,0),At).GetRelativeTransform(GetActorTransform()));
		Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Item->SetCanEverAffectNavigation(false);
		Item->SetCastShadow(Shadow);
		Item->SetCullDistance(Far);
		Item->RegisterComponent();
		++Shown;
		return true;
	};
	for(const auto& Entry:GorgePlan->GetArrayField(TEXT("cliffs")))
	{
		const auto& C=*Entry->AsObject();
		Put(C.GetStringField(TEXT("mesh")),Read(C.TryGetField(TEXT("at"))),0.,true,220000.);
	}
	for(const auto& Entry:GorgePlan->GetArrayField(TEXT("falls")))
	{
		const auto& C=*Entry->AsObject();
		Put(C.GetStringField(TEXT("mesh")),Read(C.TryGetField(TEXT("at"))),C.GetNumberField(TEXT("yaw")),C.GetStringField(TEXT("kind"))==TEXT("ice"),220000.);
	}
	int32 Next=0;
	for(const auto& Entry:GorgePlan->GetArrayField(TEXT("bridges")))
	{
		const auto& B=*Entry->AsObject();
		const FDeck& D=Decks[Next++];
		const double Yaw=B.GetNumberField(TEXT("yaw"));
		const FVector Left(-D.Way.Y,D.Way.X,0.);
		auto Along=[&](double S){ return FVector(D.Start.X+D.Way.X*S,D.Start.Y+D.Way.Y*S,D.Floor(S)); };
		if(!Put(B.GetStringField(TEXT("mesh")),D.Start,Yaw,true,90000.))
		{
			// Plain planks, so that the way across is never invisible.
			const int Parts=FMath::CeilToInt(D.Length/400.);
			for(int K=0;K<Parts;++K)
			{
				const FVector P=Along(D.Length*K/Parts), Q=Along(D.Length*(K+1)/Parts), Middle=(P+Q)*.5;
				const FRotator Turn=(Q-P).Rotation();
				Landmark(TEXT("Cube"),Middle-FVector(0,0,24),Turn.Yaw,FVector((Q-P).Size()/100.+.02,D.Half/50.+.6,.22),false,TEXT("cobblestone"),Turn.Pitch);
			}
		}
		for(const auto& Lamp:B.GetArrayField(TEXT("lamps"))) StreetLight(Read(Lamp));
		if(B.GetStringField(TEXT("kind"))==TEXT("rope")) continue;
		// The walls run on past the banks. Boxes stop people there; on the span itself HoldEdge does.
		for(const double S:{-160.,D.Length+160.}) for(const int Side:{-1,1})
		{
			auto* Wall=NewObject<UBoxComponent>(this);
			Wall->SetupAttachment(RootComponent);
			const FVector Middle=Along(S)+Left*(Side*(D.Half+45.))+FVector(0,0,60.);
			Wall->SetRelativeTransform(FTransform(FRotator(0,Yaw,0),Middle).GetRelativeTransform(GetActorTransform()));
			Wall->InitBoxExtent(FVector(158.,24.,75.));
			Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
			Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
			Wall->SetGenerateOverlapEvents(false);
			Wall->SetCanEverAffectNavigation(false);
			Wall->RegisterComponent();
		}
	}
	// Broken stone along the new banks, outside the walls and clear of every bridge and road.
	FRandomStream Stones(90417);
	int32 Rocks=0;
	const auto& Rivers=Data->GetObjectField(TEXT("rivers"));
	for(const TCHAR* Name:{TEXT("Bend"),TEXT("Alder Water")})
	{
		const TSharedPtr<FJsonObject>* River=nullptr;
		if(!Rivers->TryGetObjectField(Name,River)) continue;
		const auto& Path=(*River)->GetArrayField(TEXT("points"));
		const auto& Widths=(*River)->GetArrayField(TEXT("half_width"));
		for(int I=1;I<Path.Num();++I)
		{
			const FVector A=Read(Path[I-1]),B=Read(Path[I]);
			const FVector Way=(B-A).GetSafeNormal2D(), Out(-Way.Y,Way.X,0.);
			for(int K=0;K<3;++K)
			{
				const double T=Stones.FRand(), Side=Stones.FRand()<.5f ? -1. : 1., Off=Stones.FRandRange(-160.f,140.f), Turn=Stones.FRandRange(0.f,360.f);
				const double Size=.45+1.5*FMath::Pow(Stones.FRand(),3.f);
				const int Kind=Stones.RandRange(0,3);
				// Stones gather: a slow wave along the bank decides where they lie thick.
				if(FMath::PerlinNoise1D(float((I+T)*.33+Side*40.))<-.05f) continue;
				FVector P=FMath::Lerp(A,B,T)+Out*Side*(Widths[I]->AsNumber()+Off);
				P.Z=Elevation(P.X,P.Y);
				double S,X;
				if(DeckAt(P,900.,S,X) || RoadMask[Index(P.X,P.Y)]>40 || InTown(P) || InRuins(P)) continue;
				Place(Kind==0 ? TEXT("boulder_01") : Kind==1 ? TEXT("rock_moss_set_02") : TEXT("rock_moss_set_01"),TEXT("Sphere"),FVector(90,90,60),
					FTransform(FRotator(0,Turn,0),P-FVector(0,0,16.*Size),FVector(Kind==0 ? Size*.8 : Size)),12000.f);
				++Rocks;
			}
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Gorges models=%d missing=%d bridges=%d cells=%d bank stones=%d"),Shown,Missing,Decks.Num(),CliffCells.Num(),Rocks);
	GorgePlan.Reset();
}
