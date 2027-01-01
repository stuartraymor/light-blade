#include "World/DBLanternGate.h"
#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"

using namespace DBFrontier;

float ADBWorld::Elevation(double X, double Y) const
{
	if (!bFrontier) return DBPath::Height(X,Y);
	const double U = FMath::Clamp(X/200.+2016,0.,4031.99999);
	const double V = FMath::Clamp(Y/200.+2016,0.,4031.99999);
	const int I = int(V)*RasterSide+int(U);
	const double A = U-int(U), B = V-int(V);
	// Match the landscape's triangular grid.
	const double H = A>B ? (1-A)*Heights[I]+(A-B)*Heights[I+1]+B*Heights[I+RasterSide+1]
	                     : (1-B)*Heights[I]+(B-A)*Heights[I+RasterSide]+A*Heights[I+RasterSide+1];
	return (H-32768.)*3.125;
}

uint8 ADBWorld::WoodCover(const FVector& At) const
{
	const int32 I=Index(At.X,At.Y);
	return ForestMask.IsValidIndex(I) ? ForestMask[I] : 0;
}

uint8 ADBWorld::RoadWear(const FVector& At) const
{
	const int32 I=Index(At.X,At.Y);
	return RoadMask.IsValidIndex(I) ? RoadMask[I] : 0;
}

bool ADBWorld::InTown(const FVector& At) const
{
	for (int I=17;I<FMath::Min(Stops.Num(),20);++I)
		if (FVector::DistSquared2D(At,Stops[I].Position)<FMath::Square(7000.)) return true;
	if (Stops.IsValidIndex(DBLanternGate::GateStop) && DBLanternGate::Inside(At,300.)) return true;
	return FVector::DistSquared2D(At,FVector(225474,23718,0)) < 5500.*5500.;
}

void ADBWorld::AddTree(const FVector& P, float Radius,float CoverHeight)
{
	Trunks.FindOrAdd(Cell(P)).Add({FVector2D(P),Radius,CoverHeight});
	MaxTrunkRadius=FMath::Max(MaxTrunkRadius,Radius);
}

// Use the movement grid for uncolliding instanced tree trunks and stakes.
// Return the normalized first impact along the attack ray, or one if clear.
double ADBWorld::TrunkFraction(const FVector& From,const FVector& To) const
{
	if(!bFrontier || Trunks.IsEmpty()) return 1.;
	const FVector2D Start(From),Ray=FVector2D(To)-Start;
	const double LengthSq=Ray.SizeSquared();
	if(LengthSq<.01) return 1.;
	const auto A=Cell(From),B=Cell(To);
	double Best=1.;
	for(int X=FMath::Min(A.X,B.X)-1; X<=FMath::Max(A.X,B.X)+1; ++X)
	for(int Y=FMath::Min(A.Y,B.Y)-1; Y<=FMath::Max(A.Y,B.Y)+1; ++Y)
	{
		const auto* Nearby=Trunks.Find(FIntPoint(X,Y));
		if(!Nearby) continue;
		for(const auto& Obstacle:*Nearby)
		{
			const FVector2D Offset=Obstacle.Centre-Start;
			const double Along=FVector2D::DotProduct(Offset,Ray)/LengthSq;
			const double RadiusSq=FMath::Square(double(Obstacle.Radius));
			const double MissSq=(Offset-Ray*Along).SizeSquared();
			if(MissSq>=RadiusSq) continue;
			const double Half=FMath::Sqrt((RadiusSq-MissSq)/LengthSq);
			if(Along+Half<=0. || Along-Half>=Best) continue;
			const double Entry=FMath::Max(0.,Along-Half);
			const double Z=FMath::Lerp(From.Z,To.Z,Entry);
			const double BaseZ=Elevation(Obstacle.Centre.X,Obstacle.Centre.Y);
			if(Z>=BaseZ-25. && Z<=BaseZ+Obstacle.CoverHeight) Best=Entry;
		}
	}
	return Best;
}

