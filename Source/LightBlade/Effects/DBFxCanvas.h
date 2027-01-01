#pragma once
// Textured effect geometry shared by the sword, spells, healing and ward.
// This file and DBFxShapes.cpp use only maths and array types, so the preview
// tool (outside the project) can compile the same shapes without the engine.
#ifndef DB_FX_PREVIEW
#include "CoreMinimal.h"
#include "Effects/DBElement.h"
#endif

/** One painted sheet each. Every sheet becomes one mesh section and one draw. */
enum class EDBSheet : uint8 { Shell, Fire, Water, Arcane, Lightning, Ice, Light, Runes, Seals, Sprites, Count };

/** Cells of the 8 x 4 sprite sheet. */
namespace DBCell
{
	enum { Glow, Star, Streak, Ember, Drop, LongDrop, Foam, Ring, Smoke, Crest=10, Burst=12, BigBurst, Leaf, Shard, Rune, Bolt=24, Flame=28 };
}

struct FDBFxVert
{
	FVector P;
	double U=0., V=0.;
	FColor Tint=FColor(255,255,255);
	double Alpha=1.;
	/** Emissive strength. Block hides the background, which keeps colour in daylight. */
	double Gain=1., Block=.6;
	/** 0 keeps the whole sheet, 1 leaves nothing. Eats the thin parts first. */
	double Erode=0.;
};

struct FDBFxCanvas
{
	struct FLayer
	{
		TArray<FVector> P;
		TArray<FVector2D> UV, Mix, Wear;
		TArray<FColor> C;
		TArray<int32> F;
	};
	FLayer Layers[int(EDBSheet::Count)];
	double Exposure=1.;
	/** Camera, relative to the mesh origin. */
	FVector Eye=FVector::ZeroVector, Right=FVector::ZeroVector, Up=FVector::ZeroVector;

	FLayer& Of(EDBSheet Sheet) { return Layers[int(Sheet)]; }
	void Put(FLayer& L, const FDBFxVert& X)
	{
		L.P.Add(X.P);
		L.UV.Add(FVector2D(X.U,X.V));
		L.Mix.Add(FVector2D(X.Gain*Exposure,X.Block));
		L.Wear.Add(FVector2D(FMath::Clamp(X.Erode,0.,1.),0.));
		FColor C=X.Tint;
		C.A=uint8(FMath::Clamp(FMath::RoundToInt(X.Alpha*255.),0,255));
		L.C.Add(C);
	}
	/** Shape(i,k) returns a vertex for column i of N and row k of M. */
	template<class T> void Grid(EDBSheet Sheet,int N,int M,T&& Shape)
	{
		FLayer& L=Of(Sheet);
		const int Base=L.P.Num();
		for(int I=0;I<=N;++I) for(int K=0;K<=M;++K) Put(L,Shape(I,K));
		for(int I=0;I<N;++I) for(int K=0;K<M;++K)
		{
			const int A=Base+I*(M+1)+K,B=A+M+1;
			L.F.Append({A,B,A+1,A+1,B,B+1});
		}
	}
	void Sprite(int Cell,const FVector& At,const FVector& Along,const FVector& Across,FColor Tint,double Alpha,double Gain=1.,double Block=.2,double Erode=0.)
	{
		const double X=(Cell%8)/8.,Y=(Cell/8)/4.,E=1./512.;
		FLayer& L=Of(EDBSheet::Sprites);
		const int Base=L.P.Num();
		for(int I=0;I<4;++I)
		{
			FDBFxVert Q;
			const int A=I%2,B=I/2;
			Q.P=At+Along*(A*2.-1.)+Across*(B*2.-1.);
			Q.U=X+(A?.125-E:E);
			Q.V=Y+(B?.25-E:E);
			Q.Tint=Tint;Q.Alpha=Alpha;Q.Gain=Gain;Q.Block=Block;Q.Erode=Erode;
			Put(L,Q);
		}
		L.F.Append({Base,Base+1,Base+2,Base+2,Base+1,Base+3});
	}
	/** Camera-facing sprite, turned by Angle. */
	void Card(int Cell,const FVector& At,double Size,double Angle,FColor Tint,double Alpha,double Gain=1.,double Block=.2,double Erode=0.)
	{
		const double C=FMath::Cos(Angle)*Size,S=FMath::Sin(Angle)*Size;
		Sprite(Cell,At,Right*C+Up*S,Right*S-Up*C,Tint,Alpha,Gain,Block,Erode);
	}
	/** Sprite stretched along a world direction and rolled toward the camera. */
	void Dash(int Cell,const FVector& At,const FVector& Along,double Width,FColor Tint,double Alpha,double Gain=1.,double Block=.2)
	{
		const FVector Side=FVector::CrossProduct(Along,Eye-At).GetSafeNormal()*Width;
		Sprite(Cell,At,Along,Side,Tint,Alpha,Gain,Block);
	}
	/** One of the four seals, drawn in the plane of X and Y. */
	void Seal(int Which,const FVector& At,const FVector& X,const FVector& Y,FColor Tint,double Alpha,double Gain=1.,double Block=.2,double Erode=0.)
	{
		Grid(EDBSheet::Seals,1,1,[&](int I,int K)
		{
			FDBFxVert Q;
			Q.P=At+X*(I*2.-1.)+Y*(K*2.-1.);
			Q.U=(Which%2+I)*.5;Q.V=(Which/2+K)*.5;
			Q.Tint=Tint;Q.Alpha=Alpha;Q.Gain=Gain;Q.Block=Block;Q.Erode=Erode;
			return Q;
		});
	}
};

