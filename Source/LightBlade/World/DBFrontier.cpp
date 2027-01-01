#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "World/DBSplitRails.h"
#include "Settlement/DBTownsfolk.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Engine/World.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Json.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

using namespace DBFrontier;

namespace
{
	FVector ReadPoint(const TArray<TSharedPtr<FJsonValue>>& A)
	{
		return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber());
	}

	// Beyond the 4.03 km playable boundary the imported landscape falls
	// away to snow peaks 10–16 km east of Blackthorn. Span the empty basin
	// with two lower wooded spurs. All dimensions in this survey are metres.
	void EasternFoothills(ADBWorld& Land)
	{
		auto* Paint=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint"));
		if(!Paint) return;
		TArray<FVector> Points,Normals;
		TArray<int32> Faces;
		TArray<FColor> Colours;
		auto Vertex=[&](const FVector& Point,const FVector& Normal,FColor Colour)
		{
			Points.Add(Point*100.);
			Normals.Add(Normal);
			Colours.Add(Colour);
		};
		FRandomStream Seed(925716);
		int Trees=0;
		for(int Ridge=0;Ridge<2;++Ridge)
		{
			const bool Far=Ridge==1;
			// The long undulations are cross-cut by shorter gullies. The
			// distant slate ridge catches more sky than the wooded spur.
			auto Crest=[Far,Ridge](double Y)
			{
				const double U=Y+1200.;
				const double X=Far ? 8520.+503.*FMath::Sin(U*.00084) : 5480.+260.*FMath::Cos(U*.0019);
				const double Valley=FMath::Sin(U*(Far ? .00167 : .00243)+(Far ? -.53 : 1.33));
				const double Fold=FMath::Sin(U*(Far ? .00419 : .00577)+(Far ? 1.17 : .64));
				const double Erosion=FMath::PerlinNoise1D(U*.011+Ridge*3.76);
				const double Rise=Far ? 655.+65.*Valley+31.*Fold+24.*Erosion :
					259.+53.*Valley+24.*Fold+13.*Erosion;
				const double Taper=1.-FMath::SmoothStep(7700.,11300.,FMath::Abs(U));
				return FVector(X,Y,FMath::Lerp(-190.,Rise,Taper));
			};
			const double Stride=Far ? 44. : 25.;
			const double Depth=Far ? 1490. : 898.;
			const FColor Rim=Far ? FColor(44,56,61) : FColor(12,21,17);
			const FColor Face=Far ? FColor(31,40,44) : FColor(18,29,22);
			const FColor Foot=Far ? FColor(57,68,74) : FColor(37,47,45);
			int Last=-1;
			FVector Previous=FVector::ZeroVector;
			for(double Y=-12500.;Y<=10100.+Stride;Y+=Stride)
			{
				const FVector Top=Crest(Y);
				const FVector Along=(Crest(Y+Stride)-Crest(Y-Stride)).GetSafeNormal();
				const FVector Normal=(Along^FVector(-1.,0.,Far ? -.56 : -.39)).GetSafeNormal();
				const double Root=FMath::Min(-175.,Top.Z-50.);
				const double Shelf=.58+.16*FMath::Sin(Y*.0071);
				const int I=Points.Num();
				Vertex(FVector(Top.X-Depth,Y,Root),Normal,Foot);
				Vertex(FVector(Top.X-Depth*.35,Y,FMath::Lerp(Root,Top.Z,Shelf)),Normal,Face);
				Vertex(Top,Normal,Rim);
				Vertex(FVector(Top.X+Depth*.64,Y,Root),FVector::UpVector,Face);
				if(Last>=0)
				{
					for(int K=0;K<3;++K)
					{
						const int A=Last+K,B=I+K;
						Faces.Append({A,A+1,B,B,A+1,B+1});
					}
					// Sparse windbreaks only along the nearer crest. A tree is
					// roughly 4–7 pixels high from the lantern road. Solid
					// tapered limbs avoid alpha shimmer and shadow draws.
					const double Shelter=FMath::PerlinNoise1D(Y*.0048)+.32*FMath::Sin(Y*.021);
					if(!Far && Top.Z>90. && Shelter>-.11 && FMath::Abs(Y+1200.)<5500.)
					for(int J=0;J<3;++J)
					{
						if(Seed.FRand()>.61+Shelter*.46) continue;
						const FVector P=FMath::Lerp(Previous,Top,(J+Seed.FRand())/3.)-FVector(0,0,3.);
						const double Height=Seed.FRandRange(14,29)*(.94+.19*Shelter);
						const double Width=Height*Seed.FRandRange(.17f,.32f);
						const FVector Spine(0.,Seed.FRandRange(-2.8f,1.5f),Height);
						const FVector Side=Along*Width;
						for(int L=0;L<3;++L)
						{
							const FVector Base=P+Spine*(.27*L);
							const FVector Radius=Side*(1.-.25*L);
							const int B=Points.Num();
							Vertex(Base-Radius,Normal,FColor(6,12,10));
							Vertex(Base+Spine*(.52-.03*L),Normal,FColor(14,23,20));
							Vertex(Base+Radius,Normal,FColor(8,15,12));
							Faces.Append({B,B+1,B+2});
						}
						++Trees;
					}
				}
				Previous=Top;
				Last=I;
			}
		}
		auto* Slopes=NewObject<UProceduralMeshComponent>(&Land);
		Slopes->SetupAttachment(Land.GetRootComponent());
		Slopes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slopes->SetCanEverAffectNavigation(false);
		Slopes->SetCastShadow(false);
		Slopes->CreateMeshSection(0,Points,Faces,Normals,TArray<FVector2D>(),Colours,TArray<FProcMeshTangent>(),false);
		Slopes->SetMaterial(0,Paint);
		Slopes->RegisterComponent();
		UE_LOG(LogTemp,Display,TEXT("Eastern foothills trees=%d triangles=%d"),Trees,Faces.Num()/3);
	}

	void LayCartway(ADBWorld& Land,const FCartway& Lane)
	{
		if (!Land.Stops.IsValidIndex(Lane.Stop)) return;
		const auto& Site=Land.Stops[Lane.Stop];
		const FRotator Facing(0,Site.Yaw,0);
		const FVector Forward=Facing.Vector();
		const FVector Right(-Forward.Y,Forward.X,0);
		auto* Track=NewObject<UProceduralMeshComponent>(&Land);
		Track->SetupAttachment(Land.GetRootComponent());
		Track->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Track->SetCastShadow(false);
		Track->SetCullDistance(13500);
		Track->RegisterComponent();
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Triangles;
		TArray<FColor> Colours;
		auto Channel=[](double Value) { return static_cast<uint8>(FMath::RoundToInt(255.*FMath::Clamp(Value,0.,1.))); };
		// M_Cart clips at .34. Keep the broad shoulders close to the threshold
		// so individual stones in the texture break up the transition to soil.
		FRandomStream Scatter(34891+Lane.Stop);
		UMaterialInterface* Surface=Lane.Stop==26 ?
			DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_HollowCart")) : nullptr;
		// HollowCart's green channel resolves to scanned forest litter. Carry
		// it under the ferns and old oak roots, in the same draw as the ruts.
		// The wider spacing starts outside the existing 20 strips on each side.
		FRandomStream Bedding(81739);
		const int Half=Surface ? 42 : 20, Stride=2*Half+1;
		const int Length=FMath::CeilToInt((Lane.End-Lane.Start)/12.);
		const bool NativeTrail=Lane.Stop==22 || Lane.Stop==26;
		const int Budget=(Length+1)*(Stride+10);
		Points.Reserve(Budget);
		Normals.Reserve(Budget);
		UV.Reserve(Budget);
		Colours.Reserve(Budget);
		Tangents.Reserve(Budget);
		Triangles.Reserve(6*Budget);
		for (int I=0;I<=Length;++I)
		{
			const double X=FMath::Lerp(Lane.Start,Lane.End,double(I)/Length);
			const double Fade=Lane.Fade(X);
			const double Centre=Lane.Centre(X);
			const double Scale=Lane.Width(X);
			const double Gauge=76.+10.*FMath::PerlinNoise1D(X*.005);
			for (int Strip=-Half;Strip<=Half;++Strip)
			{
				const bool Outside=FMath::Abs(Strip)>20;
				FRandomStream& Noise=Outside ? Bedding : Scatter;
				const double Lateral=Outside ? FMath::Sign(Strip)*(240.+(FMath::Abs(Strip)-20)*33.) : Strip*12.;
				const double Y=Lateral+Noise.FRandRange(-2.5f,2.5f);
				FVector P=Site.Position+Forward*(X+Noise.FRandRange(-2.5f,2.5f))+Right*(Y*Scale+Centre);
				const FVector2D Tile=FVector2D(P);
				const double Patch=FMath::PerlinNoise2D(Tile*.006);
				const double Grit=FMath::PerlinNoise2D(Tile*.037);
				const double Distance=FMath::Abs(Y);
				const double Rut=1.-FMath::SmoothStep(5.,48.,FMath::Abs(Distance-Gauge+9.*Patch));
				const double Shoulder=FMath::SmoothStep(90.,204.,Distance+41.*Patch);
				const double Fray=1.-FMath::SmoothStep(186.,235.,Distance);
				const double Footfall=Lane.Stop==26 ?
					.054*(1.-FMath::SmoothStep(29.,66.,Distance))+
					.023*FMath::SmoothStep(84.,130.,Distance)*(1.-FMath::SmoothStep(135.,196.,Distance)) : 0.;
				const double Wear=Footfall+.392+.33*Rut-.15*Shoulder+.14*Patch+.16*Grit+Noise.FRandRange(-.094f,.094f);
				// M_Cart RGBA: dampness, shoulder soil, loose stones, coverage.
				const double Damp=.12+Rut*(.61+.46*Patch)+.23*Patch+.12*Grit;
				double Coverage=Wear*Fray;
				if(Surface && Distance>135.)
				{
					// Expose the landscape in broken pockets towards the outer
					// edge, preserving the original road centre and lantern pools.
					const double Drift=FMath::PerlinNoise2D(Tile*.0019);
					const double Bank=FMath::SmoothStep(135.,212.,Distance);
					const double Rim=1.-FMath::SmoothStep(460.+Drift*220.,935.,Distance);
					Coverage=FMath::Lerp(Coverage,(.61+.22*Drift+.17*Patch+.13*Grit)*Rim,Bank);
				}
				Colours.Add(FColor(Channel(Damp),Channel(Shoulder),0,Channel(Coverage*Fade)));
				P.Z=Land.Elevation(P.X,P.Y)+1.65+(1.-Rut)*(1.-Shoulder)*2.1+.86*Grit;
				Points.Add(P);
				UV.Add((Tile-FVector2D(Site.Position)+FVector2D(16.*Patch,12.*FMath::PerlinNoise2D(Tile*.004)))/273.);
			}
		}
		// M_Cart multiplies the interpolated alpha by (.79 + .65 * red)
		// before clipping at .34. Even white gravel cannot reveal a triangle
		// whose three vertices are below 60/255. Retain the full grid for
		// the derivative calculation below, including rejected neighbours.
		auto RoadFace=[&](int A,int B,int C)
		{
			if(NativeTrail && FMath::Max3(Colours[A].A,Colours[B].A,Colours[C].A)<60) return;
			Triangles.Append({A,B,C});
		};
		for(int Row=0;Row<Length;++Row) for(int Col=0;Col<Stride-1;++Col)
		{
			const int A=Row*Stride+Col,B=A+Stride;
			RoadFace(A,A+1,B);
			RoadFace(B,A+1,B+1);
		}
		// Derive normals from the crown and depressed wheel lines, keeping the
		// texture's tangent aligned to world X even on a steep cross-slope.
		auto AddNormal=[&](const FVector& N)
		{
			Normals.Add(N);
			Tangents.Add(FProcMeshTangent(FVector(N.Z,0,-N.X).GetSafeNormal(),false));
		};
		for (int A=0;A<Points.Num();++A)
		{
			const FVector Along=Points[A/Stride==Length ? A : A+Stride]-Points[A<Stride ? A : A-Stride];
			const FVector Across=Points[A%Stride==Stride-1 ? A : A+1]-Points[A%Stride==0 ? A : A-1];
			AddNormal((Along^Across).GetSafeNormal());
		}
		// Gravel washed out of the wheel lines collects in small, uneven fans.
		// Embed their rims in the landscape and batch with the road material.
		for (double X=Lane.Start+260.;X<Lane.End-260.;X+=Scatter.FRandRange(55.f,186.f))
		{
			const double Side=Scatter.FRand()>.5f ? 1. : -1.;
			const double Offset=Side*Scatter.FRandRange(118.f,213.f)*Lane.Width(X);
			const FVector Fan=Site.Position+Forward*X+Right*(Lane.Centre(X)+Offset);
			const int Count=Scatter.RandRange(3,10);
			for (int K=0;K<Count;++K)
			{
				FVector P=Fan+Forward*Scatter.FRandRange(-33.f,33.f)+Right*Scatter.FRandRange(-17.f,17.f);
				P.Z=Land.Elevation(P.X,P.Y);
				const double Size=Scatter.FRandRange(2.f,8.f);
				const FVector2D Tile(Scatter.FRand(),Scatter.FRand());
				const int Peak=Points.Num();
				Points.Add(P+FVector(0,0,Size*.55+1.));
				UV.Add(Tile);
				Colours.Add(FColor(8,255,255,255));
				AddNormal(FVector::UpVector);
				const double Twist=Scatter.FRand()*2.*PI;
				for (int J=0;J<6;++J)
				{
					const double Angle=Twist+J*PI/3.+Scatter.FRandRange(-.18f,.18f);
					const FVector Dir(FMath::Cos(Angle),FMath::Sin(Angle),0);
					const FVector Rim=Dir*Size*Scatter.FRandRange(.73f,1.21f);
					Points.Add(P+Rim-FVector(0,0,1.5));
					UV.Add(Tile+FVector2D(Rim)/273.);
					Colours.Add(FColor(69,255,255,255));
					AddNormal((Dir+FVector::UpVector*.43).GetSafeNormal());
					Triangles.Append({Peak,Peak+1+(J+1)%6,Peak+1+J});
				}
			}
		}
		Track->CreateMeshSection(0,Points,Triangles,Normals,UV,Colours,Tangents,false);
		Track->SetMaterial(0,Surface ? Surface : DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Cart")));
	}
}