FVector ADBWorld::MoveOnGround(const FVector& From,const FVector& To,float Radius) const
{
	if (!bFrontier) return Resolve(To,Radius);
	FVector P(FMath::Clamp(To.X,-402900.,402900.),FMath::Clamp(To.Y,-402900.,402900.),From.Z);
	// Sweep the body against only the grid cells touched by its padded path.
	// An endpoint push alone lets lunges cross a stem or exit on its far side.
	auto ClipTrees = [&](FVector& Step, bool bSlide)
	{
		const double Pad=double(MaxTrunkRadius)+Radius;
		FVector Start=From;
		for(int Pass=0;Pass<6;++Pass)
		{
			const FVector End=Start+Step;
			const auto A=Cell(FVector(FMath::Min(Start.X,End.X)-Pad,FMath::Min(Start.Y,End.Y)-Pad,0));
			const auto B=Cell(FVector(FMath::Max(Start.X,End.X)+Pad,FMath::Max(Start.Y,End.Y)+Pad,0));
			const double LengthSq=Step.SizeSquared2D();
			double First=1., Penetration=0.;
			FVector Normal=FVector::ZeroVector;
			for(int X=A.X;X<=B.X;++X)
			for(int Y=A.Y;Y<=B.Y;++Y)
			{
				const auto* Nearby=Trunks.Find(FIntPoint(X,Y));
				if(!Nearby) continue;
				for(const auto& Item:*Nearby)
				{
					const FVector Offset(Start.X-Item.Centre.X,Start.Y-Item.Centre.Y,0.);
					const double Gap=double(Item.Radius)+Radius;
					const double C=Offset.SizeSquared()-Gap*Gap;
					if(C<-.001)
					{
						// Old saves can be exactly on a newly registered stem.
						const double Distance=Offset.Size();
						if(Gap-Distance<=Penetration) continue;
						Penetration=Gap-Distance;
						Normal=Distance>.001 ? Offset/Distance : FVector::ForwardVector;
						continue;
					}
					if(Penetration>0.) continue;
					const double Toward=-(Offset|Step);
					if(Toward<=0. || C>2.*Toward) continue;
					const double Disc=Toward*Toward-C*LengthSq;
					if(Disc<=0.) continue;
					const double Entry=FMath::Max(0.,C)/(Toward+FMath::Sqrt(Disc));
					if(Entry>=First) continue;
					First=Entry;
					Normal=(Offset+Step*First).GetSafeNormal();
				}
			}
			if(Penetration>0.)
			{
				Start+=Normal*(Penetration+.01);
				Step=FVector::ZeroVector;
				continue;
			}
			if(First>=1.) break;
			if(!bSlide) { Step*=First; break; }
			// Project onto the contact plane, then sweep again for adjacent stems.
			Step-=Normal*((Step|Normal)*(1.-First));
			bSlide=false;
		}
		Step+=Start-From;
	};
	FVector Delta=P-From;
	ClipTrees(Delta,true);
	P=From+Delta;
	if (From.Equals(To,.001) && P.Equals(From,.001)) return From;
	{
		FHitResult Hit;
		FCollisionQueryParams Params(NAME_None,true);
		// Slide along the facade instead of discarding the full step. Check
		// the tangent too, so an inside corner cannot push us through a wall.
		const FVector Eye=From+FVector(0,0,78);
		for(int Pass=0;Pass<2 && !Delta.IsNearlyZero();++Pass)
		{
			if(!GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Delta+Delta.GetSafeNormal()*Radius,ECC_Visibility,Params)) break;
			FVector Normal=Hit.ImpactNormal.GetSafeNormal2D();
			const double Into=Delta|Normal;
			if(Into>=-0.001 || Pass==1) return From;
			Delta-=Normal*Into;
			ClipTrees(Delta,false);
		}
		P.X=From.X+Delta.X;
		P.Y=From.Y+Delta.Y;
		// A tangent or a tree correction must not leave the foot probe
		// inside either wing, even when a ray starts exactly on its face.
		if(InGuildHall(P)) return From;
		P.Z=Elevation(P.X,P.Y);
		// Resolve the actual landing point after sliding, not the blocked one.
		const FVector Top(P.X,P.Y,From.Z+46);
		if (GetWorld()->LineTraceSingleByChannel(Hit,Top,Top-FVector(0,0,400),ECC_Visibility,Params)
			&& Hit.ImpactNormal.Z>.53f)
			P.Z = Hit.ImpactPoint.Z;
	}
	for (const auto& Bridge:Bridges)
	{
		const FVector Line=Bridge.End-Bridge.Start;
		const double Along=FVector::DotProduct((P-Bridge.Start)*FVector(1,1,0),Line)/Line.SizeSquared2D();
		if (Along<0 || Along>1) continue;
		const FVector Floor=Bridge.Start+Line*Along;
		if (FVector::DistSquared2D(P,Floor)<FMath::Square(246.)) P.Z=Floor.Z;
	}
	if (!HoldEdge(From,P)) return From;
	if (P.Z > From.Z+48 || (P.Z < -65 && P.Z < From.Z)) return From;
	return P;
}

FString ADBWorld::Region(const FVector& At) const
{
	const FStop* Near=nullptr;
	double Best=DBL_MAX;
	for (const auto& S:Stops)
	{
		const double D=FVector::DistSquared2D(At,S.Position);
		if (D<Best) { Best=D; Near=&S; }
	}
	if (Near && Best<22000.*22000.) return Near->Label;
	if (At.Z>32000) return TEXT("Frostpeak Highlands");
	if (At.Z<550) return TEXT("Baywatch Coast");
	if (ForestMask[Index(At.X,At.Y)]>85) return At.Y>140000 ? TEXT("Whisperfang Forest") : TEXT("Lanternwood");
	return TEXT("Sunfield Meadows");
}

