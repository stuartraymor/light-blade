#pragma once

#include "CoreMinimal.h"
#include "DBAssets.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

// Single source of truth for the terrain raster, cart tracks and vegetation.
// Keep wind and path sampling identical across permanent and moving patches.
namespace DBFrontier
{
	inline constexpr int RasterSide = 4033;
	// The handoff has both full and reduced meshes named Bracken9. Only
	// audition the reduced, single-material fan on the two fern batches.
	inline UStaticMesh* FrontierFern()
	{
		if(FParse::Param(FCommandLine::Get(),TEXT("BrackenPreview")))
		{
			auto* TestFern=DBAssets::Find<UStaticMesh>(TEXT("ArtExpansion/Forest/Distance/Understory/Understory/StaticMeshes/Bracken9"));
			if(TestFern && TestFern->GetMaterial(0))
			{
				// Reject a bad horizontal scale or detached root before the
				// same asset is instanced across the entire forest.
				const FBox Bounds=TestFern->GetBoundingBox();
				const FVector ExtentCM=Bounds.GetSize();
				if(ExtentCM.Z>38. && ExtentCM.Z<48. && Bounds.Min.Z>=-8. && Bounds.Min.Z<=1.
					&& FMath::Min(ExtentCM.X,ExtentCM.Y)>90. && FMath::Max(ExtentCM.X,ExtentCM.Y)<140.)
				{
					UE_LOG(LogTemp,Display,TEXT("BrackenPreview active %s size cm %s"),*TestFern->GetPathName(),*ExtentCM.ToString());
					return TestFern;
				}
			}
			UE_LOG(LogTemp,Warning,TEXT("BrackenPreview unavailable or unexpected dimensions, retaining fern_02"));
		}
		return DBAssets::Mesh(TEXT("fern_02"));
	}
	inline bool IsBrackenPreview(const UStaticMesh* Mesh)
	{
		static const FName PreviewName(TEXT("Bracken9"));
		return Mesh && Mesh->GetFName()==PreviewName;
	}
	inline void FitFrontierFern(const UStaticMesh* Mesh,TArray<FTransform>& Instances)
	{
		if(!IsBrackenPreview(Mesh)) return;
		// Source fans measure 99 x 89 x 43 and 126 x 103 x 43 cm. Keep
		// natural proportions in plan, the buried pivot and original height.
		for(FTransform& Pose:Instances)
			Pose.SetScale3D(Pose.GetScale3D()*FVector(.82,.82,1.));
	}
	inline UMaterialInterface* TuftMaterial()
	{
		if(auto* Tuft=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTuft"))) return Tuft;
		return DBAssets::Find<UMaterialInterface>(TEXT("World/M_Windgrass"));
	}
	inline int Index(double X, double Y)
	{
		return FMath::Clamp(FMath::RoundToInt(Y/200.)+2016,0,RasterSide-1)*RasterSide + FMath::Clamp(FMath::RoundToInt(X/200.)+2016,0,RasterSide-1);
	}
	inline FIntPoint Cell(const FVector& At)
	{
		return FIntPoint(FMath::FloorToInt(At.X/1000),FMath::FloorToInt(At.Y/1000));
	}
	inline UStaticMesh* Piece(const FString& Which)
	{
		return DBAssets::Find<UStaticMesh>(TEXT("Trial/Town/") + Which + TEXT("/") + Which + TEXT("/StaticMeshes/") + Which);
	}
	// Worn cart tracks taper into the wider landscape road mask. Use the same
	// centreline for the grass verge, so crops and grass never fill a wheel rut.
	struct FCartway
	{
		int Stop;
		double Start,End,Bend;
		double Fade(double X) const
		{
			return FMath::SmoothStep(0.,680.,FMath::Min(X-Start,End-X));
		}
		double Width(double X) const
		{
			const double Base=Stop==22 ? .56 : Stop==26 ? .88 : 1.;
			return Base*(1.+.16*FMath::PerlinNoise1D(X*.0019+Stop)+.07*FMath::Sin(X*.004));
		}
		double Centre(double X) const
		{
			return Bend*(FMath::Sin(X*.00067)+.26*FMath::Sin(X*.00182))
				+24.*FMath::PerlinNoise1D(X*.0031+Stop);
		}
	};
	inline constexpr FCartway Cartways[]={
		{1,-4600,12100,86},{2,-3500,6200,68},{6,-2600,7700,162},
		{9,-2600,6200,71},{10,-2900,8300,143},{17,-2400,1280,42},
		{23,-1450,3770,69},{25,-1150,3360,44},
		{26,-1350,5800,184},{27,-1600,7300,130},
		{28,-1800,16500,-420},
		{29,-4200,11200,0},
		{22,-2200,12400,260}
	};

	// Alder Hollow's houses stand on a ring around a cook fire. Feet have worn
	// the green between them down to earth. Local cm, 1 where it is bare.
	inline constexpr int AlderStop=17;
	inline const FVector2D AlderHearth(1500.,0.);
	inline double AlderWear(const FVector2D& Local)
	{
		const FVector2D Ring=Local-FVector2D(1700.,0.);
		const double Range=Ring.Size();
		const double Drift=FMath::PerlinNoise2D(Local*.0031)*210.+FMath::PerlinNoise2D(Local*.013)*85.;
		double Wear=1.-FMath::SmoothStep(700.,1390.,Range+Drift);
		// Doors sit at every .493 radians from half a step off the hall.
		const double Angle=FMath::Atan2(Ring.Y,Ring.X);
		const double Door=(FMath::FloorToDouble(Angle/.493)+.5)*.493;
		if(FMath::Abs(Door)<2.3 && Range<2350.)
			Wear=FMath::Max(Wear,.86*(1.-FMath::SmoothStep(52.,150.,FMath::Abs(FMath::Sin(Angle-Door))*Range+Drift*.22))*(1.-FMath::SmoothStep(1950.,2350.,Range)));
		// The way in from the west and the way up to the hall.
		if(Local.X>-1500. && Local.X<6200.)
			Wear=FMath::Max(Wear,.9*(1.-FMath::SmoothStep(95.,235.,FMath::Abs(Local.Y+34.*FMath::Sin(Local.X*.0021))+Drift*.3))
				*FMath::SmoothStep(0.,500.,FMath::Min(Local.X+1500.,6200.-Local.X)));
		return Wear;
	}

	// Both the permanent fescue and the moving tile window read the same
	// broad, oblique bands of dry grass. Noise stays fixed to the landscape.
	inline float ValeDryness(const FVector& P)
	{
		const FVector2D UV((P.X+.47*P.Y)*.00049,(P.Y-.47*P.X)*.00113);
		return FMath::SmoothStep(-.41f,.43f,float(FMath::PerlinNoise2D(UV)));
	}

	// Sample one continuous wind field for the foreground ribbons, recycled
	// grass tiles and permanent hillside cover. All distances are world cm.
	inline float ValeSweep(const FVector& P)
	{
		return float(FMath::PerlinNoise2D(FVector2D(P.X*.0012+P.Y*.00045,P.Y*.00051-P.X*.00028)));
	}

	// Shared by the six 12.4 m banks, their dry-grass understory and
	// the recycled meadow window. D and W are local cm along/across.
	inline double ValeBankCover(double D,double W)
	{
		return FMath::SmoothStep(-370.,-60.,D)*(1.-FMath::SmoothStep(6040.,7070.,D))*
			(1.-FMath::SmoothStep(855.,1170.,FMath::Abs(W)));
	}

	// Both wind materials displace the tips along (1.70, .94). Turn
	// individual swaths a little across that axis without reversing them.
	inline FVector ValeWind(double Sweep)
	{
		return FVector(1.70-.94*Sweep*.46,.94+1.70*Sweep*.46,0.).GetSafeNormal();
	}
}