void ADBWorld::BuildFrontier()
{
	const FString Dir=FPaths::ProjectDir()/TEXT("SourceAssets/world");
	FImage Image;
	auto Load = [&](const TCHAR* File, bool Height)
	{
		if (!FImageUtils::LoadImage(*(Dir/File),Image) || Image.SizeX!=RasterSide || Image.SizeY!=RasterSide ||
		    Image.Format!=(Height ? ERawImageFormat::G16 : ERawImageFormat::G8))
			UE_LOG(LogTemp,Fatal,TEXT("Invalid world raster %s"), File);
	};
	Load(TEXT("height.png"),true);
	Heights.Append(Image.AsG16().GetData(),RasterSide*RasterSide);
	Load(TEXT("trees.png"),false);
	ForestMask.Append(Image.AsG8().GetData(),RasterSide*RasterSide);
	Load(TEXT("mask_Road.png"),false);
	RoadMask.Append(Image.AsG8().GetData(),RasterSide*RasterSide);
	Load(TEXT("mask_Snow.png"),false);
	SnowMask.Append(Image.AsG8().GetData(),RasterSide*RasterSide);

	FString Raw;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Raw,*(Dir/TEXT("world.json"))) ||
	    !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Data))
		UE_LOG(LogTemp,Fatal,TEXT("Cannot read Light Blade world.json"));
	const auto& Sites=Data->GetObjectField(TEXT("sites"));
	Stops.Add({TEXT("Hearthhaven"),FVector(223174,23018,6872),12});
	Stops.Add({TEXT("Sunfield Meadows"),FVector(218274,23718,0),180});
	Stops.Add({TEXT("Lanternwood Trail"),FVector(242000,48800,0),40});
	for (const auto& Pair:Sites->Values)
	{
		if (Pair.Key==TEXT("Hearthhaven")) continue;
		const FVector P=ReadPoint(Pair.Value->AsObject()->GetArrayField(TEXT("centre")));
		Stops.Add({FName::NameToDisplayString(FString(FStringView(Pair.Key)),false),P,0});
	}
	for (int I=1;I<Stops.Num();++I)
	{
		FVector& P=Stops[I].Position;
		P.Z=Elevation(P.X,P.Y);
	}
	ReadGorges();
	LayWaters(Data);
	// Choose a buildable clearing on the actual heightfield, outside the original hunts.
	auto Village=[&](const TCHAR* Label,FVector Anchor)
	{
		FVector Best=Anchor;
		double Score=TNumericLimits<double>::Max();
		for (int X=-9;X<=9;++X) for (int Y=-9;Y<=9;++Y)
		{
			FVector C=Anchor+FVector(X*950,Y*950,0);
			C.Z=Elevation(C.X,C.Y);
			double Cost=FMath::Abs(X)+FMath::Abs(Y);
			for (int A=-3;A<=3;++A) for (int B=-3;B<=3;++B)
				Cost+=FMath::Abs(C.Z-Elevation(C.X+A*900,C.Y+B*900));
			if (Cost<Score){Best=C;Score=Cost;}
		}
		Best.X-=1750; Best.Z=Elevation(Best.X,Best.Y);
		Stops.Add({Label,Best,0});
	};
	Village(TEXT("Alder Hollow"),FVector(224000,64500,0));
	// Frostmere's street extends 100 m east, beyond the village finder's
	// 27 m sampling radius. The old site fell 25.5 m before the hall.
	// This surveyed shelf stays north of the shrine and follows the baked
	// landscape from the lodge through the gate to the far court.
	Stops.Add({TEXT("Frostmere"),FVector(-326600,-222200,Elevation(-326600,-222200)),0});
	Crossings(Data);
	BuildGorges(Data);
	Village(TEXT("Blighted Court"),FVector(326000,316000,0));
	Village(TEXT("Whisperfang"),FVector(115000,260000,0));
	// A quiet overlook. Find a gentle descent towards a lower basin with
	// another ridge behind it. Use fixed samples so travel is repeatable.
	FStop Vale{TEXT("Golden Vale"),FVector(167000,-72000,0),0};
	Vale.Position.Z=Elevation(Vale.Position.X,Vale.Position.Y);
	double BestVista=-1.e12;
	for (int X=99000;X<295000;X+=7800) for (int Y=-100000;Y<100000;Y+=8500)
	{
		const FVector P(X,Y,Elevation(X,Y));
		if (P.Z<4500 || P.Z>17500 || ForestMask[Index(X,Y)]>45 || RoadMask[Index(X,Y)]>12) continue;
		if (Stops.ContainsByPredicate([&](const FStop& S){return FVector::DistSquared2D(P,S.Position)<FMath::Square(45000.);})) continue;
		for (int Angle=0;Angle<360;Angle+=45)
		{
			const FVector Axis=FRotator(0,Angle,0).Vector();
			auto Rise=[&](double D){return Elevation(X+D*Axis.X,Y+D*Axis.Y)-P.Z;};
			double Score=-FMath::Abs(Rise(7000)+740.)-FMath::Abs(Rise(16000)+1550.)
				+.35*FMath::Clamp(Rise(42000),-2500.,3600.);
			double Previous=0;
			for (int D=500;D<=12000;D+=500)
			{
				const double H=Rise(D);
				const int Cell=Index(X+D*Axis.X,Y+D*Axis.Y);
				Score-=9.*FMath::Max(0.,FMath::Abs(H-Previous)-86.)+ForestMask[Cell]+RoadMask[Cell];
				if (D<=3000) Score-=1.5*FMath::Abs(H+D*.075);
				Previous=H;
			}
			if (Score>BestVista) {BestVista=Score;Vale.Position=P;Vale.Yaw=float(Angle);}
		}
	}
	Stops.Add(Vale);
	// Surveyed on the two-metre height and riverbed rasters. The opening
	// 20 m east stays within 38 cm of the arrival height at all three sites.
	auto HuntSite=[&](const TCHAR* Label,double X,double Y)
	{
		Stops.Add({Label,FVector(X,Y,Elevation(X,Y)),0});
	};
	HuntSite(TEXT("Bonewood"),44400,301000);
	HuntSite(TEXT("Reaper\u2019s Crossing"),-156800,165600);
	HuntSite(TEXT("Veiled Ruins"),-45200,-166800);
	// Sample a broad, walkable shelf for each pack. The moor has a path
	// down its left edge while the forest pack straddles the road.
	for(int RegionId=0;RegionId<2;++RegionId)
	{
		double Best=1.e12;
		FVector Start(0,0,0);
		for(int X=-300000;X<300000;X+=9000)
		for(int Y=RegionId? -210000:135000;Y<(RegionId?-45000:309000);Y+=9000)
		{
			const FVector P(X,Y,Elevation(X,Y));
			if(P.Z<2200 || P.Z>14500 || Stops.ContainsByPredicate([&](const FStop& S){
				return FVector::DistSquared2D(S.Position,P)<FMath::Square(34000.);})) continue;
			double Cost=0;
			for(int D=0;D<=5400;D+=600) for(int W=-1800;W<=1800;W+=600)
			{
				const int CellId=Index(X+D,Y+W);
				const double Rise=Elevation(X+D,Y+W)-P.Z;
				Cost+=FMath::Abs(Rise-D*.027)+RoadMask[CellId]+
					(RegionId?ForestMask[CellId]:255-ForestMask[CellId])*.62;
			}
			if(Cost<Best){Start=P;Best=Cost;}
		}
		HuntSite(RegionId?TEXT("Blackthorn Moor"):TEXT("Hollowpine Road"),Start.X,Start.Y);
	}
	SurveyGallows();
	SurveyLanternGate();
	SurveyArenas();
	const FVector VistaAxis=FRotator(0,Vale.Yaw,0).Vector();
	FVector Lookout=Vale.Position+VistaAxis*15500.+FVector(-VistaAxis.Y,VistaAxis.X,0)*4050.;
	Lookout.Z=Elevation(Lookout.X,Lookout.Y)-90.;
	if (Lookout.Z>550 && RoadMask[Index(Lookout.X,Lookout.Y)]<20)
	{
		// Golden Vale's ruined gatehouse. The old road passes straight through
		// its two piers. The upper window frames the hills from the overlook.
		FRandomStream Erosion(67415);
		const FRotator Bearing(0,Vale.Yaw+8.,0);
		auto Foot=[&](double X,double Y)
		{
			FVector P=Lookout+Bearing.RotateVector(FVector(X,Y,0));
			P.Z=Elevation(P.X,P.Y);
			return P;
		};
		double Datum=Lookout.Z+90.;
		for(double X:{-240.,0.,240.}) for(double Y:{-440.,0.,440.})
			Datum=FMath::Max(Datum,Foot(X,Y).Z);
		Lookout.Z=Datum;

		// Only the continuous, straight lower walls block movement. Arch
		// stones, stepped cornices and fallen fragments share one draw section.
		TArray<FVector> Rock,FaceNormals;
		TArray<FVector2D> Tex;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Faces;
		auto Masonry=[&](FVector P,FVector Span,FRotator Tilt=FRotator::ZeroRotator)
		{
			const FQuat Turn=Tilt.Quaternion();
			const FVector Edge[]={Turn.RotateVector(FVector(Span.X*.5,0,0)),
				Turn.RotateVector(FVector(0,Span.Y*.5,0)),Turn.RotateVector(FVector(0,0,Span.Z*.5))};
			const FVector2D Shift(Erosion.FRand(),Erosion.FRand());
			for(int D=0;D<3;++D) for(double S:{-1.,1.})
			{
				const FVector C=P+Edge[D]*S,A=Edge[(D+1)%3],B=Edge[(D+2)%3]*S;
				const int K=Rock.Num();
				Rock.Append({C-A-B,C+A-B,C+A+B,C-A+B});
				const FVector2D Across(A.Size()/460.,0),Up(0,B.Size()/460.);
				Tex.Append({Shift,Shift+Across,Shift+Across+Up,Shift+Up});
				for(int Corner=0;Corner<4;++Corner)
				{
					FaceNormals.Add(Edge[D].GetSafeNormal()*S);
					Tangents.Add(FProcMeshTangent(A.GetSafeNormal(),false));
				}
				Faces.Append({K,K+2,K+1,K,K+3,K+2});
			}
		};
		// The springers rest on the piers. Tighter inner joints and a deeper
		// keystone leave a real opening rather than a painted recess.
		auto Arch=[&](double Z,double Radius,double Depth)
		{
			constexpr int Stones=17;
			for(int K=0;K<Stones;++K)
			{
				const double A=(K+.5)*PI/Stones;
				const double H=K==Stones/2 ? 84. : Erosion.FRandRange(60,69);
				const double R=Radius+H*.5;
				Masonry({0,R*cos(A),Z+R*sin(A)},{Depth+Erosion.FRandRange(-7,7),H,(Radius+64.)*PI/Stones},
					FRotator(0,0,-FMath::RadiansToDegrees(A)));
			}
		};
		for(double S:{-1.,1.})
		{
			const double Y=S*300.;
			const double Bottom=FMath::Min(Foot(-226,Y).Z,Foot(226,Y).Z)-335.;
			Landmark(TEXT("Cube"),Lookout+Bearing.RotateVector(FVector(0,Y,Bottom-Datum)),Bearing.Yaw,
				FVector(4.18,2.56,(Datum+438.-Bottom)*.01),true,TEXT("castle_wall"));
			// Long courses on alternate sides bind the corners. Vary depths
			// instead of running identical seams up the entire elevation.
			for(int Row=-6;Row<31;++Row)
			{
				const double Z=Row*55.+27.5;
				const double Base=FMath::Clamp((270.-Z)/270.,0.,1.);
				const double Inner=Row<8 ? 168. : Row<19 ?
					FMath::Sqrt(FMath::Max(0.,FMath::Square(214.)-FMath::Square(Z-438.))) :
					(Z<1434. ? 134. : FMath::Sqrt(FMath::Max(0.,FMath::Square(181.)-FMath::Square(Z-1434.))));
				const double Outer=430.+18.*Base-Row*.39;
				const double Split=Inner+(Outer-Inner)*(Row%2 ? .32 : .64);
				for(int Half=0;Half<2;++Half)
				{
					const double L=Half ? Split : Inner,R=Half ? Outer : Split;
					Masonry({0,S*(L+R)*.5,Z},{449.+Base*48.-Row*2.42+Erosion.FRandRange(-5,6),R-L-.55,54.9});
				}
				if(Row<23 || S<0)
				{
					const double Rib=Row<6 ? 103. : Row<15 ? 78. : 54.;
					Masonry({-198.+Row*1.06,S*369.,Z},{Rib+23.,Rib,54.8});
				}
			}
			// Unequal remnants above the parapet and broken projecting corbels.
			for(int K=0;K<6;++K)
			{
				const double Offset=S*(K+.5)*69.;
				Masonry({-184,Offset,1594},{79,38,56},FRotator(9,0,0));
				Masonry({0,Offset,1668},{425,69,63});
				// A sheared parapet leaves only the western chimney of stone.
				const int Crown[]={0,1,3,4,11,10};
				const int Count=FMath::Max(0,(S<0 ? Crown[K] : K-3)+Erosion.RandRange(-1,2));
				for(int N=0;N<Count;++N)
					Masonry({Erosion.FRandRange(-10,12),Offset,1727.+N*54.},
						{Erosion.FRandRange(290,368),69.7,55.},FRotator(N==Count-1 ? Erosion.FRandRange(-7,7) : 0.,0,0));
			}
			// Staggered outer buttresses stand entirely over the solid side
			// walls. Broken slopes catch the sky along the gate silhouette.
			const int Tiers=S<0 ? 5 : 3;
			for(int Tier=0;Tier<Tiers;++Tier)
			{
				const double Width=214.-Tier*32.;
				const double Depth=184.-Tier*9.;
				const double Offset=S*(402.+Width*.5);
				const double Z=Tier*289.;
				Masonry({0,Offset,Z+136.},{Depth,Width,274.});
				Masonry({0,Offset,Z+271.},{Depth+18.,Width+16.,54.},FRotator(0,0,S*9.));
			}
			// Broken string course projects just below the upper window.
			for(int Course=0;Course<(S<0 ? 4 : 3);++Course)
				Masonry({-197.,S*(Course+.5)*109.,1006.},{96.,108.,53.},FRotator(-8.,0.,0.));
			// Lower, crumbled returns taper out along the bank.
			for(int K=0;K<5;++K)
			{
				const double LaneY=S*(490.+108.*K);
				const double GroundZ=Foot(0,LaneY).Z-Datum;
				const int Levels=(S<0 ? 14 : 9)-K*2+Erosion.RandRange(-1,1);
				for(int Level=-1;Level<Levels;++Level)
					Masonry({0,LaneY,GroundZ+Level*52.+24.},{188.-Level*4.,109.,54.},
						FRotator(0,Erosion.FRandRange(-3,3),Level==Levels-1 ? Erosion.FRandRange(-11,11) : 0.));
			}
			// Straight continuous footings stop the player walking inside the
			// lateral ruins. Their far ends are open on every side.
			const double BaseZ=FMath::Min(Foot(0,S*450.).Z,Foot(0,S*910.).Z)-192.;
			const double WallTop=FMath::Max(Foot(0,S*450.).Z,Foot(0,S*910.).Z)+115.;
			Landmark(TEXT("Cube"),Lookout+Bearing.RotateVector(FVector(0,679.*S,BaseZ-Datum)),Bearing.Yaw,
				FVector(1.78,5.18,(WallTop-BaseZ)*.01),true,TEXT("castle_wall"));
			for(int K=0;K<43;++K)
			{
				const double X=Erosion.FRandRange(-636,510),Across=S*Erosion.FRandRange(347,1200);
				if(FMath::Abs(X)<245.) continue;
				const FVector P=Foot(X,Across);
				const double Size=Erosion.FRandRange(.32,1.25);
				if(K%3==0)
					Masonry({X,Across,P.Z-Datum+4.},{93.*Size,53.*Size,38.*Size},
						FRotator(Erosion.FRandRange(-23,23),Erosion.FRandRange(0,180),Erosion.FRandRange(-28,28)));
				else Place(K%5==1 ? TEXT("rock_moss_set_01") : K%2 ? TEXT("fern_02") : TEXT("shrub_03"),
					TEXT("Sphere"),FVector(55,55,44),FTransform(FRotator(0,Erosion.FRandRange(0,360),0),
					P-FVector(0,0,Size*10.),FVector(Size)),7800);
			}
		}
		Arch(438.,167.,458.);
		Arch(1434.,133.,405.);
		auto* Ruin=NewObject<UProceduralMeshComponent>(this);
		Ruin->SetupAttachment(RootComponent);
		Ruin->SetRelativeLocationAndRotation(Lookout,Bearing);
		Ruin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ruin->SetCullDistance(36500.f);
		Ruin->CreateMeshSection(0,Rock,Faces,FaceNormals,Tex,TArray<FColor>(),Tangents,false);
		Ruin->SetMaterial(0,DBAssets::Material(TEXT("castle_wall")));
		Ruin->RegisterComponent();
	}
	EasternFoothills(*this);
	ScatterWoods();
	GrowDeepwood();
	for(int I=26;I<=27;++I)
	{
		const FVector P=Stops[I].Position;
		for(int PostIndex=0;PostIndex<8;++PostIndex)
		{
			const int S=I==27 || PostIndex%2==0 ? -1 : 1;
			// Pull the pools onto the cartway. Keep the posts on the opposite
			// verge from the two front-rank enemies, with room for their leap.
			constexpr int Verge[]={514,557,563,497,573,501,548,521};
			FVector Lamp=P+FVector(230+PostIndex*775,S*(I==27?500:Verge[PostIndex]),0);
			Lamp.Z=Elevation(Lamp.X,Lamp.Y)-7;
			Waylamp(Lamp,-90.*S);
		}
		if(I!=27) continue;
		// Blackthorn Moor. Broken rails lead toward the lanterns, with gaps
		// opposite the first wolves and the more distant pack formations.
		const FCartway* MoorRoad=nullptr;
		for(const auto& Route:Cartways) if(Route.Stop==I) MoorRoad=&Route;
		if(!MoorRoad) continue;
		FRandomStream Thicket(27037);
		FSplitRails Fence(P);
		auto Hedge=[&](double Start,double Side,int Length,double Margin)
		{
			FVector Last=FVector::ZeroVector,LastLean=FVector::ZeroVector;
			for(int K=0;K<=Length;++K)
			{
				const double Along=Start+K*224.+Thicket.FRandRange(-10,10);
				const double Across=MoorRoad->Centre(Along)+Side*(Margin+Thicket.FRandRange(-14,14));
				FVector Base=P+FVector(Along,Across,0);
				Base.Z=Elevation(Base.X,Base.Y);
				const FVector Lean(Thicket.FRandRange(-8,8),Side*Thicket.FRandRange(-6,12),0);
				const double Height=Thicket.FRandRange(97,116);
				Fence.Timber(Base-FVector(0,0,13),Base+Lean+FVector(0,0,Height),15.5,14.3,true);
				const FVector Peg=Base+Lean*.79+FVector(0,0,79);
				Fence.Timber(Peg-FVector(0,14,0),Peg+FVector(0,14,0),4.7,5.1);
				if(K>0)
				{
					const FVector Offset(0,Side*8.8,0);
					const FVector Low=Last+LastLean*.37+Offset+FVector(0,0,37);
					const FVector High=Last+LastLean*.77+Offset+FVector(0,0,77);
					const FVector End=Base+Lean*.79+Offset+FVector(0,0,79);
					Fence.Timber(Low,Base+Lean*.37+Offset+FVector(0,0,38),7.4,12.7);
					if(K==Length)
					{
						Fence.Timber(High,FMath::Lerp(High,End,.68)-FVector(0,-7,34),7.8,10.2);
						Fence.Timber(End,FMath::Lerp(End,High,.23)-FVector(0,2,9),7.4,11.4);
					}
					else Fence.Timber(High,End,7.4,13.);
					if(K==1) Fence.Timber(Low,End,7.7,9.4);
				}
				Last=Base;
				LastLean=Lean;
				if(K!=Length && K!=0 && Thicket.FRand()<.64f) continue;
				// Keep brush low and on the field side of the fence.
				for(int Twig=0;Twig<4;++Twig)
				{
					FVector Root=Base+FVector(Thicket.FRandRange(-69,69),Side*Thicket.FRandRange(12,103),0);
					Root.Z=Elevation(Root.X,Root.Y)-6;
					const double Size=Thicket.FRandRange(.42f,.86f);
					Place(Twig==0 ? TEXT("shrub_03") : Twig==1 ? TEXT("fern_02") : TEXT("weed_plant_02"),
						TEXT("Sphere"),FVector(55,55,38),FTransform(FRotator(0,Thicket.FRandRange(0,360),0),
						Root,FVector(Size,Size,.79*Size)),5900);
				}
			}
		};
		Hedge(-56,-1,4,341);
		Hedge(122,1,3,318);
		Hedge(2110,1,2,379);
		Hedge(2660,-1,2,357);
		Hedge(3930,-1,3,334);
		Hedge(5320,1,5,362);
		Hedge(5810,-1,3,349);
		Fence.Finish(*this);
	}
	BuildRegions();
	Homesteads();
	TownDetail();
	Sanctuaries();
	DressOpenCountry();
	for (int Hunt=23;Hunt<=25;++Hunt)
	{
		if (Hunt!=24 && HasRuins()) continue;   // DressRuins builds these two
		const FStop& Site=Stops[Hunt];
		FRandomStream Detail(14517*Hunt);
		auto At=[&](double D,double W,double Lift=0.)
		{
			FVector P=Site.Position+FVector(D,W,0);
			P.Z=Elevation(P.X,P.Y)+Lift;
			return P;
		};
		auto Stone=[&](const FVector& Foot,double Length,double Width,double Height,double Turn,double Lean=0.)
		{
			Landmark(TEXT("Cube"),Foot,Turn,FVector(Length,Width,Height)*.01,false,TEXT("castle_wall"),Lean);
		};
		for (int Bank:{-1,1})
		{
			const double S=Bank;
			// Rake warm light across the face from the side of the lane.
			// Keep the opposite post further back so the silhouettes retain shadow.
			Waylamp(At(Bank<0 ? 480 : 1650,S*(Bank<0 ? 470 : 296),-7),-S*90.);
			Waylamp(At(Bank<0 ? 2460 : 3120,S*754,-8),-S*90.);
			if (Hunt==23)
			{
				for (int Grave=0;Grave<10;++Grave)
				{
					const double D=Grave*363.-292.+Detail.FRandRange(-97,97);
					const double W=S*Detail.FRandRange(680,1340);
					const FVector Foot=At(D,W,-15.);
					const double Turn=Detail.FRandRange(-26,26),Lean=Detail.FRandRange(-14,8);
					const double H=Detail.FRandRange(98,180);
					Stone(Foot,84,115,34,Turn);
					Stone(Foot+FVector(0,0,22),28,Grave%3 ? 64 : 26,H,Turn,Lean);
					if (Grave%3==0)
					{
						const FVector Beam=FRotator(Lean,Turn,0).RotateVector(FVector(0,0,H*.65));
						Stone(Foot+FVector(0,0,22)+Beam,24,103,23,Turn,Lean);
					}
					if (Grave%2==1)
						Landmark(TEXT("@dead_tree_trunk"),At(D+108,W+S*358,-44),Turn+77*Grave,FVector(1.1,1.1,1.56),false);
				}
				Landmark(TEXT("terrace_wall_4m"),At(3590,S*690,-58),90+S*11,FVector(2.1,1.2,.91),true);
			}
			else if (Hunt==24)
			{
				Landmark(TEXT("tower"),At(3910,S*1190,-105),S*9,FVector(1.14,1.14,Bank<0 ? 1.25 : .87),true);
				Landmark(TEXT("rampart_10m"),At(4080,S*2010,-136),90-S*7,FVector(1.2,1.,.70),true);
				Landmark(TEXT("terrace_wall_4m"),At(2050,S*870,-53),S*6,FVector(1.9,1.31,.86),true);
				Landmark(TEXT("cart"),At(Bank<0 ? 1390 : 2700,S*901,-21),-S*34,FVector(.90),true,FString(),S*8);
				Landmark(TEXT("brazier"),At(3520,S*670,-8),0,FVector(1.27),false);
				StreetLight(At(3520,S*670,115));
			}
			else
			{
				for (int Bay=0;Bay<5;++Bay)
				{
					const double D=Bay*815.+120.;
					const FVector Foot=At(D,S*890,-42);
					const double H=Bay==4 ? 690. : Detail.FRandRange(203,612);
					Stone(Foot,238,238,122,0);
					Stone(Foot+FVector(0,0,110),156,156,H,0);
					Stone(Foot+FVector(0,0,H+104),214,214,48,0);
					if (Bay==4)
						Stone(Foot+FVector(0,-S*303,H+275),739,152,109,-S*90,28);
					if (Bay%2==0)
						Landmark(TEXT("terrace_wall_4m"),At(D+285,S*1090,-52),-S*12,FVector(1.32,1,.96),true);
				}
				Landmark(TEXT("tower"),At(6010,S*2040,-162),S*18,FVector(1.48,1.48,Bank<0 ? 1.97 : 1.36),true);
			}
		}
	}
	RaiseGallows();
	BuildSpiderLair();
	for (const auto& Lane:Cartways) LayCartway(*this,Lane);
	LayAlderYard();
	LayMarketEarth();
	RaiseOutlawCamp();
	RaiseLanternGate();
	RaiseViaducts();
	RaiseFarTowns();
	Residents();
	StartRoadTraffic();
	if(!FParse::Param(FCommandLine::Get(),TEXT("QuietTowns")))
		if(auto* Folk=GetWorld()->SpawnActor<ADBTownsfolk>()) Folk->Open(this);
	DressRuins();
	RaiseArenas();
	UE_LOG(LogTemp,Display,TEXT("Frontier ready: %d stops, %d rivers, %d forest cells"),Stops.Num(),Data->GetObjectField(TEXT("rivers"))->Values.Num(),Trunks.Num());
}