// Stamp actual trunks, paths and the footprints of nearby structures into the local map.
void ADBWorld::ChartDetails(const FVector& Origin,FColor* Pixels) const
{
	auto Stamp=[&](FVector2D P,int R,FColor Colour,bool Square=false)
	{
		const int X=128+FMath::RoundToInt((P.X-Origin.X)/200.);
		const int Y=128+FMath::RoundToInt((P.Y-Origin.Y)/200.);
		for(int A=-R;A<=R;++A) for(int B=-R;B<=R;++B)
		{
			if((!Square && A*A+B*B>R*R) || unsigned(X+A)>=256 || unsigned(Y+B)>=256) continue;
			auto C=Colour;
			if(A+B>R/2){C.R=C.R*3/4;C.G=C.G*3/4;C.B=C.B*3/4;}
			Pixels[(Y+B)*256+X+A]=C;
		}
	};
	// Rivers, wherever their surface stands above the bed.
	for(const FReach& Reach:RiverReaches)
	{
		const double Broad=FMath::Max(Reach.StartBank.Size2D(),Reach.EndBank.Size2D());
		const int X0=FMath::Max(0,128+FMath::FloorToInt((FMath::Min(Reach.Start.X,Reach.End.X)-Broad-Origin.X)/200.));
		const int X1=FMath::Min(255,128+FMath::CeilToInt((FMath::Max(Reach.Start.X,Reach.End.X)+Broad-Origin.X)/200.));
		const int Y0=FMath::Max(0,128+FMath::FloorToInt((FMath::Min(Reach.Start.Y,Reach.End.Y)-Broad-Origin.Y)/200.));
		const int Y1=FMath::Min(255,128+FMath::CeilToInt((FMath::Max(Reach.Start.Y,Reach.End.Y)+Broad-Origin.Y)/200.));
		if(X0>X1 || Y0>Y1) continue;
		const FVector2D Line(Reach.End.X-Reach.Start.X,Reach.End.Y-Reach.Start.Y);
		for(int PY=Y0;PY<=Y1;++PY) for(int PX=X0;PX<=X1;++PX)
		{
			const FVector2D At(Origin.X+(PX-128)*200.,Origin.Y+(PY-128)*200.);
			const FVector2D Offset(At.X-Reach.Start.X,At.Y-Reach.Start.Y);
			const double Along=FMath::Clamp((Offset|Line)/FMath::Max(1.,Line.SizeSquared()),0.,1.);
			if((Offset-Line*Along).SizeSquared()>Broad*Broad) continue;
			const double Deep=FMath::Lerp(Reach.Start.Z,Reach.End.Z,Along)-Elevation(At.X,At.Y);
			if(Deep<8.) continue;
			const float Dark=FMath::SmoothStep(8.f,160.f,float(Deep));
			Pixels[PY*256+PX]=FColor(uint8(FMath::Lerp(92.f,44.f,Dark)),uint8(FMath::Lerp(142.f,98.f,Dark)),uint8(FMath::Lerp(150.f,120.f,Dark)));
		}
	}
	const auto Key=Cell(Origin);
	for(int I=-26;I<=26;++I) for(int J=-26;J<=26;++J)
		if(const auto* Trees=Trunks.Find(Key+FIntPoint(I,J)))
			for(const auto& Tree:*Trees) Stamp(Tree.Centre,Tree.Radius>42?2:1,FColor(49,65,42));
	for(const auto& Lane:Cartways)
	{
		if(!Stops.IsValidIndex(Lane.Stop)) continue;
		const auto& Site=Stops[Lane.Stop];
		const FVector Axis=FRotator(0,Site.Yaw,0).Vector();
		const FVector Side(-Axis.Y,Axis.X,0);
		for(double D=Lane.Start;D<Lane.End;D+=85.)
			Stamp(FVector2D(Site.Position+Axis*D+Side*Lane.Centre(D)),1,FColor(172,140,90));
	}
	// The bridges over rivers and gorges, above the water they cross.
	for(const FDeck& Deck:Decks)
		for(double D=0.;D<=Deck.Length;D+=100.)
			Stamp(FVector2D(Deck.Start)+Deck.Way*D,1,FColor(186,156,112));
	TInlineComponentArray<UStaticMeshComponent*> Parts(this);
	static const FName FieldCanopy(TEXT("FieldCanopy"));
	for(auto* Part:Parts)
	{
		const auto& B=Part->Bounds;
		if(B.BoxExtent.Z<240 || B.BoxExtent.Z>2000 || B.BoxExtent.X<160 || B.BoxExtent.Y<160 ||
			FVector::DistSquared2D(Origin,B.Origin)>26000.*26000. ||
			Part->ComponentHasTag(FieldCanopy)) continue;
		Stamp(FVector2D(B.Origin),FMath::Clamp(FMath::RoundToInt(B.BoxExtent.X/200.),1,4),FColor(91,64,49),true);
	}
}