/** Pure shapes. Positions are relative to the mesh origin, in centimetres. */
namespace DBFx
{
	struct FSwingPose { FVector Grip, Tip; double Travel; };
	struct FSwing
	{
		EDBElement Element=EDBElement::Arcane;
		const FSwingPose* Poses=nullptr; // oldest first
		int Count=0;
		double Frame=0., Fade=1., Wake=1.;
		double Floor=0.;     // ground height under the hero
		bool bHeavy=false;
		/** 0 while the sword draws it. Rises to 1 as a finished arc burns away in the air. */
		double Melt=0.;
		int Seed=0;
	};
	EDBSheet SheetOf(EDBElement Element);
	void Swing(FDBFxCanvas& Canvas,const FSwing& Swing);

	/** X runs downrange. Age in seconds, the beam lives for half a second. */
	void Lance(FDBFxCanvas& Canvas,EDBElement Element,double Reach,double Age);
	void Crescent(FDBFxCanvas& Canvas,EDBElement Element,double Age);
	/** Seal and gathering light in front of the hand. Gather 0 to 1, Launch 0 to 1. X runs downrange. */
	void Cast(FDBFxCanvas& Canvas,EDBElement Element,const FVector& Focus,double Time,double Gather,double Launch,bool bLance);

	struct FHeal
	{
		bool bSurge=false;
		int Rank=1;
		double Time=0., Rise=1., Bloom=0., Fade=1.;
		FVector Hand=FVector::ZeroVector;
		double Floor=0.;
	};
	void Heal(FDBFxCanvas& Canvas,const FHeal& Heal);

	struct FWard
	{
		int Rank=1;
		double Time=0., Light=1., Cast=0., Impact=0., Radius=119.;
		FVector Centre=FVector::ZeroVector, Front=FVector::ZeroVector, Side=FVector::ZeroVector, Blow=FVector::ZeroVector;
		double Floor=0.;
	};
	void Ward(FDBFxCanvas& Canvas,const FWard& Ward);

	/** Sweep is the direction the blade travelled. */
	void Impact(FDBFxCanvas& Canvas,EDBElement Element,const FVector& Normal,const FVector& Sweep,uint32 Seed,double Age,bool bHeavy);
	constexpr double ImpactLife=.42;
}
