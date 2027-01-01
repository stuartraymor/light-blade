#pragma once

#include "CoreMinimal.h"

// Whisperfang's old forest: two dark hearts joined by one hunting trail.
// Planting, ground cover, light, lairs and tests all read this one field.
namespace DBDeepwood
{
	struct FHeart { double X,Y,Core,Rim; };
	// The first heart is a short walk from the Whisperfang arrival. The
	// second is the large wood north of the road and the spider's cave.
	inline constexpr FHeart Hearts[]={{137000.,263500.,5200.,26000.},{128500.,326000.,13500.,36000.}};

	inline constexpr double Trail[][2]={{112300.,265700.},{118500.,265700.},{125500.,261500.},{133000.,263000.},
		{138500.,261000.},{141500.,268000.},{138000.,278000.},{134500.,288000.},{129500.,299000.},{131500.,310000.},
		{127000.,320000.},{128500.,330000.},{136000.,339000.}};

	// Sheltered hollows, well off the trail. Centimetres.
	struct FLair { double X,Y; };
	inline constexpr FLair Lairs[]={{140400.,256600.},{131000.,268400.},{122700.,315300.},
		{137200.,322600.},{121300.,328800.},{133900.,331900.},{127700.,338600.}};
	inline constexpr int32 LairSite=21, FirstRank=6;

	// 0 outside, edge below .35, dense middle to .75, dark heart above.
	inline double Depth(double X,double Y)
	{
		double Best=0.;
		for(const auto& Heart:Hearts)
		{
			const double Limit=Heart.Rim-Heart.Core;
			if(FMath::Abs(X-Heart.X)>Heart.Rim+1800. || FMath::Abs(Y-Heart.Y)>Heart.Rim+1800.) continue;
			const double Wander=FMath::PerlinNoise2D(FVector2D(X*.00021,Y*.00021))*1700.;
			const double D=FMath::Sqrt(FMath::Square(X-Heart.X)+FMath::Square(Y-Heart.Y))+Wander;
			Best=FMath::Max(Best,1.-FMath::Clamp((D-Heart.Core)/Limit,0.,1.));
		}
		return Best;
	}
	inline double Depth(const FVector& P) { return Depth(P.X,P.Y); }

	inline double TrailGap(double X,double Y)
	{
		double Best=1.e12;
		for(int32 I=1;I<UE_ARRAY_COUNT(Trail);++I)
		{
			const double AX=Trail[I-1][0],AY=Trail[I-1][1],BX=Trail[I][0]-AX,BY=Trail[I][1]-AY;
			const double T=FMath::Clamp(((X-AX)*BX+(Y-AY)*BY)/(BX*BX+BY*BY),0.,1.);
			Best=FMath::Min(Best,FMath::Square(X-AX-T*BX)+FMath::Square(Y-AY-T*BY));
		}
		// Let the edges of the path wander without moving the walkable centre.
		return FMath::Sqrt(Best)+70.*FMath::PerlinNoise2D(FVector2D(X*.0017,Y*.0017));
	}

	// How far along the trail the nearest point of it lies, in cm.
	inline double TrailRun(double X,double Y)
	{
		double Best=1.e12,Run=0.,Passed=0.;
		for(int32 I=1;I<UE_ARRAY_COUNT(Trail);++I)
		{
			const double AX=Trail[I-1][0],AY=Trail[I-1][1],BX=Trail[I][0]-AX,BY=Trail[I][1]-AY,Size=FMath::Sqrt(BX*BX+BY*BY);
			const double T=FMath::Clamp(((X-AX)*BX+(Y-AY)*BY)/(Size*Size),0.,1.);
			const double D=FMath::Square(X-AX-T*BX)+FMath::Square(Y-AY-T*BY);
			if(D<Best) { Best=D; Run=Passed+T*Size; }
			Passed+=Size;
		}
		return Run;
	}

	inline double LairGap(double X,double Y)
	{
		double Best=1.e12;
		for(const auto& Lair:Lairs) Best=FMath::Min(Best,FMath::Square(X-Lair.X)+FMath::Square(Y-Lair.Y));
		return FMath::Sqrt(Best);
	}
}
