#include "World/DBLanternGate.h"
#include "World/DBWorld.h"
#include "World/DBDeepwood.h"
#include "World/DBFrontierLayout.h"
#include "World/DBOutlawCamp.h"
#include "World/DBSpiderLair.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

using namespace DBFrontier;

namespace
{
	// Handoff-05 shares names between full and reduced models. Accept only
	// the small, vertex-painted meshes and leave the original cover in place
	// if an asset is missing or its import settings change.
	int32 PlantAccents(ADBWorld& Land, const FString& Path, const TArray<FTransform>& Poses,
		UMaterialInterface* Leaves, int32 TriangleLimit, float TopCM, int32 CullCM)
	{
		if (Poses.IsEmpty() || !Leaves) return 0;
		UStaticMesh* Mesh = DBAssets::Find<UStaticMesh>(Path);
		const auto* Data = Mesh ? Mesh->GetRenderData() : nullptr;
		const auto* Lod = Data && Data->LODResources.Num() ? &Data->LODResources[0] : nullptr;
		if (!Lod || !Lod->VertexBuffers.ColorVertexBuffer.GetNumVertices() ||
			Lod->Sections.Num() < 1 || Lod->Sections.Num() > 2 ||
			FMath::Abs(Mesh->GetBoundingBox().Max.Z - TopCM) > 2.)
		{
			UE_LOG(LogTemp, Warning, TEXT("Woodland skipped %s, check colours and bounds"), *Path);
			return 0;
		}
		int32 Triangles = 0;
		for (const auto& Section : Lod->Sections) Triangles += Section.NumTriangles;
		if (Triangles <= 0 || Triangles > TriangleLimit) return 0;

		// The source bark is white without its texture. Use the instanced
		// bark from the supporting trees, regardless of import slot order.
		TArray<UMaterialInterface*, TInlineAllocator<2>> Slots;
		for (int32 I=0; I<Mesh->GetStaticMaterials().Num(); ++I)
		{
			const auto* Original = Mesh->GetMaterial(I);
			if (!Original) return 0;
			auto* Material = Original->GetName() == TEXT("WF_Snag")
				? DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_bark_oak")) : Leaves;
			if (!Material) return 0;
			Slots.Add(Material);
		}
		if (Slots.Num() != Lod->Sections.Num()) return 0;
		auto* Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Land);
		Batch->SetupAttachment(Land.GetRootComponent());
		Batch->SetStaticMesh(Mesh);
		for (int32 I=0; I<Slots.Num(); ++I) Batch->SetMaterial(I, Slots[I]);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCastShadow(false);
		Batch->SetCullDistances(CullCM * 2 / 3, CullCM);
		Batch->RegisterComponent();
		Batch->AddInstances(Poses, false, true, false);
		UE_LOG(LogTemp, Display, TEXT("Woodland %s instances=%d triangles=%d"), *Mesh->GetName(),
			Poses.Num(), Triangles * Poses.Num());
		return Triangles * Poses.Num();
	}

	// The centre of card_fir is the twig. Keep it on the branch axis
	// and turn the needles around it. Only the longer lower boughs need
	// the second segment that carries the bend out to a drooping tip.
	struct FFirSprays
	{
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<FColor> Paint;
		TArray<int32> Indices;

		void Reserve(int Verts,int Tris)
		{
			Points.Reserve(Verts);
			Normals.Reserve(Verts);
			UV.Reserve(Verts);
			Tangents.Reserve(Verts);
			Paint.Reserve(Verts);
			Indices.Reserve(Tris*3);
		}

		void Add(const FVector& Base,const FVector& Reach,const FVector& Wing,
			const FVector& Facing,double Shade,bool Bent)
		{
			const int Segments=Bent ? 2 : 1;
			const FVector Bend=FVector::UpVector*(Bent ? .113*Reach.Size() : 0.);
			for(int K=0;K<=Segments;++K)
			{
				const int I=Points.Num();
				const double T=double(K)/Segments;
				const FVector Centre=Base+Reach*T+(K==1 ? Bend : FVector::ZeroVector);
				const FVector Across=Wing*(K==0 ? .68 : K==Segments ? .86 : 1.09);
				const FVector N=(Facing+FVector::UpVector*(.93-.42*T)).GetSafeNormal();
				const FVector U=(Across-N*(Across|N)).GetSafeNormal();
				const double Value=FMath::Clamp(Shade*(.76+.31*T),.44,1.);
				const FColor Colour(uint8(215*Value),uint8(252*Value),uint8(245*Value));
				for(int Sign:{-1,1})
				{
					Points.Add(Centre+Across*Sign);
					// Roll the lighting gently around the twig. Rotate the
					// tangent by the same amount to keep the basis orthogonal.
					Normals.Add(N*.968246+U*(Sign*.25));
					// On the 16/32 pixel mips the very base of the stem
					// falls below the cutout threshold. Keep the butt in
					// the needles and avoid wrapping it into the upper tip.
					UV.Emplace(Sign<0 ? .006 : .994,.94-.928*T);
					Tangents.Emplace(U*.968246-N*(Sign*.25),false);
					Paint.Add(Colour);
				}
				if(K>0) Indices.Append({I-2,I-1,I,I-1,I+1,I});
			}
		}

		void Upload(UProceduralMeshComponent* Mesh,int Section,UMaterialInterface* Material)
		{
			if(Indices.IsEmpty()) return;
			Mesh->CreateMeshSection(Section,Points,Indices,Normals,UV,Paint,Tangents,false);
			Mesh->SetMaterial(Section,Material);
		}
	};

	constexpr int32 FirLeaderTriangles=80;
	// At road height the upper tiers of the conifers turn edge-on. The
	// painted spruces and the landscape firs are separate species batches.
	// A pair of crossed shoots keeps the leader covered from every angle.
	void CompleteFirLeaders(ADBWorld& Land,const TArray<FTransform> (&Rows)[10],
		const FVector& Vale,const FVector& Ruins,const TArray<FTransform>& FieldSpruces,
		double SpruceTop)
	{
		auto* Needles=DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_fir"));
		if(!Needles) return;
		struct FLeader
		{
			FTransform Pose;
			double Height;
			bool bField=false;
		};
		TMap<FIntVector,TArray<FLeader>> Clusters;
		// Group by the trunk position. Bound the extra geometry to the two
		// exposed stands and build it only once, independent of grass tiles.
		constexpr double CellWidth=8500.;
		int32 PaintedCount=0;
		for(int I=3;I<=7;++I)
		{
			const bool Painted=I>=6;
			const FString Name=FString::Printf(TEXT("fir%d"),I%3);
			const auto* Tree=Painted ? Piece(Name) : DBAssets::Mesh(Name);
			if(!Tree) continue;
			const double Height=Tree->GetBoundingBox().Max.Z;
			if(Height<2500. || Height>3050.) continue;
			for(const FTransform& Pose:Rows[I])
			{
				const FVector P=Pose.GetLocation();
				if(Painted)
				{
					if(FVector::DistSquared2D(P,Vale)>FMath::Square(14200.)) continue;
					++PaintedCount;
				}
				else if(FVector::DistSquared2D(P,Ruins)>FMath::Square(19800.) &&
						FVector::DistSquared2D(P,Vale)>FMath::Square(21600.)) continue;
				const FIntVector Key(FMath::FloorToInt(P.X/CellWidth),FMath::FloorToInt(P.Y/CellWidth),Painted ? 1 : 0);
				Clusters.FindOrAdd(Key).Add(FLeader{Pose,Height});
			}
		}
		// The five-metre YoungFir mesh shows horizontal gaps when grown
		// to twice its size. Extend the same needle treatment farther down
		// those trunks. Fit an existing batch, never create one just for a
		// single spruce, and stay within the original cell diagonal.
		int32 FieldCount=0;
		for(const FTransform& Pose:FieldSpruces)
		{
			double Best=2.*CellWidth*CellWidth;
			TArray<FLeader>* Nearby=nullptr;
			for(auto& Pair:Clusters)
			{
				if(Pair.Key.Z) continue;
				double Span=0.;
				for(const auto& Tree:Pair.Value)
					Span=FMath::Max(Span,FVector::DistSquared2D(Pose.GetLocation(),Tree.Pose.GetLocation()));
				if(Span<Best) {Best=Span;Nearby=&Pair.Value;}
			}
			if(!Nearby) continue;
			Nearby->Add(FLeader{Pose,SpruceTop,true});
			++FieldCount;
		}
		int32 Count=0;
		for(const auto& Pair:Clusters)
		{
			const auto& Stand=Pair.Value;
			const FVector Origin=Stand[0].Pose.GetLocation();
			FFirSprays Sprays;
			Sprays.Reserve(Stand.Num()*132,Stand.Num()*FirLeaderTriangles);
			for(const auto& Tree:Stand)
			{
				const auto& Pose=Tree.Pose;
				const double H=Tree.Height;
				const FVector Root=Pose.GetLocation();
				FRandomStream Tips(int32(FMath::RoundToInt(Root.X)*31+FMath::RoundToInt(Root.Y)));
				const double Offset=Tips.FRand()*UE_TWO_PI;
				const double Hue=Tips.FRandRange(.85f,1.13f);
				const double Start=Tree.bField ? Tips.FRandRange(.27f,.36f) : Tips.FRandRange(.675f,.723f);
				// Two staggered pairs overlap by 6–7% of tree height. Each
				// crosses the actual trunk, including its tilt and scale.
				for(int J=0;J<4;++J)
				{
					const double A=Offset+J*UE_HALF_PI+(J>=2 ? .54 : 0.);
					const FVector Out(FMath::Cos(A),FMath::Sin(A),0.);
					const FVector Side(-Out.Y,Out.X,0.);
					const double Base=Tree.bField ? (J<2 ? .29 : .62) : (J<2 ? .656 : .821);
					const double End=J<2 ? (Tree.bField ? .69 : .881) : 1.014;
					const double Width=Tree.bField ? (J<2 ? .126 : .081) : (J<2 ? .052 : .029);
					Sprays.Add(Pose.TransformPosition(FVector(0.,0.,Base*H))-Origin,
						Pose.TransformVector(FVector(0.,0.,H*(End-Base))),
						Pose.TransformVector(Side*(H*Width)),
						Pose.TransformVectorNoScale(Out),Hue*.93,false);
				}
				// 14 curved and 8 straight lateral shoots plus the four
				// above retain the previous 80 triangles per leader.
				for(int J=0;J<22;++J)
				{
					const double T=(J+Tips.FRand())/22.;
					const double A=Offset+J*2.39996+Tips.FRandRange(-.31f,.31f);
					const FVector Out(FMath::Cos(A),FMath::Sin(A),0.);
					const FVector Side(-Out.Y,Out.X,0.);
					const double Span=(.017+.092*FMath::Pow(1.-T,.74))*H*Tips.FRandRange(.77f,1.17f)*
						(Tree.bField ? 2.14 : 1.);
					const double Roll=Tips.FRandRange(.49f,1.23f)*(J%2 ? 1. : -1.);
					const FVector Base(0.,0.,H*(Start+T*(.983-Start)));
					const FVector Reach=(Out+FVector::UpVector*(.63*T+Tips.FRandRange(-.61f,-.19f)))*Span;
					const FVector Wing=(Side*FMath::Cos(Roll)+FVector::UpVector*FMath::Sin(Roll))*(Span*.48);
					const double Shade=Hue*(.82+.31*T)*Tips.FRandRange(.82f,1.13f);
					Sprays.Add(Pose.TransformPosition(Base)-Origin,Pose.TransformVector(Reach),
						Pose.TransformVector(Wing),Pose.TransformVectorNoScale(Out),Shade,J<14);
				}
			}
			// Stop drawing the sprays before any trunk in their batch
			// disappears. Field spruces cull at 224 m from the bounds
			// centre, so allow for the offset up from the foot of the tree.
			const FVector Centre=Origin+FBox(Sprays.Points.GetData(),Sprays.Points.Num()).GetCenter();
			const double Cutoff=Pair.Key.Z ? 16300. : 23400.;
			double Cull=Cutoff;
			for(const auto& Tree:Stand)
				Cull=FMath::Min(Cull,(Tree.bField ? 21200. : Cutoff)-FVector::Dist(Centre,Tree.Pose.GetLocation()));
			auto* Leaders=NewObject<UProceduralMeshComponent>(&Land);
			Leaders->SetupAttachment(Land.GetRootComponent());
			Leaders->SetRelativeLocation(Origin);
			Leaders->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Leaders->SetCanEverAffectNavigation(false);
			Leaders->SetCastShadow(false);
			Leaders->SetCullDistance(float(FMath::Max(1000.,Cull)));
			Sprays.Upload(Leaders,0,Needles);
			Leaders->RegisterComponent();
			Count+=Stand.Num();
		}
		UE_LOG(LogTemp,Display,TEXT("Woodland fir leaders trees=%d stands=%d triangles=%d painted=%d field=%d"),
			Count,Clusters.Num(),Count*FirLeaderTriangles,PaintedCount,FieldCount);
	}

	// Thin only this site's scatter after its new batches have succeeded.
	// Walk backwards to keep all unvisited indices stable under swap removal.
	void TradeScatter(TArray<FTransform>& Scatter, int32 Start, int32 Stride, int32 Count)
	{
		for (int32 I=Start + ((Scatter.Num()-Start)/Stride)*Stride - 1; I>=Start && Count>0; I-=Stride)
		{
			Scatter.RemoveAtSwap(I, 1, EAllowShrinking::No);
			--Count;
		}
	}
}

void ADBWorld::ScatterWoods()
{
	const bool Fast=FParse::Param(FCommandLine::Get(),TEXT("FastFrontier"));
	const bool Deepwood=HasDeepwood();
	FRandomStream R(571);
	TArray<FTransform> Rows[10];
	// Only the two open skyline views need the handoff silhouettes. The
	// glTF needle and leaf masks use their original non-instanced materials.
	// Resolve them during world creation, never on a meadow tile change.
	struct FFieldTree
	{
		const TCHAR* Name;
		double Top,RootRadius;
		int32 TriangleLimit;
		UStaticMesh* Mesh=nullptr;
		int32 Count=0;
	};
	FFieldTree FieldTrees[]={
		{TEXT("WindPine"),2600.,111.,2830},
		{TEXT("RidgePine"),1800.,91.,2562},
		{TEXT("BlackFir"),2900.,129.,4710},
		{TEXT("LightningPine"),2400.,86.,1766},
		{TEXT("Copse"),1089.,48.,2804},
		{TEXT("YoungFir"),500.,17.,2300}};
	const bool PreviewRequested=FParse::Param(FCommandLine::Get(),TEXT("BrackenPreview"));
	if(PreviewRequested) for(auto& Type:FieldTrees)
	{
		const FString Path=FString(TEXT("ArtExpansion/Forest/Distance/Whisperfang/Whisperfang/StaticMeshes/"))+Type.Name;
		auto* Mesh=DBAssets::Find<UStaticMesh>(Path);
		const auto* Data=Mesh ? Mesh->GetRenderData() : nullptr;
		if(!Data || !Data->LODResources.Num() || FMath::Abs(Mesh->GetBoundingBox().Max.Z-Type.Top)>3.) continue;
		const auto& Sections=Data->LODResources[0].Sections;
		if(Sections.Num()!=2 || Sections[0].NumTriangles+Sections[1].NumTriangles>uint32(Type.TriangleLimit)) continue;
		auto* A=Mesh->GetMaterial(0);
		auto* B=Mesh->GetMaterial(1);
		if(A && B && (A->GetBlendMode()==BLEND_Masked || B->GetBlendMode()==BLEND_Masked))
			Type.Mesh=Mesh;
	}
	TArray<FVector> FieldRoots;
	TArray<FTransform> FieldSpruces;
	int32 SpruceSavings=0;
	auto FieldTree=[&](int Kind,const FVector& P,double Height,double Yaw,double Spread,bool Sheltered=false)
	{
		auto& Original=FieldTrees[Kind];
		if(!Original.Mesh) return false;
		// The ridge and wind pines have bare trunks for the first 44–51%
		// of their height. The sheltered bank above the caravan has space for
		// lower, spreading oak and spruce crowns instead. Use the measured
		// foot of the original tree for both mesh width and collision.
		int Form=Kind;
		if(Sheltered && (Kind==0 || Kind==1 || Kind==3))
			Form=Kind==3 || (Kind==0 && Yaw<150.) ? 4 : 5;
		if(!FieldTrees[Form].Mesh) Form=Kind;
		auto& Type=FieldTrees[Form];
		const double Growth=Form!=Kind ?
			(Form==4 ? .78 : .91)+.08*FMath::Cos(FMath::DegreesToRadians(Yaw)) : 1.;
		const double Scale=Height*Growth/Type.Top;
		const double Radius=Original.RootRadius*(Height/Original.Top*Spread);
		const double Width=Radius/Type.RootRadius;
		auto* Tree=NewObject<UStaticMeshComponent>(this);
		Tree->SetupAttachment(RootComponent);
		// ChartDetails already plots this tree from its collision root.
		// A crown can have larger bounds than a cottage.
		Tree->ComponentTags.Add(TEXT("FieldCanopy"));
		Tree->SetStaticMesh(Type.Mesh);
		Tree->SetRelativeTransform(FTransform(FRotator(0.,Yaw,0.),P-FVector(0.,0.,11.+Scale*14.),
			FVector(Width,Width,Scale)));
		if(Sheltered && Form==5 && Kind!=5) FieldSpruces.Add(Tree->GetRelativeTransform());
		Tree->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tree->SetCanEverAffectNavigation(false);
		Tree->SetCastShadow(false);
		Tree->SetCullDistance(22400.f);
		Tree->RegisterComponent();
		AddTree(P,float(Radius));
		FieldRoots.Add(P);
		++Type.Count;
		return true;
	};
	const FStop* Vale=Stops.IsValidIndex(22) ? &Stops[22] : nullptr;
	const FVector ValeAxis=Vale ? FRotator(0,Vale->Yaw,0).Vector() : FVector::ForwardVector;
	auto PackClearing=[&](const FVector& P)
	{
		if (InRuins(P)) return true;
		if (Stops.IsValidIndex(26))
		{
			const FVector Delta=P-Stops[26].Position;
			// The playable strip is 52 by 36 metres. Allow extra space
			// for roots, the wider crowns and the trailing camera.
			if (Delta.X>-1260 && Delta.X<5980 && FMath::Abs(Delta.Y)<2300.) return true;
		}
		return Stops.IsValidIndex(27) && FVector::DistSquared2D(P,Stops[27].Position)<FMath::Square(9250.);
	};
	// The meadow set has modelled branch tips and painted needles. Reserve
	// these more expensive firs for silhouettes against the near skyline.
	auto Fir=[&](const FVector& P,FRandomStream& Stream,float Height,float Vertical=1.f,int NeedleVariant=-1)
	{
		const float Width=Height*Stream.FRandRange(.81f,1.28f);
		const int Variant=Stream.RandRange(6,7);
		const FRotator Tilt(Stream.FRandRange(-2.1f,2.1f),Stream.FRandRange(0,360),Stream.FRandRange(-2.6f,2.6f));
		const FVector Foot=P-FVector(0,0,19.+Height*26.);
		if(NeedleVariant>=0)
		{
			// Match the measured heights and shoulder widths of the two
			// painted spruces. This preserves the skyline and original roots,
			// while swapping 15-18k triangles for about 3.4k per tree.
			constexpr double Tops[]={2611.,2768.,2642.};
			const double H=Height*Vertical*(Variant==6 ? 3000. : 2600.)/Tops[NeedleVariant];
			Rows[3+NeedleVariant].Emplace(Tilt,Foot,FVector(Width*.83,Width*.83,H));
		}
		else Rows[Variant].Emplace(Tilt,Foot,FVector(Width,Width,Height*Vertical));
		AddTree(P,Width*43);
	};
	for (int Y=-402500;Y<402500;Y+=1260) for (int X=-402500;X<402500;X+=1260)
	{
		FVector P(X+R.FRandRange(-480,480),Y+R.FRandRange(-480,480),0);
		const int I=Index(P.X,P.Y);
		P.Z=Elevation(P.X,P.Y);
		const float Chance=ForestMask[I]/255.f;
		if (P.Z<590 || P.Z>38600 || InTown(P) || RoadMask[I]>12 || R.FRand()>Chance*.94f+.022f) continue;
		if (FMath::Abs(P.Z-Elevation(P.X+180,P.Y))>130) continue;
		bool Clear=false;
		for (int J=0;J<23;++J) if (FVector::DistSquared2D(P,Stops[J].Position)<FMath::Square(3300.)) {Clear=true;break;}
		if (Clear) continue;
		const int Species=(P.Z>15000 || R.FRand()<.38 ? 3 : 0)+R.RandRange(0,2);
		const float Size=R.FRandRange(.68f,1.26f);
		const double Yaw=R.FRandRange(0,360);
		if (PackClearing(P)) continue;
		// Preserve the established forest random sequence.
		for (int J=23;J<Stops.Num();++J)
			if (FVector::DistSquared2D(P,Stops[J].Position)<FMath::Square(4100.)) {Clear=true;break;}
		if (Clear) continue;
		float ShelterHeight=1.f;
		if (Vale)
		{
			const FVector Delta=P-Vale->Position;
			const double D=Delta|ValeAxis;
			if (Delta.SizeSquared2D()<FMath::Square(11000.) ||
				(D>0 && D<35200 && FMath::Abs(Delta.Y*ValeAxis.X-Delta.X*ValeAxis.Y)<15800)) continue;
			// Avoid a second straight stand of equally tall leaders behind
			// the wagon. Ease back into the surrounding forest by 210 m.
			if(Species>=3 && Delta.SizeSquared2D()<FMath::Square(21000.))
				ShelterHeight-=float((.21+.09*FMath::Sin(.13*Yaw))*
					(1.-FMath::SmoothStep(12800.,21000.,Delta.Size2D())));
		}
		// Keep established roots fixed while letting shaded trees grow more
		// slender than the broad, shorter crowns on exposed ground.
		const float Aspect=.82f+.22f*Chance+.13f*float(FMath::Sin(Yaw*.097));
		const float Lean=float(FMath::Cos(Yaw*.064))*2.9f;
		// Whisperfang grows its own, taller stands. Drop only the finished
		// tree, never a random draw, so the rest of the map stays put.
		if (Deepwood && DBDeepwood::Depth(P)>.015) continue;
		// No tree stands in a river.
		if (WaterDepth(P)>0. || OnGallows(P) || InArena(P) || (Stops.IsValidIndex(DBLanternGate::GateStop) && DBLanternGate::Cleared(P))) continue;
		Rows[Species].Emplace(FRotator(Lean,Yaw,Lean*.53f),P-FVector(0,0,32*Size+12),
			FVector(Size,Size*(1.09f-.15f*Chance),Size*Aspect*ShelterHeight));
		AddTree(P,Size*(Species<3 ? 62:36));
	}
	// Distant copses follow the shoulder of the fields. Leave gaps in front of
	// the player so the ridgelines and watchtowers remain visible.
	for (int SiteIndex:{1,6,10,11})
	{
		if (!Stops.IsValidIndex(SiteIndex)) continue;
		const FStop& Site=Stops[SiteIndex];
		const FVector Forward=FRotator(0,Site.Yaw,0).Vector();
		const FVector Side(-Forward.Y,Forward.X,0);
		FRandomStream Grove(SiteIndex*3931);
		for (int Group=0;Group<8;++Group)
		{
			const FVector Centre=Site.Position+Forward*Grove.FRandRange(6800.f,15700.f)
				+Side*(Group%2 ? 1. : -1.)*Grove.FRandRange(2200.f,8100.f);
			const int Base=Group%3==1 ? 3 : 0;
			const double Age=.82+.22*FMath::Sin(SiteIndex*1.71+Group*2.28);
			for (int Sapling=0;Sapling<7;++Sapling)
			{
				FVector P=Centre+Forward*Grove.FRandRange(-1300.f,1300.f)+Side*Grove.FRandRange(-1550.f,1550.f);
				P.Z=Elevation(P.X,P.Y);
				if (P.Z<580 || P.Z>32900 || InTown(P) || PackClearing(P) || RoadMask[Index(P.X,P.Y)]>12 ||
					FMath::Abs((P-Site.Position)|Side)<850 || FMath::Abs(Elevation(P.X+200,P.Y)-P.Z)>110) continue;
				const float Scale=Grove.FRandRange(.72f,1.53f);
				// Smaller, broader trees colonise the edges of the copse.
				const double EdgeDistance=FMath::Clamp(FVector::Dist2D(P,Centre)/1900.,0.,1.);
				const double Height=Scale*Age*(1.16-.44*EdgeDistance);
				const double Width=Height*(.87+.42*EdgeDistance);
				const int Family=Base==3 && EdgeDistance>.74 ? 0 : Base;
				const int Shape=Family+Grove.RandRange(0,2);
				const double Yaw=Grove.FRandRange(0,360);
				if(SiteIndex==6 && Family==3 && FieldTree((Group+Sapling)%4,P,
					FMath::Clamp(Height*1210.,790.,1790.),Yaw,.87+.11*EdgeDistance)) continue;
				Rows[Shape].Emplace(FRotator(2.*FMath::Sin(Sapling*3.7),Yaw,0),
					P-FVector(0,0,22.+Height*16.),FVector(Width,Width*.93,Height));
				AddTree(P,float(Width*(Family==0 ? 62:36)));
			}
		}
	}
	// Each group shares a heading and grade. Small fragments and fern fans
	// bleed out from the foot of the ledge instead of uniform scatter.
	const FString Kinds[]={TEXT("rock_moss_set_01"),TEXT("rock_moss_set_02"),TEXT("fern_02"),
		TEXT("shrub_03"),TEXT("tree_stump_01"),TEXT("grass_dry0"),TEXT("bellflower"),
		TEXT("root_cluster_01"),TEXT("dead_tree_trunk")};
	TArray<FTransform> Layer[UE_ARRAY_COUNT(Kinds)];
	UStaticMesh* BankFern=PreviewRequested ? FrontierFern() : nullptr;
	for (int N:{1,2,6,9,10,11,12,13,14,17,21,22,23,24,25,26,27})
	{
		if (!Stops.IsValidIndex(N) || (N==14 && HasSpiderLair())) continue;
		TArray<FTransform> IvyAnchors;
		int32 BankTriangles=0;
		const FStop& Site=Stops[N];
		const bool Wood=N==2 || N==9 || N==12 || N==13 || N==14 || N==17 || N==21 || N>=23;
		const FVector Axis=FRotator(0,Site.Yaw,0).Vector(),Across(-Axis.Y,Axis.X,0);
		FRandomStream Seed(8719*N);
		auto Point=[&](double D,double W)
		{
			FVector P=Site.Position+Axis*D+Across*W;
			P.Z=Elevation(P.X,P.Y);
			return P;
		};
		auto StableGround=[&](const FVector& P)
		{
			return P.Z>600 && P.Z<33000 && RoadMask[Index(P.X,P.Y)]<30 && !InTown(P)
				&& FMath::Abs(P.Z-Elevation(P.X+150,P.Y))<80;
		};
		auto ClearGround=[&](const FVector& P){return !PackClearing(P) && StableGround(P);};
		// Sheltered clumps behind the exposed field trees. Two short
		// stretches share the same trunk and needle materials. Neither
		// needs a shadow pass or an individual component per sapling.
		auto Coppice=[&]()
		{
			if(!PreviewRequested) return;
			auto* Paint=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint"));
			if(!Paint) return;
			auto* Needles=DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_fir"));
			FFirSprays Sprays;
			if(Needles) Sprays.Reserve(24000,15000);
			const bool Pasture=N==6;
			const FVector Origin=Pasture ? Point(15300,-2100) : Point(-1700,11300);
			FRandomStream Wind(139051+N);
			TArray<FVector> V,Normals;
			TArray<int32> Faces;
			TArray<FColor> Colors;
			V.Reserve(20000);Normals.Reserve(20000);Colors.Reserve(20000);Faces.Reserve(48000);
			auto Vertex=[&](const FVector& P,const FVector& Normal,FColor Tint)
			{
				V.Add(P); Normals.Add(Normal); Colors.Add(Tint);
			};
			// Young trees carry wider skirts nearly down to the ground.
			// Reuse the same radial boughs at shrub scale in the gaps.
			auto Crown=[&](const FVector& P,double H,double Spread,bool Shrub)
			{
				const FVector Base=P-Origin-FVector(0,0,Shrub ? .19*H : 24.);
				const FVector Spine(H*Wind.FRandRange(-.04f,.075f),H*.036,H);
				if(!Shrub)
				{
					const double Radius=.022*H;
					AddTree(P,float(Radius));
					const int Start=V.Num();
					for(int K=0;K<4;++K)
					{
						const FVector Out(FMath::Cos(K*UE_HALF_PI),FMath::Sin(K*UE_HALF_PI),0);
						Vertex(Base+Out*Radius,Out,FColor(19,14,8));
						Vertex(Base+Spine*.93+Out*(Radius*.13),Out,FColor(9,8,6));
						const int I=Start+2*K,J=Start+2*((K+1)%4);
						Faces.Append({I,I+1,J,J,I+1,J+1});
					}
				}
				const double StartZ=Shrub ? .18 : Wind.FRandRange(.13f,.28f);
				const double Phase=Wind.FRandRange(0,6.28f);
				const double Hue=Wind.FRandRange(.75f,1.21f);
				const int Count=Shrub ? 15 : 46;
				// Alternate wind-combed skirts and older umbrella crowns.
				// Use this tree's own phase, never another scatter sample.
				const double Flare=Pasture || Shrub ? 0. : .5+.5*FMath::Sin(Phase*2.8);
				Spread*=1.+.39*Flare;
				// Straightening three distant cards per tree returns six
				// triangles to the silhouetted foreground spruces.
				const bool FundSpruce=Needles && !Shrub && !Pasture &&
					SpruceSavings<FieldSpruces.Num()*FirLeaderTriangles;
				if(FundSpruce) SpruceSavings+=6;
				// Follow the spine with a narrow core. These young firs
				// stand clear of the canopy against the sky at the caravan.
				if(Needles && !Shrub)
				for(int J=0;J<4;++J)
				{
					const double A=Phase+J*UE_HALF_PI+(J>=2 ? .71 : 0.);
					const FVector Out(FMath::Cos(A),FMath::Sin(A),0.);
					const FVector Side(-Out.Y,Out.X,0.);
					const double From=J<2 ? StartZ-.046 : .562;
					const double To=J<2 ? .682 : .997;
					Sprays.Add(Base+Spine*From,Spine*(To-From),Side*(Spread*(J<2 ? .48 : .227)),
						Out,Hue*.84,false);
				}
				for(int K=0;K<Count;++K)
				{
					const double T=double(K)/(Count-1);
					const double Angle=Phase+K*2.39996+Wind.FRandRange(-.32f,.32f);
					const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0);
					// Low outward shoots meet the bank, upper twigs close over
					// the centre. Keep the lower half broad on the uphill side.
					const double Radius=Spread*Wind.FRandRange(.65f,1.19f)*
						(Shrub ? (.98-.66*T*T)*(1.+.1*FMath::Sin(3.*Angle)) :
						(1.-.91*T+1.29*Flare*T*(1.-T))*(1.+.17*FMath::Sin(T*31.+Phase)));
					const FVector Branch=Base+Spine*(StartZ+(.94-StartZ)*T);
					const FVector Reach=(Out+FVector(0,0,Shrub ? -.24+.31*T : -.53+.59*T))*Radius;
					const FVector Fan=FVector(-Out.Y,Out.X,0)*(Radius*.47);
					const FVector Normal=(Out+FVector(0,0,.4+T)).GetSafeNormal();
					const double Tone=(.5+.5*T)*Hue*Wind.FRandRange(.76f,1.22f);
					if(Needles && !Shrub)
					{
						const double Drift=FMath::Sin(2.8*Angle+Phase);
						const double Roll=(K%2 ? -.87 : .87)+.46*Drift;
						const FVector Wing=Fan*FMath::Cos(Roll)+FVector::UpVector*(Radius*.46*FMath::Sin(Roll));
						Sprays.Add(Branch,Reach*1.07+Fan*(.13*Drift),Wing,Out,.47+.55*Tone,K<(FundSpruce ? 23 : 26));
						if(K<32 && !(K%2))
						{
							const double Sign=Drift<0. ? -1. : 1.;
							Sprays.Add(Branch+Reach*.32,Reach*.53+Fan*Sign-FVector::UpVector*(Radius*.28),
								Wing*.63,Out,.44+.49*Tone,false);
						}
						continue;
					}
					const FColor Light(uint8((Shrub ? 51:17)*Tone),uint8((Shrub ? 62:31)*Tone),uint8(19*Tone));
					const FColor Dark(uint8((Shrub ? 19:6)*Tone),uint8((Shrub ? 28:13)*Tone),uint8(9*Tone));
					const int I=V.Num();
					Vertex(Branch+Spine*((Shrub ? .36:.13)*(1.-.68*T)),Normal,Light);
					Vertex(Branch+Reach*.67-Fan,Normal,Dark);
					Vertex(Branch+Reach,Normal,Light);
					Vertex(Branch+Reach*.69+Fan,Normal,Dark);
					Vertex(Branch-Spine*(Shrub ? .28:.09),Normal,Dark);
					Faces.Append({I,I+2,I+1,I,I+3,I+2,I+1,I+2,I+4,I+2,I+3,I+4});
				}
			};
			auto Brush=[&](const FVector& Stem)
			{
				for(int J=0;J<6;++J)
				{
					const double D=((Stem-Site.Position)|Axis)+Wind.FRandRange(-355,355);
					const double W=((Stem-Site.Position)|Across)+Wind.FRandRange(-392,392);
					if(Pasture ? D<8290. : W<4350.) continue;
					const FVector P=Point(D,W);
					if(!ClearGround(P)) continue;
					const double H=Wind.FRandRange(58,235)*(1.-.081*J);
					Crown(P,H,H*Wind.FRandRange(.72f,1.35f),true);
				}
			};
			for(const FVector& Stem:FieldRoots)
				if(FVector::DistSquared2D(Origin,Stem)<FMath::Square(9340.)) Brush(Stem);
			struct FStand { double D,W,H; };
			constexpr FStand Hedgerow[]={{14400,-5430,1520},{19100,-4700,1810},{12100,-2860,890},
				{16600,-1700,1240},{19600,-810,1520},{17600,2250,1080},{10700,4170,920}};
			constexpr FStand Hillside[]={{-7420,10900,1590},{-5630,14900,2010},{-3110,11300,1050},
				{-860,14600,1730},{750,9150,860},{3040,12500,1390},{5120,17900,1850}};
			for(const auto& Stand:Pasture ? Hedgerow : Hillside)
				for(int K=0;K<13;++K)
				{
					const double Angle=Wind.FRandRange(0,6.28f),R=Wind.FRandRange(.07f,1.f);
					const double D=Stand.D+R*1730.*FMath::Cos(Angle);
					const double W=Stand.W+R*1280.*FMath::Sin(Angle);
					const FVector P=Point(D,W);
					if(!ClearGround(P) || FMath::Abs(P.Z-Elevation(P.X,P.Y+150.))>78.) continue;
					const auto Key=Cell(P);
					bool Crowded=false;
					for(int X=-1;X<=1;++X) for(int Y=-1;Y<=1;++Y)
						if(const auto* Neighbours=Trunks.Find(Key+FIntPoint(X,Y)))
							for(const auto& Stem:*Neighbours)
								if((Stem.Centre-FVector2D(P)).SizeSquared()<FMath::Square(235.+Stem.Radius)) Crowded=true;
					if(Crowded) continue;
					const double H=Stand.H*Wind.FRandRange(.73f,1.22f)*(1.21-.56*R);
					Crown(P,H,H*Wind.FRandRange(.15f,.26f),false);
					if(K%4==0) Brush(P);
				}
			if(V.IsEmpty()) return;
			auto* Grove=NewObject<UProceduralMeshComponent>(this);
			Grove->SetupAttachment(RootComponent);
			Grove->SetRelativeLocation(Origin);
			Grove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Grove->SetCanEverAffectNavigation(false);
			Grove->SetCastShadow(false);
			Grove->SetCullDistance(30400.f);
			Grove->CreateMeshSection(0,V,Faces,Normals,TArray<FVector2D>(),Colors,TArray<FProcMeshTangent>(),false);
			Grove->SetMaterial(0,Paint);
			Sprays.Upload(Grove,1,Needles);
			Grove->RegisterComponent();
			UE_LOG(LogTemp,Display,TEXT("Woodland field edge site=%d triangles=%d needles=%d"),
				N,(Faces.Num()+Sprays.Indices.Num())/3,Sprays.Indices.Num()/3);
		};
		// The hillside beyond Wren's paddock is visible through the two
		// towers. Break the straight horizon with uneven clumps, leaving
		// the cart track and all farm clearings well below the tree line.
		if(N==6 && PreviewRequested)
		{
			struct FWindbreak { double D,W,Height,Yaw; int Kind; };
			constexpr FWindbreak Fringe[]={
				{9620,-3160,950,28,4},{10340,-2620,1440,135,0},{11590,-2290,1670,217,2},
				{11040,-1830,1220,56,1},{9870,-1600,585,165,5},{10280,-1235,790,107,4},
				{14540,-740,1540,250,0},{14150,-280,1160,8,1},{15200,645,1770,173,2}};
			for(const auto& Plant:Fringe)
			{
				const FVector P=Point(Plant.D,Plant.W);
				if(!ClearGround(P)) continue;
				bool Crowded=false;
				const auto Key=Cell(P);
				for(int I=-1;I<=1;++I) for(int J=-1;J<=1;++J)
					if(const auto* Nearby=Trunks.Find(Key+FIntPoint(I,J)))
						for(const auto& Stem:*Nearby)
							if((FVector2D(P)-Stem.Centre).SizeSquared()<FMath::Square(348.+Stem.Radius)) Crowded=true;
				if(!Crowded) FieldTree(Plant.Kind,P,Plant.Height,Plant.Yaw,.92);
			}
			Coppice();
		}
		if (N==27)
		{
			// Blackthorn Moor. Low oaks run along broken shoulders on
			// either side of the march, leaving the valley open through
			// the centre. All offsets refer to the actual walking surface.
			struct FMoorGrove
			{
				double Along,Offset,Reach;
				float Height;
				int Count;
			};
			constexpr FMoorGrove Groves[]={
				{ 98,-73,11,.78f,5}, {112, 86,14,.91f,6},
				{126,-42,11,.59f,4}, {143, 51,18,.57f,7},
				{157,-96,21,.73f,5}, {162, 93,18,.58f,5},
				{184,-57,26,.49f,6}, {188, 39,18,.44f,5},
				{191,-23,12,.31f,3},
				// Advance a few crowns into the middle distance without
				// filling in the long, open valley behind the last lantern.
				{55,-31,7,.51f,3}, {76,-19,6,.46f,2},
				{82, 46,9,.63f,4}, {89, 27,6,.32f,3}
			};
			FRandomStream Wind(29573);
			for (const FMoorGrove& Grove:Groves)
			{
				const double D=Grove.Along*100.,W=Grove.Offset*100.;
				const double SlopeD=Point(D+460,W).Z-Point(D-460,W).Z;
				const double SlopeW=Point(D,W+460).Z-Point(D,W-460).Z;
				const double Bearing=FMath::Atan2(SlopeD,-SlopeW)+Wind.FRandRange(-.32f,.32f);
				const double Cosine=FMath::Cos(Bearing),Sine=FMath::Sin(Bearing);
				for (int J=0;J<Grove.Count;++J)
				{
					// Keep a dominant tree and a diminishing skirt of younger
					// stems, with occasional openings between the groups.
					const double T=FMath::Sqrt(double(J)/Grove.Count);
					const double Angle=J*2.39996+Wind.FRandRange(-.41f,.41f);
					const double U=T*Grove.Reach*100.*FMath::Cos(Angle);
					const double Vary=T*Grove.Reach*57.*FMath::Sin(Angle);
					const double Along=D+U*Cosine-Vary*Sine;
					const double AcrossMoor=W+U*Sine+Vary*Cosine;
					const FVector P=Point(Along,AcrossMoor);
					// Near groups may enter the broad global forest exclusion,
					// but only beyond the pack or far to its unoccupied left.
					const bool Flank=Grove.Along<93. && (Along>7120. || AcrossMoor<-2140.) &&
						FMath::Abs(AcrossMoor)>1420.;
					if (!(Flank ? StableGround(P) : ClearGround(P)) || FMath::Abs(AcrossMoor)<.085*Along ||
						FVector::DistSquared2D(P,Site.Position)>FMath::Square(20700.) ||
						FMath::Abs(P.Z-Elevation(P.X,P.Y+180))>84.) continue;
					bool Crowded=false;
					const FIntPoint Key=Cell(P);
					for (int I=-1;I<=1;++I) for (int K=-1;K<=1;++K)
						if (const auto* Neighbours=Trunks.Find(Key+FIntPoint(I,K)))
							for (const auto& Other:*Neighbours)
								if ((Other.Centre-FVector2D(P)).SizeSquared()<FMath::Square(264.)) Crowded=true;
					if (Crowded) continue;
					const double H=Grove.Height*(1.22-.62*T)*Wind.FRandRange(.84f,1.19f);
					const double Width=H*Wind.FRandRange(1.13f,1.52f)*(Flank && J>0 ? 1.25 : 1.);
					const FRotator Turn(Wind.FRandRange(-3,3),Wind.FRandRange(0,360),Wind.FRandRange(-5,5));
					Rows[Wind.RandRange(0,2)].Emplace(Turn,P-FVector(0,0,16.+H*23.),
						FVector(Width,Width*.84,H));
					AddTree(P,float(Width*62.));
				}
			}
			// Wind-pruned scrub leans into the dry tussocks. Shorter isolated
			// patches leave the lanterns, road and attack lanes visible.
			FRandomStream Heath(8127);
			auto* Brush=DBAssets::Mesh(Kinds[3]);
			for(const FVector2D& Bed:{FVector2D(2180,-1270),FVector2D(3540,-1650),
				FVector2D(4190,-1220),FVector2D(3270,2850),FVector2D(5110,-2450),
				FVector2D(6080,-1810),FVector2D(6930,4080),FVector2D(7730,1810)})
			{
				const double Length=Heath.FRandRange(330,693);
				const double Twist=Heath.FRandRange(-.59f,.47f);
				for(int J=0;J<22;++J)
				{
					const double U=Heath.FRandRange(-1,1);
					const double D=Bed.X+U*Length;
					const double W=Bed.Y+Twist*Length*U+Heath.FRandRange(-134,134);
					const FVector P=Point(D,W);
					if (!StableGround(P) || FMath::Abs(W)<945. || (W>0. && W<.29*D+1290.)) continue;
					const double Age=(1.-.55*FMath::Abs(U))*Heath.FRandRange(.71f,1.28f);
					const FRotator Turn(0,Heath.FRandRange(0,360),0);
					if(J<3 && Brush && D<4440.)
					{
						const auto Bounds=Brush->GetBounds();
						if(Bounds.BoxExtent.GetMin()<1.) continue;
						const FVector Scale=FVector(102.,77.,61.)*Age/Bounds.BoxExtent;
						const FVector Foot=Bounds.Origin-FVector(0,0,Bounds.BoxExtent.Z);
						Layer[3].Emplace(Turn,P-Turn.RotateVector(Foot*Scale)-FVector(0,0,9),Scale);
					}
					else Layer[5].Emplace(Turn,P-FVector(0,0,5),FVector(3.1,2.7,1.72)*Age);
				}
			}
			// Short exposed shelves share the two existing mossy rock
			// batches. Normalise the source bounds so the bases stay buried.
			for (int K=0;K<2;++K)
			{
				auto* Rock=DBAssets::Mesh(Kinds[K]);
				if (!Rock) continue;
				const auto Box=Rock->GetBounds();
				const FVector Half=Box.BoxExtent;
				if (Half.GetMin()<1.) continue;
				for (const FVector2D& Ledge:{FVector2D(9850,-5450),FVector2D(10610,6940),
					FVector2D(11920,-3260),FVector2D(12300,3650),FVector2D(10800,-8250)})
				{
					const double Sign=Ledge.Y>0. ? 1. : -1.;
					const FVector P=Point(Ledge.X+K*176.,Ledge.Y+K*Sign*403.);
					if (!ClearGround(P)) continue;
					const double Size=Wind.FRandRange(.81f,1.15f)*(K ? .65 : 1.);
					const FVector Scale=FVector(421.,263.,Wind.FRandRange(218,346))*Size/Half;
					const FRotator Tilt(Wind.FRandRange(-14,12),Site.Yaw+Sign*59.+Wind.FRandRange(-8,8),Sign*11.);
					const FVector Root=P-Tilt.RotateVector(Box.Origin*Scale)-FVector(0,0,45.*Size);
					Layer[K].Emplace(Tilt,Root,Scale);
				}
			}
			continue;
		}
		if (Wood)
		{
			// A small number of mature spreading oaks catch the sunlight in
			// the newer hunting clearings. The distant forest stays unshadowed.
			FRandomStream Edge(15913*N);
			auto RootRoom=[&](const FVector& P,double Radius)
			{
				const auto Key=Cell(P);
				for (int I=-1;I<=1;++I) for (int J=-1;J<=1;++J)
					if (const auto* Existing=Trunks.Find(Key+FIntPoint(I,J)))
						for (const auto& Trunk:*Existing)
							if ((Trunk.Centre-FVector2D(P)).SizeSquared()<FMath::Square(Radius+Trunk.Radius)) return false;
				return true;
			};
			if (N>=23)
			{
				for (int Bank:{-1,1}) for (int J=0;J<4;++J)
				{
					const double D=J*1280.-380.+Edge.FRandRange(-395,395);
					const double W=Bank*(N==26 ? Edge.FRandRange(2470,3020) : Edge.FRandRange(1620,2420));
					const FVector P=Point(D,W);
					if (!ClearGround(P) || !RootRoom(P,360.) || (N==24 && D>3010.)) continue;
					const float H=Edge.FRandRange(.88f,1.32f);
					const float Width=H*Edge.FRandRange(1.04f,1.32f);
					const FRotator Facing(Edge.FRandRange(-5,5),Edge.FRandRange(0,360),Edge.FRandRange(-4,4));
					Rows[8+J%2].Emplace(Facing,P-FVector(0,0,44.),FVector(Width,Width*.87,H));
					AddTree(P,Width*62.f);
				}
			}
			if (N==26)
			{
				// Both elders share one opaque oak section and one moss
				// section. Wrap the same bark used on their parent trunks.
				TArray<FVector> WoodVerts,WoodNormals;
				TArray<FVector2D> WoodUV,MossUV;
				TArray<FProcMeshTangent> WoodTangents;
				TArray<FVector> MossVerts,MossNormals;
				TArray<int32> MossFaces;
				TArray<FColor> Bark;
				TArray<int32> WoodFaces;
				FRandomStream Lichen(55921);
				FRandomStream Tendrils(46283);
				auto Limb=[&](const FVector& A,const FVector& B,const FVector& C,double StartRadius,
					double EndRadius,int Sides)
				{
					const int Base=WoodVerts.Num();
					const int Wraps=FMath::Max(1,FMath::RoundToInt(StartRadius*.036));
					FVector Last=A;
					double Distance=0.;
					FVector Cross,Tangent;
					(B-A).GetSafeNormal().FindBestAxisVectors(Cross,Tangent);
					for(int J=0;J<=6;++J)
					{
						const double U=J/6.,T=1.-U;
						const FVector Mid=A*(T*T)+B*(2.*T*U)+C*(U*U);
						Distance+=(Mid-Last).Size();
						Last=Mid;
						const FVector Dir=((B-A)*T+(C-B)*U).GetSafeNormal();
						Tangent=(Dir^Cross).GetSafeNormal();
						Cross=Tangent^Dir;
						for(int K=0;K<=Sides;++K)
						{
							const int Sector=K%Sides;
							const double Angle=Sector*UE_TWO_PI/Sides+.39*U;
							const FVector Out=Cross*FMath::Cos(Angle)+Tangent*FMath::Sin(Angle);
							const double Fold=FMath::Sin(Sector*14.91+U*4.);
							const double Size=(StartRadius*T+EndRadius*U)*(1.+.13*Fold);
							WoodVerts.Add(Mid-Site.Position+Out*Size);
							WoodNormals.Add((Out+Dir*.08).GetSafeNormal());
							WoodUV.Emplace(double(K*Wraps)/Sides,Distance*.0045);
							WoodTangents.Add(FProcMeshTangent(Dir^Out,false));
							const double Shade=.76+.18*Fold+.16*Out.Z;
							const bool Green=Out.Z>.56+.17*Fold;
							Bark.Emplace(uint8((Green ? 30 : 41)*Shade),uint8((Green ? 44 : 29)*Shade),
								uint8((Green ? 16 : 19)*Shade),255);
							if(J==0 || K==Sides) continue;
							const int I=Base+(J-1)*(Sides+1)+K,L=I+Sides+1;
							WoodFaces.Append({I,L,I+1,I+1,L,L+1});
						}
					}
				};
				// Two old oaks bracket the approach. Their meshes include raised
				// buttresses. Sink the roots below the wolf and spider attack lanes.
				// The first wolf and bark beast enter from (1460,-342) and
				// (1660,493). Keep the central run and both lamp posts free.
				for (int Side:{-1,1})
				{
					const bool Left=Side<0;
					// Frame both trunks just inside the shoulder camera's 68°
					// field of view. The right fork sits one step farther back.
					const double D=Left ? 1560. : 1790.;
					const double W=Left ? -1010. : 1100.;
					const FVector P=Point(D,W);
					const double Girth=Left ? 2.07 : 2.29;
					if (!StableGround(P) || !RootRoom(P,290.)) continue;
					const FVector Up=FVector(Elevation(P.X-126,P.Y)-Elevation(P.X+126,P.Y),
						Elevation(P.X,P.Y-126)-Elevation(P.X,P.Y+126),252.).GetSafeNormal();
					const FQuat Tilt=FQuat::FindBetweenNormals(FVector::UpVector,Up);
					const FQuat Turn=FRotator(0,Site.Yaw+(Left ? 32. : 213.),0).Quaternion();
					Rows[Left ? 8 : 9].Emplace(Tilt*Turn,P-FVector(0,0,65.),
						FVector(Girth,Girth*.87,Left ? 1.41 : 1.64));
					AddTree(P,float(Girth*76.));
					// Low roots sweep back towards the verges, always outside
					// the nearest lamps and the first pair of pack spawns.
					for(int J=0;J<5;++J)
					{
						const double Reach=J<3 ? -Lichen.FRandRange(270,509) : Lichen.FRandRange(280,418);
						const double Offset=Side*((J%3)*143.-177.);
						const FVector End=Point(D+Reach,W+Offset)-FVector(0,0,22);
						const FVector Knee=Point(D+Reach*.37,W+Offset*.87)+FVector(0,0,Lichen.FRandRange(16,62));
						Limb(P+FVector(0,0,124),Knee,End,70.,6.,9);
						Limb(P+FVector(0,0,66),Knee,Point(D+Reach*.71,W+Offset+Side*103.)-FVector(0,0,19),41.,3.,7);
					}
					const FVector Inward=Across*(-Side);
					const FVector A=P+FVector(0,0,Left ? 346. : 381.);
					const FVector B=A+Inward*(Left ? 389. : 284.)+Axis*(Left ? 182. : -239.)+FVector(0,0,Left ? 41. : 128.);
					const FVector C=A+Inward*(Left ? 830. : 747.)+Axis*(Left ? 327. : -192.)+FVector(0,0,Left ? 214. : 151.);
					Limb(A,B,C,78.,5.,12);
					// The moss mask already thins into strands at the tip.
					// Preserve its width through the bends. A triangular card
					// under a lantern reads as a solid spike at gameplay scale.
					auto MossLock=[&](const FVector& Root,double Length,double Span)
					{
						const double Clearance=FMath::Abs((Root-Site.Position)|Across)<390. ? 310. : 242.;
						const double Drop=FMath::Min(Root.Z-Elevation(Root.X,Root.Y)-Clearance,Length);
						if(Drop<36.) return;
						const FVector Width=(Across+Axis*Tendrils.FRandRange(-1.2f,1.2f)).GetSafeNormal();
						const double Curl=Tendrils.FRandRange(-9,12);
						const double Drift=Tendrils.FRandRange(-11,29);
						const int Id=MossVerts.Num();
						for(int Row=0;Row<=4;++Row)
						{
							const double H=Row*.25;
							const FVector Mid=Root-Site.Position+Inward*(H*H*Drift)+
								Width*(Curl*FMath::Sin(5.2*H))-FVector(0,0,Drop*H);
							const FVector Ribbon=(Width+Axis*(H*Curl*.084)).GetSafeNormal();
							// Turn the shading normal into the cool skylight, away
							// from the amber lamps directly beneath the branches.
							const FVector Normal=(FVector::UpVector*.72+(FVector::UpVector^Ribbon)*.68).GetSafeNormal();
							const double Radius=Span*(1.-.39*H*H+.11*FMath::Sin(7.*H+Curl));
							for(int RimSign:{-1,1})
							{
								MossVerts.Add(Mid+Ribbon*(RimSign*Radius));
								MossNormals.Add(Normal);
								MossUV.Emplace(RimSign<0 ? 0. : 1.,1.-H);
							}
							if(Row==0) continue;
							const int I=Id+(Row-1)*2;
							MossFaces.Append({I,I+2,I+1,I+1,I+2,I+3});
						}
					};
					// Root each curtain inside the actual arched limb. Its
					// local top is 260 cm and its trailing ends hang down.
					if (IsBrackenPreview(BankFern))
					{
						for (double T : {Left ? .22 : .31, Left ? .61 : .54})
						{
							const double U=1.-T;
							const FVector Anchor=A*(U*U)+B*(2.*T*U)+C*(T*T);
							const double Floor=Elevation(Anchor.X,Anchor.Y);
							const double Drop=FMath::Min(Anchor.Z-Floor-265.,T<.4 ? 152. : 112.);
							if (Drop<55.) continue;
							IvyAnchors.Emplace(FRotator(0.,Site.Yaw+Side*236.*T,0.),
								Anchor-FVector(0.,0.,Drop),FVector(.86,.81,Drop/260.));
						}
					}
					for(int Fork=0;Fork<4;++Fork)
					{
						const double U=.23+Fork*.16,T=1.-U;
						const FVector Bud=A*(T*T)+B*(2.*T*U)+C*(U*U);
						const double Sweep=Left ? (Fork%2 ? -133. : 241.) : (Fork%2 ? 306. : -183.);
						const FVector Reach=Axis*Sweep+Inward*(Left ? 198.+Fork*25. : 285.-Fork*41.);
						const FVector Elbow=Bud+Reach*.62+FVector(0,0,Left ? (Fork%2 ? 44. : -37.) : 73.-Fork*42.);
						const FVector End=Bud+Reach+FVector(0,0,Left ? (Fork%2 ? 137. : 27.) : 178.-Fork*62.);
						Limb(Bud,Elbow,End,31.,2.,7);
						const FVector Joint=(Bud+Elbow*2.+End)*.25;
						Limb(Joint,Joint+Inward*89.-Axis*83.,End+Inward*76.+FVector(0,0,57),13.,1.,6);
						// A rope of ivy sags between two real branches. Leave
						// breaks in the fringe and offset the two sides of the road.
						if(Fork==(Left ? 1 : 2))
						{
							const FVector Hook=(Joint+C)*.5-FVector(0,0,Left ? 185. : 214.);
							Limb(Joint,Hook,C,3.4,1.9,5);
							for(int K=0;K<5;++K)
							{
								const double V=.18+K*.083;
								const FVector Root=Joint*((1.-V)*(1.-V))+Hook*(2.*V*(1.-V))+C*(V*V);
								MossLock(Root, K==2 ? 131. : 43.+K*11.,4.+K*1.3);
							}
						}
						const double Cluster=Tendrils.FRandRange(.16f,.62f);
						const int Locks=Tendrils.RandRange(2,5);
						for(int Thread=0;Thread<Locks;++Thread)
						{
							const double V=FMath::Clamp(Cluster+Tendrils.FRandRange(-.21f,.21f),.04,.78);
							const FVector Root=Bud*((1.-V)*(1.-V))+Elbow*(2.*V*(1.-V))+End*(V*V);
							const double Length=Tendrils.FRandRange(58,221);
							MossLock(Root,Length,Tendrils.FRandRange(5,12));
						}
					}
				}
				if(!WoodFaces.IsEmpty())
				{
					auto* Crown=NewObject<UProceduralMeshComponent>(this);
					Crown->SetupAttachment(RootComponent);
					Crown->SetRelativeLocation(Site.Position);
					Crown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Crown->SetCanEverAffectNavigation(false);
					Crown->SetCastShadow(false);
					Crown->SetCullDistance(9900.f);
					Crown->CreateMeshSection(0,WoodVerts,WoodFaces,WoodNormals,WoodUV,Bark,WoodTangents,false);
					auto* OakBark=DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_bark_oak"));
					Crown->SetMaterial(0,OakBark ? OakBark : DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
					if(auto* Moss=DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_moss")))
					{
						Crown->CreateMeshSection(1,MossVerts,MossFaces,MossNormals,MossUV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
						Crown->SetMaterial(1,Moss);
					}
					Crown->RegisterComponent();
				}
				// Replace the uniform outer row of 26 painted firs with eight
				// small groves. Keep all trunks outside the outriders' approaches
				// (widest spawns at 3420,-1260 and 4440,1450). The canopy
				// only closes over the track beyond the last wave.
				FRandomStream Fringe(92306);
				struct FRoadOak { double D,W,Width,Height,Turn; };
				constexpr FRoadOak RoadOaks[]={
					{2770,-1500,1.57,1.08,118},{3380,1640,1.72,1.23,301},
					{3860,-1630,1.33,1.41,236},{4670,1880,1.26,1.09,55},
					{5380,-1430,1.75,1.18,19},{5770,1350,1.52,1.12,157},
					{6410,-830,1.33,1.25,249},{7180,937,1.21,.92,107}};
				for(int J=0;J<int(UE_ARRAY_COUNT(RoadOaks));++J)
				{
					const auto& Oak=RoadOaks[J];
					const double Side=Oak.W>0. ? 1. : -1.;
					const FVector P=Point(Oak.D,Oak.W);
					if(StableGround(P) && RootRoom(P,315.))
					{
						// A slight inward tilt at the crown without tipping
						// the spreading buttress roots out of the soil.
						const FVector Lean=(FVector::UpVector-Across*(Side*Fringe.FRandRange(.026f,.071f))).GetSafeNormal();
						const FQuat Pose=FQuat::FindBetweenNormals(FVector::UpVector,Lean)*
							FRotator(0,Site.Yaw+Oak.Turn,0).Quaternion();
						Rows[(J*2+1)%3].Emplace(Pose,P-FVector(0,0,45.),
							FVector(Oak.Width,Oak.Width*.89,Oak.Height));
						AddTree(P,float(Oak.Width*70.));
					}
					// Younger trees fill the dark spaces at the edges. Vary
					// the spacing and avoid replanting any existing trunks.
					for(int K=0;K<2;++K)
					{
						const double D=Oak.D+(K ? 1. : -1.)*Fringe.FRandRange(194,512);
						const double W=Oak.W+Side*Fringe.FRandRange(335,809);
						const FVector Q=Point(D,W);
						if(!StableGround(Q) || !RootRoom(Q,218.)) continue;
						if(K==0 && J<4)
						{
							Fir(Q,Fringe,Fringe.FRandRange(.61f,.94f));
							continue;
						}
						const double H=Fringe.FRandRange(.33f,.78f);
						const double Width=H*Fringe.FRandRange(1.11f,1.51f);
						Rows[3+(J+K)%3].Emplace(FRotator(Fringe.FRandRange(-4,4),Fringe.FRandRange(0,360),Side*3.),
							Q-FVector(0,0,23.),FVector(Width,Width,H));
						AddTree(Q,float(Width*43.));
					}
				}
				// Offset groups beyond the last lantern instead of a wall
				// across the track. The gap narrows with distance.
				for (int Side:{-1,1}) for(int Stand=0;Stand<3;++Stand)
				{
					const double D=6580.+Stand*1230.+Side*260.;
					const double W=Side*(1660.-Stand*305.);
					for(int Tree=0;Tree<5;++Tree)
					{
						const FVector P=Point(D+Fringe.FRandRange(-491,491),W+Side*Fringe.FRandRange(-408,1030));
						if(!ClearGround(P) || !RootRoom(P,231.)) continue;
						const bool Oak=Tree==0 || Tree==3;
						const double Open=FMath::PerlinNoise2D(FVector2D(P)*.00083);
						const double Scale=Fringe.FRandRange(.65f,1.21f);
						const double H=Scale*(.86+.43*Open);
						const double Width=Scale*Fringe.FRandRange(.89f,1.35f);
						Rows[(Oak ? 0 : 3)+Fringe.RandRange(0,2)].Emplace(
							FRotator(Fringe.FRandRange(-5,5),Fringe.FRandRange(0,360),Side*2.+Open*9.),
							P-FVector(0,0,H*26.),FVector(Width,Width,H));
						AddTree(P,float(Width*(Oak ? 62. : 36.)));
					}
				}
				// Arching bracken in the gaps between the scanned broadleaf plants.
				// A single opaque section avoids another alpha-tested layer.
				// Keep its seed independent of tree layout.
				FRandomStream Bracken(73393);
				FRandomStream Scree(39244);
				TArray<FVector> FernVerts,FernNormals;
				TArray<FColor> FernColors;
				TArray<int32> FernFaces;
				auto Rosette=[&](const FVector& Foot,double Radius)
				{
					const double Spin=Bracken.FRandRange(0,360);
					for(int Arm=0;Arm<8;++Arm)
					{
						const FVector Out=FRotator(0,Spin+Arm*137.5,0).Vector();
						const FVector CrossStem=FVector::UpVector^Out;
						const double Length=Radius*Bracken.FRandRange(.74f,1.17f);
						const double Lift=.19+Arm*.071;
						const double Tint=Bracken.FRandRange(.67f,1.08f);
						int32 PreviousStem=INDEX_NONE;
						for(int Node=0;Node<=10;++Node)
						{
							const double U=Node*.1;
							const FVector Mid=Foot-Site.Position+Length*(Out*(U*(1.-.37*Lift))+
								FVector::UpVector*(U*(Lift+1.19*(1.-U))))-FVector(0,0,5.);
							const FVector Normal=(FVector::UpVector-Out*(Lift+1.19-2.38*U)).GetSafeNormal();
							const double Green=Tint*(.47+.53*U);
							const uint8 Wind=uint8(78.*U*U);
							const int I=FernVerts.Num();
							for(int Sign:{-1,1})
							{
								FernVerts.Add(Mid+CrossStem*(Sign*Length*(.013-.011*U)));
								FernNormals.Add(Normal);
								FernColors.Emplace(uint8(37*Green),uint8(73*Green),uint8(19*Green),Wind);
							}
							// The previous two *vertices* are leaf tips after
							// node three. Only bridge consecutive stem edges.
							if(PreviousStem!=INDEX_NONE)
								FernFaces.Append({PreviousStem,PreviousStem+1,I,I,PreviousStem+1,I+1});
							PreviousStem=I;
							if(Node<3) continue;
							const FVector Along=CrossStem^Normal;
							const double Blade=Length*(.048+.151*FMath::Sin(PI*(U-.13)*1.13));
							for(int Sign:{-1,1})
							{
								// Narrow, pointed side leaflets with daylight
								// between pairs and a slightly drooping tip.
								const int Root=I+(Sign>0 ? 1 : 0);
								const FVector Reach=(CrossStem*Sign+Along*(.38+.29*U))*Blade;
								const FVector Ridge=Mid+Reach*.46+Normal*(Blade*.085);
								const FVector Fan=Along*(Blade*.17);
								const FVector LeafNormal=(Normal-CrossStem*(Sign*.23)).GetSafeNormal();
								const int J=FernVerts.Num();
								FernVerts.Append({Ridge-Fan,Mid+Reach-Normal*(Blade*.055),Ridge+Fan});
								FernNormals.Append({LeafNormal,Normal,LeafNormal});
								const FColor Leaf(uint8(24*Green),uint8(66*Green),uint8(18*Green),Wind);
								FernColors.Append({Leaf,FColor(uint8(49*Green),uint8(96*Green),uint8(26*Green),Wind),Leaf});
								if(Sign<0) FernFaces.Append({Root,J,J+2,J,J+1,J+2});
								else FernFaces.Append({Root,J+2,J,J+2,J+1,J});
							}
						}
					}
				};
				// Under the fine bracken, broad, cupped leaves form pockets of
				// deep green around exposed roots. The first arc rises out of
				// the soil, the second curls back over it. Use the same wind
				// section as the fern stems, with almost no motion at the foot.
				FRandomStream Hart(83037);
				auto HartTongue=[&](const FVector& SoilPoint,double Scale)
				{
					const FVector Root=SoilPoint-Site.Position-FVector(0.,0.,3.);
					const double Spin=Hart.FRand()*UE_TWO_PI;
					const double Maturity=Hart.FRandRange(.65f,1.15f);
					for(int J=0;J<8;++J)
					{
						const double Angle=Spin+2.39996*J+Hart.FRandRange(-.28f,.28f);
						const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0.);
						const FVector Side(-Out.Y,Out.X,0.);
						const double Lift=.21+J*.063;
						const double Length=Scale*Hart.FRandRange(42,73);
						const double Span=Length*Hart.FRandRange(.052f,.083f);
						const double Twist=Hart.FRandRange(-.39f,.39f);
						const double Tone=Maturity*(.65+.041*J);
						const int Base=FernVerts.Num();
						for(int Step=0;Step<=3;++Step)
						{
							const double U=Step/3.;
							const FVector Mid=Root+Length*(Out*(U*(1.-.41*Lift))+Side*(Twist*U*U)
								+FVector::UpVector*(U*(Lift+1.08*(1.-U))));
							const FVector Normal=(FVector::UpVector-Out*(Lift+1.08-2.16*U)).GetSafeNormal();
							// Broader at mid-blade, narrower at the drooping end.
							// Cool, shaded undersides break up the bright lamp pools.
							const double Value=Tone*(.34+.66*U);
							const double Width=Span*(Step==1 ? 1. : .71);
							// One buried stem, two folded sections and a single
							// tip. Give the midrib its own normal so a grazing lamp
							// picks out the curve instead of a flat green triangle.
							const int Wings=(Step==0 || Step==3) ? 0 : 1;
							for(int Sign=-Wings;Sign<=Wings;++Sign)
							{
								const double Roll=Twist*(1.-2.*U);
								const double Fold=Sign==0 ? 0. : Width*(.20+.12*Twist*Sign);
								FernVerts.Add(Mid+(Side+Normal*Roll)*(Sign*Width)-Normal*Fold);
								FernNormals.Add((Normal-Side*(Roll-Sign*.24)).GetSafeNormal());
								FernColors.Emplace(uint8((Sign==0?37.+14.*Lift:24.+14.*Lift)*Value),
									uint8((Sign==0?82.:63.+6.*Sign)*Value),
									uint8((26.+10.*Lift)*Value),uint8(64.*U*U));
							}
						}
						FernFaces.Append({Base,Base+2,Base+1,Base,Base+3,Base+2,
							Base+1,Base+2,Base+4,Base+2,Base+5,Base+4,
							Base+2,Base+3,Base+5,Base+3,Base+6,Base+5,
							Base+4,Base+5,Base+7,Base+5,Base+6,Base+7});
					}
				};
				// Banks follow the two edges of the lantern trail. Keep logs
				// out of the attack lanes and bury the rear of each root fan.
				for(const FCartway& Road:Cartways) if(Road.Stop==N)
				{
					// A loose skirt around timber and lamp feet. Keep the same
					// gaps as the pack, including the two lunges at the entrance.
					const int Before=FernFaces.Num();
					auto Pocket=[&](double D,double W,double Size)
					{
						const double Spin=Hart.FRand()*UE_TWO_PI;
						for(int K=0;K<7;++K)
						{
							const double A=Spin+2.39996*K;
							const double Along=D+FMath::Cos(A)*K*22.*Size;
							const double Bank=W+FMath::Sin(A)*K*15.*Size;
							const double Gap=FMath::Abs(Bank-Road.Centre(Along));
							const double Radius=Size*(1.18-.106*K);
							if(Gap<186.+Radius*78.) continue;
							const FVector SoilPoint=Point(Along,Bank);
							if(!StableGround(SoilPoint)) continue;
							// Flatten the outermost growth along the wolves'
							// approach and keep larger crowns on the far side.
							const double Outside=FMath::SmoothStep(310.,720.,FMath::Abs(Bank));
							HartTongue(SoilPoint,Radius*(.53+.47*Outside));
						}
					};
					struct FBrakeFoot {double D,W,Size;};
					constexpr FBrakeFoot Sites[]={
						// Move the first two rosettes out from inside the rocks.
						{38,-286,1.25},{159,397,1.18},{380,-404,1.03},{549,526,.91},
						{717,-594,1.13},{940,631,.86},{1000,-811,1.51},{1250,799,1.28},
						{1480,-716,1.24},{1765,-721,1.13},{1620,883,1.41},{1890,754,1.42},
						{2073,-942,1.34},{2220,1072,1.56},{2750,-679,1.38},{2910,996,1.48},
						{3280,-803,1.2},{3660,644,1.73},{3810,-1060,1.54},{3970,-778,1.38},
						{4190,823,1.61},{4490,-594,1.14},{4790,946,1.54},{5180,-924,1.55},
						// Glossy young leaves around the lamp bases stay below
						// knee height, with a gap at the nearer root cluster.
						{243,-536,.72},{989,568,.83},{1780,-587,.87},{2544,506,.79},
						{3340,-578,.68},{4080,517,.79},{4895,-568,.87}};
					for(const auto& Foot:Sites) Pocket(Foot.D,Foot.W,Foot.Size);
					BankTriangles=(FernFaces.Num()-Before)/3;
					struct FBankBed {double D,W,Heading,Size;int Kind;};
					constexpr FBankBed Beds[]={
						{108,-303,-26,.74,1},{237,332,24,.71,1},
						{436,-421,-33,.91,7},{540,478,30,.86,8},
						{685,-573,-18,1.21,1},{789,592,41,.85,7},
						{1020,-894,-51,1.33,7},{1290,1002,38,1.21,7},
						{1550,-1430,-12,1.48,8},{1950,1250,13,1.27,0},
						{2220,-1530,59,1.09,0},{2630,1590,-34,1.28,8},
						{3160,-1810,21,1.16,8},{3560,1440,-16,1.37,1},
						{4080,-710,-52,.73,1},{4810,1010,-26,.91,7}};
					for(const FBankBed& Bed:Beds)
					{
						const double D=Bed.D,W=Bed.W+Road.Centre(D);
						const FVector P=Point(D,W);
						if(!StableGround(P)) continue;
						const double Side=Bed.W>0. ? 1. : -1.;
						const FVector Up=FVector(Elevation(P.X-75,P.Y)-Elevation(P.X+75,P.Y),
							Elevation(P.X,P.Y-75)-Elevation(P.X,P.Y+75),150.).GetSafeNormal();
						const FQuat Grade=FQuat::FindBetweenNormals(FVector::UpVector,Up);
						// The two nearest rocks form a low, tilted shelf where
						// the trail cuts the bank. Sink the edge facing the path.
						const bool Shelf=Bed.Kind==1 && D<300.;
						const FQuat Turn=Grade*FRotator(Shelf ? Side*9. : 0.,Site.Yaw+Bed.Heading,
							Shelf ? -Side*13. : 0.).Quaternion();
						const bool Root=Bed.Kind==7,Log=Bed.Kind==8;
						const double Sink=Root ? 14. : Log ? 6. : Shelf ? 18. : Bed.Kind==0 ? 14. : 9.;
						const double Rise=Root ? (D<900. ? .59 : .81) : Log ? 1.07 : Bed.Kind==0 || Shelf ? .61 : .78;
						Layer[Bed.Kind].Emplace(Turn,P-Up*(Sink*Bed.Size),FVector(1.,.89,Rise)*Bed.Size);
						// Half-submerged mossy shelves under the exposed root fans.
						// Their smaller fragments break up the silhouette on the downhill side.
						if(Root || Log)
						{
							const double Outcrop=D+Scree.FRandRange(-134,134);
							const double Ledge=W+Side*Scree.FRandRange(80,181);
							for(int Chip=0;Chip<3;++Chip)
							{
								const double Run=Outcrop+Chip*59.;
								const double Bank=Ledge+Scree.FRandRange(-42,42);
								const FVector Foot=Point(Run,Bank);
								if(!StableGround(Foot) || FMath::Abs(Bank-Road.Centre(Run))<465.) continue;
								const double Size=Bed.Size*Scree.FRandRange(.68f,1.19f)/(1.+Chip*.66);
								const FQuat Spin=FRotator(0,Site.Yaw+Scree.FRandRange(-54,54),0).Quaternion();
								Layer[Chip%2].Emplace(Grade*Spin,Foot-Up*(12.*Size),FVector(1.34,.81,.58)*Size);
							}
						}
						for(int Patch=0;Patch<3 && D<3200.;++Patch)
						{
							const double Run=D+Bracken.FRandRange(-88,88)+Patch*57.;
							const double Bank=W+Side*(Patch==0 ? -67. : Bracken.FRandRange(91,192));
							FVector Foot=Point(Run,Bank);
							if(!StableGround(Foot) || FMath::Abs(Bank-Road.Centre(Run))<=305.) continue;
							// The timber hides the rear rosettes from road height.
							// Bring one of each distant group onto the shaded verge,
							// leaving the fighting lane and the lamp pools open.
							const double Radius=Bracken.FRandRange(40,81)*(Patch==2 ? .63 : 1.);
							if(Patch==1 && D>580.)
							{
								// The middle bend passes the pack's fighting
								// line. Seat its left-hand ferns behind it.
								const double Verge=(Side<0. && D>2800. && D<3700. ? 756. : 488.)+
									82.*FMath::Sin(D*.012+Side);
								const FVector EdgePlant=Point(Run,Road.Centre(Run)+Side*Verge);
								if(StableGround(EdgePlant)) Foot=EdgePlant;
							}
							Rosette(Foot,Radius);
						}
						// Two full fern fans replace four small plants per bed.
						// Seat the lower fronds across the edges of the timber.
						for(int J:{-1,1})
						{
							const double Along=D+J*Fringe.FRandRange(49,108)*Bed.Size;
							const double AcrossBank=W+Side*Fringe.FRandRange(-63,79);
							const FVector Floor=Point(Along,AcrossBank);
							if(!StableGround(Floor) || FMath::Abs(AcrossBank-Road.Centre(Along))<267.) continue;
							const double Size=Fringe.FRandRange(1.19f,1.92f)*(J<0 ? .82 : 1.);
							// Open the fans over the litter without raising their
							// roots or growing the leaves across the walking line.
							const double Spread=1.+.38*FMath::SmoothStep(267.,480.,FMath::Abs(AcrossBank-Road.Centre(Along)));
							Layer[2].Emplace(Grade*FRotator(0,Fringe.FRandRange(0,360),0).Quaternion(),
								Floor-Up*4.,FVector(Size*Spread,Size*Spread*.93,Size*1.14));
						}
					}
				}
				if(!FernFaces.IsEmpty())
				{
					auto* Ferns=NewObject<UProceduralMeshComponent>(this);
					Ferns->SetupAttachment(RootComponent);
					Ferns->SetRelativeLocation(Site.Position);
					Ferns->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Ferns->SetCanEverAffectNavigation(false);
					Ferns->SetCastShadow(false);
					Ferns->SetCullDistance(6100.f);
					Ferns->CreateMeshSection(0,FernVerts,FernFaces,FernNormals,TArray<FVector2D>(),FernColors,TArray<FProcMeshTangent>(),false);
					auto* Fronds=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTile"));
					Ferns->SetMaterial(0,Fronds ? Fronds : DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
					Ferns->RegisterComponent();
				}
			}
			for (int Stand=0;Stand<21;++Stand)
			{
				const double D=Seed.FRandRange(-3800,13600);
				const double W=(Stand%2 ? -1. : 1.)*Seed.FRandRange(1950,7900);
				const int Family=Stand%4 ? 3 : 0;
				for (int T=0;T<7;++T)
				{
					const double Lateral=W+Seed.FRandRange(-1420,1420);
					const FVector P=Point(D+Seed.FRandRange(-1440,1440),Lateral);
					if (FMath::Abs(Lateral)<1150 || FVector::DistSquared2D(P,Site.Position)<FMath::Square(2800.) || !ClearGround(P)) continue;
					if (N==26 && !RootRoom(P,192.)) continue;
					const float Size=Seed.FRandRange(.53f,1.39f);
					if (Family && FMath::Abs(Lateral)<3800 && T<4)
					{
						Fir(P,Seed,Size*.63f);
						continue;
					}
					Rows[Family+Seed.RandRange(0,2)].Emplace(FRotator(0,Seed.FRandRange(0,360),0),P-FVector(0,0,37*Size+10),FVector(Size,Size,Size*Seed.FRandRange(.87f,1.15f)));
					AddTree(P,Size*(Family ? 36 : 62));
				}
			}
			if (N==2 || N==9)
			{
				// Stagger the low canopy beyond the lantern walk. Preserve
				// the trail and use existing oak batches for both age groups.
				FRandomStream Margin(6789*N);
				for (int Clump=0;Clump<4;++Clump)
				{
					// Lower crowns just beyond the last lamp break the
					// horizon visible through the checkpoint. Keep roots
					// clear of the track, including the caravan turn.
					const double D=N==2 ? 5890.+1370.*Clump : 6900.+1170.*Clump;
					const double W=(Clump%2 ? -1. : 1.)*Margin.FRandRange(520,1040);
					for (int J=0;J<4;++J)
					{
						const double Offset=N==2 && J==0 ? (W>0. ? 1. : -1.)*(444.+Clump*48.) :
							W+Margin.FRandRange(-455,455);
						const FVector P=Point(D+Margin.FRandRange(-685,685),Offset);
						if (FMath::Abs(Offset)<410. || !ClearGround(P) || !RootRoom(P,174.)) continue;
						const float H=Margin.FRandRange(.22f,.51f)*(J==0 ? 1.56f : 1.f);
						const float Width=H*Margin.FRandRange(1.28f,1.68f);
						// Alternate the spreading oaks with low-skirted spruce
						// using the existing distant canopy batches.
						const int Variant=(J+Clump)%3+(N==2 && J%2==0 ? 3 : 0);
						Rows[Variant].Emplace(FRotator(Margin.FRandRange(-7,7),Margin.FRandRange(0,360),0),
							P-FVector(0,0,24.),FVector(Width,Width*.79,H));
						AddTree(P,Width*(Variant>=3 ? 36.f : 53.f));
					}
				}
			}
			// Screen the bright gap beneath the rear canopy with a loose,
			// staggered layer of young evergreens beyond the hunt.
			for (int T=0;T<18;++T)
			{
				const double W=(T%2 ? 1. : -1.)*Seed.FRandRange(530,3100);
				const FVector P=Point(Seed.FRandRange(4750,8640),W);
				if (ClearGround(P) && (N!=26 || RootRoom(P,159.))) Fir(P,Seed,Seed.FRandRange(.23f,.58f));
			}
			// Below the canopy, a few unevenly spaced groups of young
			// broadleaves soften the bright line between ground and trunks.
			// Keep the silhouettes below the older crowns and off the road.
			for (int Group=0;Group<7;++Group)
			{
				const double Along=Edge.FRandRange(4350,8810);
				const double Lateral=(Group%2 ? 1. : -1.)*Edge.FRandRange(1130,5310);
				for (int J=0;J<3;++J)
				{
					const double W=Lateral+Edge.FRandRange(-531,531);
					const FVector P=Point(Along+Edge.FRandRange(-612,612),W);
					if (FMath::Abs(W)<850 || !ClearGround(P) || !RootRoom(P,185.)) continue;
					const float H=Edge.FRandRange(.16f,.39f);
					const float Width=H*Edge.FRandRange(1.19f,1.62f);
					Rows[(Group+J)%3].Emplace(FRotator(Edge.FRandRange(-7,7),Edge.FRandRange(0,360),0),
						P-FVector(0,0,32.),FVector(Width,Width*.86f,H));
					AddTree(P,Width*54.f);
				}
			}
			if(N==26)
			{
				// From the shoulder camera the ridge rises through the opening
				// between the last two oaks. Stagger low, spreading firs below
				// the taller stems so only boughs overlap that sightline.
				// The road ends at 58 m. Leave the centre open past the rise.
				struct FRidgeFir { double D,W,Width,Height,Yaw; };
				constexpr FRidgeFir RidgeFirs[]={
					{9560,-465,1.07,.46,32}, {11440,515,1.12,.58,219},
					{13300,-518,1.24,.79,103}, {14850,558,.94,1.09,288},
					{6940,-1320,.58,.27,193}, {7520,1250,.68,.33,73},
					{8020,-795,.64,.77,311}, {8830,886,.82,.43,151},
					{10610,-1060,.97,1.13,255}, {12190,1220,.71,.86,17},
					{12810,-1490,.55,.37,130}, {15400,-915,.80,1.19,235}};
				for(int J=0;J<int(UE_ARRAY_COUNT(RidgeFirs));++J)
				{
					const auto& Tree=RidgeFirs[J];
					const double Side=Tree.W<0. ? -1. : 1.;
					// Search along the bank when a wild trunk already occupies
					// the chosen spot. Never move a replacement into the lane.
					for(double Shift:{0.,318.,-354.,652.,-719.})
					{
						const FVector P=Point(Tree.D+Shift,Tree.W);
						if(!ClearGround(P) || !RootRoom(P,178.)) continue;
						const FVector Lean=(FVector::UpVector-Across*(Side*(.026+.014*(J%4)))+
							Axis*(J%2 ? .036 : -.019)).GetSafeNormal();
						const FQuat Pose=FQuat::FindBetweenNormals(FVector::UpVector,Lean)*
							FRotator(0,Site.Yaw+Tree.Yaw,0).Quaternion();
						Rows[3+J%3].Emplace(Pose,P-FVector(0,0,Tree.Height*29.),
							FVector(Tree.Width,Tree.Width*.91,Tree.Height));
						AddTree(P,float(Tree.Width*43.));
						break;
					}
				}
			}
		}
		const int FirstScatterFern=Layer[2].Num();
		for (int G=0;G<(Wood ? 38 : 16);++G)
		{
			const bool NearVale=N==22 && G<4;
			const double D=NearVale ? 680.+580.*G : Seed.FRandRange(-1850,7550);
			const double W=(G%2 ? -1. : 1.)*(NearVale ? 860.+146.*G : Seed.FRandRange(1010,4380));
			const double Strike=Seed.FRandRange(-35,35);
			const float Mass=Seed.FRandRange(.75f,1.62f)*(N==22 ? .72f : .82f);
			for (int J=0;J<11;++J)
			{
				const double Spread=J*46.;
				const double Lateral=W+Seed.FRandRange(-.51f,.51f)*Spread;
				const FVector P=Point(D+Spread*Seed.FRandRange(-1,1),Lateral);
				if (!ClearGround(P) || FMath::Abs(Lateral)<(NearVale ? 440. : 650.)) continue;
				const bool Rock=J<4 && (!Wood || G%3==0);
				const int K=Rock ? J%2 : (Wood ? (J==0 ? 4 : J%4==1 ? 3 : 2) : (J==4 ? 3 : 6));
				const float S=Rock ? Mass*(1.f-J*.21f) : Seed.FRandRange(.67f,1.46f);
				Layer[K].Emplace(FRotator(0,Rock ? Strike+Seed.FRandRange(-15,15) : Seed.FRandRange(0,360),0),
					P-FVector(0,0,S*(Rock ? 22. : 5.)),FVector(S,S,Rock ? S*.85 : S));
			}
		}
		if(N==26 && IsBrackenPreview(BankFern))
		{
			// Relocate existing Bracken9 fans, rather than adding a row of
			// new instances along the lamps. Lower, fuller rosettes flank
			// the foreground stones. Leave both attack lanes open.
			struct FVergeFan { double Run,Offset,Size; };
			constexpr FVergeFan Fans[]={
				{-194,271,1.28},{-121,243,.82},{-98,-276,1.34},
				{-28,-221,.88},{-15,375,1.68},{26,296,1.22},
				{15,-274,1.58},{69,-362,1.79},{85,-238,1.02},
				{116,303,1.64},{181,259,.97},{230,397,1.52},
				{192,-364,1.34},{215,-278,1.16},{290,440,1.75},
				{342,-312,.91},{398,-356,1.52},{518,-287,.81},
				{474,347,1.16},{509,311,.87},{591,-397,1.45},
				{652,426,1.24},{704,372,.88},{938,-661,1.38},
				{1030,599,1.53},{1141,521,.91},{1222,-855,1.62},
				{2090,-623,1.47},{2180,-575,.87},{2512,704,1.38},
				{2310,635,1.33},{2480,-884,1.71},{2612,-759,1.32},
				{2785,728,1.73},{2811,613,.88},{3199,-910,1.49},
				{3803,-754,1.75},{3920,888,1.45},{4123,970,1.91}};
			int SourceIndex=FirstScatterFern+2;
			for(const FCartway& Road:Cartways) if(Road.Stop==N)
			for(const FVergeFan& Fan:Fans)
			{
				if(!Layer[2].IsValidIndex(SourceIndex)) break;
				const FVector Base=Point(Fan.Run,Road.Centre(Fan.Run)+Fan.Offset);
				if(!StableGround(Base)) continue;
				auto& Pose=Layer[2][SourceIndex];
				Pose.SetTranslation(Base-FVector(0,0,3.*Fan.Size));
				const double Open=FMath::SmoothStep(224.,540.,FMath::Abs(Fan.Offset));
				// The asymmetrical outer frond extends 78 cm before the
				// final .82 import compensation. Keep low tips off the rut.
				const double Spread=FMath::Min(Fan.Size*(1.07+.14*Open),(FMath::Abs(Fan.Offset)-136.)/80.);
				Pose.SetScale3D(FVector(Spread,Spread*.91,Fan.Size*(.56+.29*Open)));
				SourceIndex+=4;
			}
			UE_LOG(LogTemp,Display,TEXT("BrackenPreview redistributed %d Hollowpine fans"),(SourceIndex-FirstScatterFern-2)/4);

			// Copper leaves settle against ferns and logs. Their source
			// footprint is two metres across. Spacing them at regular
			// intervals on the wheel tracks produced dark dotted lines.
			// Taller hazel stays outside the lamp pools and first two attackers.
			TArray<FTransform> Litter, Hazel;
			for (const FCartway& Road : Cartways) if (Road.Stop == N)
			{
				FRandomStream Fall(85231);
				// Offset from the actual winding track. Much of the old litter
				// was buried inside boulders or directly under large ferns.
				// Carry it out into the gaps between the rushes in short drifts.
				constexpr double Drifts[][2]={
					{-159,278},{-92,237},{-74,-237},{-14,-264},{28,221},
					{62,248},{101,-226},{169,-239},{256,268},{294,-303},
					{377,229},{404,278},{501,-231},{606,-275},{672,236},
					{763,294},{842,242},{893,-278},{1024,-218},{1130,312},
					{1280,-286},{1377,-346},{1621,242},{1756,283},{1871,-315},
					{2053,246},{2310,344},{2382,269},{2443,-233},{2604,-356},
					{2889,348},{3194,289},{3213,-268},{3670,315}};
				for (const auto& Drift:Drifts)
				{
					const FVector SoilPoint=Point(Drift[0],Road.Centre(Drift[0])+Drift[1]);
					if (!StableGround(SoilPoint)) continue;
					const FVector Up=FVector(Elevation(SoilPoint.X-45,SoilPoint.Y)-Elevation(SoilPoint.X+45,SoilPoint.Y),
						Elevation(SoilPoint.X,SoilPoint.Y-45)-Elevation(SoilPoint.X,SoilPoint.Y+45),90.).GetSafeNormal();
					const FQuat Tilt=FQuat::FindBetweenNormals(FVector::UpVector,Up);
					const double Scale=FMath::Min(1.,(FMath::Abs(Drift[1])-121.)/145.);
					const double Yaw=Site.Yaw+Fall.FRandRange(-44,44);
					const double Length=Fall.FRandRange(.82f,1.06f);
					const double Width=Fall.FRandRange(.54f,.91f);
					Litter.Emplace(Tilt*FRotator(0.,Yaw,0.).Quaternion(),
						SoilPoint+Up*.56,FVector(Length*Scale,Width*Scale,.78));
				}
				struct FBrake { double D,W,Scale; };
				constexpr FBrake Pockets[]={
					{740,-615,.55},{1060,-833,.85},{1175,769,.72},
					{1900,-939,.89},{2340,1110,1.11},{3330,-923,1.24}};
				for (const auto& Pocket : Pockets)
				{
					const FVector SoilPoint=Point(Pocket.D,Pocket.W);
					if (StableGround(SoilPoint))
						Hazel.Emplace(FRotator(0.,Fall.FRandRange(0,360),0.), SoilPoint-FVector(0,0,2.),
							FVector(1.18,1.,.79)*Pocket.Scale);
				}
			}
			const FString Understory=TEXT("ArtExpansion/Forest/Distance/Understory/Understory/StaticMeshes/");
			auto* Leaf=BankFern->GetMaterial(0);
			int32 Budget=PlantAccents(*this,Understory+TEXT("TrailingIvy"),IvyAnchors,Leaf,1276,260,6100);
			Budget+=PlantAccents(*this,Understory+TEXT("HazelBrake"),Hazel,Leaf,2156,161,4650);
			Budget+=PlantAccents(*this,Understory+TEXT("CopperLitter"),Litter,
				DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")),270,5,2650);
			// Each fourth spare fan costs 1188 triangles. Indices 2,6,10...
			// belong to the verge redistribution above and must stay untouched.
			TradeScatter(Layer[2], FirstScatterFern, 4, FMath::DivideAndRoundUp(Budget+BankTriangles,1188));
			UE_LOG(LogTemp,Display,TEXT("Hollowpine verge triangles=%d"),BankTriangles);
		}
		if (N!=22) continue;
		if(FParse::Param(FCommandLine::Get(),TEXT("HeatherPreview")))
		{
			// The flower spikes and stems share a material. Their colours
			// come from COLOR_0, so do not draw a white fallback if absent.
			auto* Heather=DBAssets::Find<UStaticMesh>(TEXT("ArtExpansion/Grasslands/Sunfield/Sunfield/StaticMeshes/SF_Heather"));
			auto* Paint=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTuft"));
			const auto* Render=Heather ? Heather->GetRenderData() : nullptr;
			const auto* Lod=Render && Render->LODResources.Num() ? &Render->LODResources[0] : nullptr;
			const double HeightCM=Heather ? Heather->GetBoundingBox().GetSize().Z : 0.;
			if(!Paint || !Lod || !Lod->VertexBuffers.ColorVertexBuffer.GetNumVertices() ||
				Lod->Sections.Num()!=1 || Lod->Sections[0].NumTriangles>4500 || HeightCM<35. || HeightCM>50.)
			{
				UE_LOG(LogTemp,Warning,TEXT("HeatherPreview skipped. Check SF_Heather mesh, vertex colours, size and windgrass material."));
			}
			else
			{
				// Keep the clumps on the banks of the winding track and
				// leave the diagonal gate approach clear.
				struct FHeatherPlant { double Run,Offset,Size,Turn; };
				constexpr FHeatherPlant Drifts[]={
					{64,-258,1.09,53},{102,-215,.84,176},{139,-283,1.27,298},
					{202,302,1.15,106},{239,355,.89,241},
					{480,-345,1.04,19},{514,-297,1.29,133},{564,-386,.81,324},
					{3264,427,1.44,116},{3322,454,1.13,335},{3356,395,.92,41},
					{3870,-381,1.31,25},{3925,-415,1.49,149},{3974,-366,1.19,256},
					{4240,-636,1.24,41},{4304,-585,1.42,284},{4356,-612,.94,190}};
				// These offsets are relative to the rock seam at (5590,-1330),
				// not the track. Leave room for its fragments to the northwest.
				constexpr FHeatherPlant BankDrifts[]={
					{5390,474,1.10,71},{5448,413,1.31,142},{5479,472,.92,301},
					{5613,277,1.26,243},{5670,245,1.06,58},{5698,322,.87,173}};
				auto AddDrift=[&](const TCHAR* Key,const FCartway& Track,const auto& Group,bool AtRock)
				{
					TArray<FTransform> Poses;
					for(const FHeatherPlant& Plant:Group)
					{
						const double RoadW=Track.Centre(Plant.Run);
						const double W=(AtRock ? -1330. : RoadW)+Plant.Offset;
						const FVector Foot=Point(Plant.Run,W);
						if(!ClearGround(Foot) || FMath::Abs(W-.261*Plant.Run)<162. || FMath::Abs(W-RoadW)<185.) continue;
						const FVector Normal=FVector(Elevation(Foot.X-40,Foot.Y)-Elevation(Foot.X+40,Foot.Y),
							Elevation(Foot.X,Foot.Y-40)-Elevation(Foot.X,Foot.Y+40),80.).GetSafeNormal();
						const FQuat Turn=FQuat::FindBetweenNormals(FVector::UpVector,Normal)*
							FRotator(0,Site.Yaw+Plant.Turn,0).Quaternion();
						Poses.Emplace(Turn,Foot-Normal*2.,FVector(Plant.Size));
					}
					if(Poses.IsEmpty()) return int32(0);
					auto* Flowers=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
					Batches.Add(Key,Flowers);
					Flowers->SetupAttachment(RootComponent);
					Flowers->SetStaticMesh(Heather);
					Flowers->SetMaterial(0,Paint);
					Flowers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Flowers->SetCanEverAffectNavigation(false);
					Flowers->SetCastShadow(false);
					Flowers->SetCullDistances(1500,2250);
					Flowers->RegisterComponent();
					Flowers->AddInstances(Poses,false,true);
					return Poses.Num();
				};
				for(const FCartway& Track:Cartways) if(Track.Stop==N)
				{
					const int32 NearCount=AddDrift(TEXT("ValeHeatherPreview"),Track,Drifts,false);
					const int32 BankCount=AddDrift(TEXT("ValeBankHeatherPreview"),Track,BankDrifts,true);
					UE_LOG(LogTemp,Display,TEXT("HeatherPreview Vale plants=%d height=%.1f cm material=%s"),NearCount,HeightCM,*Paint->GetName());
					UE_LOG(LogTemp,Display,TEXT("HeatherPreview Vale bank plants=%d"),BankCount);
				}
			}
		}
		// Frame the trail with glacial erratics. Normalise by the imported
		// bounds, since individual rock sets have different pivots and sizes.
		if (auto* Boulder=DBAssets::Mesh(TEXT("boulder_01")))
		{
			TArray<FTransform> LooseRockTransforms;
			const auto Bounds=Boulder->GetBounds();
			const FCartway& ValeTrack=Cartways[UE_ARRAY_COUNT(Cartways)-1];
			auto* Shrub=DBAssets::Mesh(Kinds[3]);
			const bool UseSunfield=FParse::Param(FCommandLine::Get(),TEXT("HeatherPreview"));
			const FString Sunfield=TEXT("ArtExpansion/Grasslands/Sunfield/Sunfield/StaticMeshes/");
			// The two exposed seams flank the view from the cartway. Keep
			// the handoff stones' own granite normals and packed roughness.
			// Their non-instanced materials only need two individual draws.
			auto Outcrop=[&](const TCHAR* Name,const FVector& P,FRotator Pose,double Radius)
			{
				if(!UseSunfield) return false;
				auto* Rock=DBAssets::Find<UStaticMesh>(Sunfield+Name);
				const auto* Data=Rock ? Rock->GetRenderData() : nullptr;
				if(!Data || !Data->LODResources.Num() || !Rock->GetMaterial(0)) return false;
				const auto& Parts=Data->LODResources[0].Sections;
				const auto Extents=Rock->GetBounds();
				if(Parts.Num()!=1 || Parts[0].NumTriangles>5200 || Extents.BoxExtent.GetMin()<30.) return false;
				// A shallow dip follows the talus seam, with the bottom half
				// buried in the slope rather than balanced on the highest point.
				Pose.Pitch*=.57;
				Pose.Roll*=.53;
				const FVector Scale=FVector(.85*Radius,.52*Radius,.43*Radius)/Extents.BoxExtent;
				const FVector Centre=P+FVector(0,0,.07*Radius);
				auto* RockFace=NewObject<UStaticMeshComponent>(this);
				RockFace->SetupAttachment(RootComponent);
				RockFace->SetStaticMesh(Rock);
				RockFace->SetRelativeTransform(FTransform(Pose,Centre-Pose.RotateVector(Scale*Extents.Origin),Scale));
				RockFace->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				RockFace->SetCanEverAffectNavigation(false);
				RockFace->SetCastShadow(!Fast);
				RockFace->SetCullDistance(14200.f);
				RockFace->RegisterComponent();
				UE_LOG(LogTemp,Display,TEXT("Vale outcrop %s triangles=%u"),Name,Parts[0].NumTriangles);
				return true;
			};
			TArray<FTransform> FieldBrush[2],LegacyBrush[2];
			struct FValeBank { double D,W,Size,Strike; };
			const FValeBank Banks[]={
				{630,-325,52,-24},{1160,-595,233,-34},{1510,-872,152,-17},
				{2470,1280,292,27},{2990,1510,122,5},{4090,-2220,339,-23},
				{4700,2070,215,48},{5590,-1330,150,-56},{7250,3370,315,31},
				{8460,-2910,245,-6},{9360,4630,183,39}};
			FRandomStream Talus(2103);
			for (const FValeBank& Bank:Banks)
			{
				const bool Exposed=Bank.D==1160. || Bank.D==2470.;
				const double Side=Bank.W<0 ? -1. : 1.;
				const FVector Seam=FRotator(0,Bank.Strike,0).Vector();
				// Broken seams of stone, grading down into scree at both ends.
				for(int K=0;K<6;++K)
				{
					const double Size=Bank.Size/(1.+K*.58);
					const double Drift=(K%2 ? 1. : -1.)*FMath::Sqrt(double(K))*Bank.Size;
					const double D=Bank.D+Seam.X*Drift;
					const double W=Bank.W+Seam.Y*Drift+Talus.FRandRange(-.24f,.24f)*Bank.Size;
					const FVector P=Point(D,W);
					if (!ClearGround(P) || FMath::Abs(W-ValeTrack.Centre(D))<170.+Size ||
						FMath::Abs(W-.261*D)<125.+Size || Bounds.BoxExtent.GetMin()<1.) continue;
					const FRotator Rot(Talus.FRandRange(-16,18),Site.Yaw+Bank.Strike+Talus.FRandRange(-27,27),Talus.FRandRange(-19,13));
					const FVector Scale=FVector(Size,.69*Size,Talus.FRandRange(.52f,.84f)*Size)/Bounds.BoxExtent;
					if(Exposed && K==0 && Outcrop(Side<0 ? TEXT("SF_SplitStone") : TEXT("SF_Erratic"),P,Rot,Size))
						continue;
					LooseRockTransforms.Emplace(Rot,P-Rot.RotateVector(Bounds.Origin*Scale)+FVector(0,0,Size*.045),Scale);
				}
				if (Bank.D>4850.) continue;
				// Low woody cover and violet blooms hug the sheltered lip.
				for(int Pocket=0;Pocket<3;++Pocket)
				{
					const double Along=Bank.D+Bank.Size*(Pocket-1)*.87+Talus.FRandRange(-54,54);
					const double Inset=Bank.W-Side*Bank.Size*Talus.FRandRange(.64f,1.08f);
					for(int J=0;J<20;++J)
					{
						const double D=Along+Talus.FRandRange(-108,108);
						const double W=Inset-Side*Talus.FRandRange(-25,104);
						const FVector P=Point(D,W);
						if (!ClearGround(P) || FMath::Abs(W-ValeTrack.Centre(D))<(J<2 ? 258. : 169.) ||
							FMath::Abs(W-.261*D)<138.) continue;
						const FRotator Pose(0,Talus.FRandRange(0,360),0);
						if (J<2 && Shrub)
						{
							const auto Bush=Shrub->GetBounds();
							if (Bush.BoxExtent.GetMin()<1.) continue;
							// Scale near-bank leaves to the height of the seed heads.
							// Use bank position so their size never changes during a run.
							const double Span=Talus.FRandRange(43,87)*FMath::Lerp(.44,1.,FMath::SmoothStep(800.,2300.,Bank.D));
							const FVector Scale=FVector(Span,.84*Span,.48*Span)/Bush.BoxExtent;
							const FVector Foot=Bush.Origin-FVector(0,0,Bush.BoxExtent.Z);
							const FTransform Original(Pose,P-Pose.RotateVector(Foot*Scale)-FVector(0,0,8),Scale);
							if(!UseSunfield || Bank.D<900.)
							{
								Layer[3].Add(Original);
								continue;
							}
							// Separate the smaller summer growth from the old
							// woody stems. Leave one end of the rock uncovered.
							const int Species=Side<0 ? 0 : 1;
							LegacyBrush[Species].Add(Original);
							if(J==0 && Pocket!=1)
							{
								const double Reach=FMath::Clamp(.66+Span*.011,.87,1.63);
								FieldBrush[Species].Emplace(Pose,P-FVector(0,0,6.),
									FVector(Reach,Reach*.89,Reach*(Pocket==0 ? .95 : .72)));
							}
						}
						else Layer[6].Emplace(Pose,P-FVector(0,0,4),FVector(Talus.FRandRange(1.32f,2.17f)));
					}
				}
			}
			for(int Species=0;Species<2;++Species)
			{
				if(LegacyBrush[Species].IsEmpty()) continue;
				const FString Path=Sunfield+(Species ? TEXT("SF_Blackthorn") : TEXT("SF_Bilberry"));
				// Three old masked shrubs cost 6903 triangles, one new
				// solid shrub costs at most 5712. Keep the earlier placements
				// intact when the matching mesh or material is unavailable.
				auto& Poses=FieldBrush[Species];
				const int Cost=Species ? 4992 : 5712;
				const int Limit=LegacyBrush[Species].Num()*2301/Cost;
				if(Poses.Num()>Limit) Poses.SetNum(Limit);
				if(!PlantAccents(*this,Path,Poses,TuftMaterial(),Cost,70.3f,5400))
					Layer[3].Append(LegacyBrush[Species]);
			}
			auto* Rocks=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Rocks->SetupAttachment(RootComponent);
			Rocks->SetStaticMesh(Boulder);
			Rocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rocks->SetCullDistances(10600,14200);
			// HISM uses the cluster's average bounds. A few very large
			// erratics kept most of the smaller scree at full detail.
			if(Fast && Boulder->GetNumLODs()==3) Rocks->SetLODDistanceScale(.58f);
			Rocks->RegisterComponent();
			Rocks->AddInstances(LooseRockTransforms,false,true);
		}
		// Keep the more detailed fir meshes on the near shoulders. Vary the
		// position and the reach of each stand independently on each bank.
		FRandomStream Grove(527718);
		const FVector GateDirection=FRotator(0,8.,0).Vector();
		auto Plantable=[&](double D,double W,const FVector& P)
		{
			// Keep the gatehouse court open. The sightline follows the arch's
			// own bearing for another 29 metres beyond the clearing.
			const FVector FromGate(D-15500.,W-4050.,0.);
			const double Beyond=FromGate|GateDirection;
			if (FromGate.SizeSquared2D()<FMath::Square(2300.) ||
				(Beyond>0. && Beyond<5200. &&
				 FMath::Abs(FromGate.Y*GateDirection.X-FromGate.X*GateDirection.Y)<950.)) return false;
			// A winding opening down the valley, plus a notch for the watchtower.
			const double Gap=370.+FMath::Max(0.,10300.-D)*.096+
				410.*FMath::SmoothStep(12000.,15700.,D);
			if ((D<17800. && FMath::Abs(W-770.*FMath::Sin(D*.00062))<Gap) ||
				(D<16300. && FMath::Abs(W-D*(4050./15500.))<430.+D*.04)) return false;
			if (!ClearGround(P) || FMath::Abs(Elevation(P.X,P.Y+150.)-P.Z)>78.) return false;
			// Reuse the collision grid instead of comparing every new tree
			// with all the earlier ones. The caller registers each accepted root.
			const auto Key=Cell(P);
			const double Spacing=D<14000. ? 245. : 188.;
			for (int X=-1;X<=1;++X) for (int Y=-1;Y<=1;++Y)
				if (const auto* Neighbours=Trunks.Find(Key+FIntPoint(X,Y)))
					for (const auto& Nearby:*Neighbours)
						if ((Nearby.Centre-FVector2D(P)).SizeSquared()<Spacing*Spacing) return false;
			return true;
		};
		// The open banks of the Vale favour broad spreading oaks.
		// Alternate isolated old pollards and younger trees among the firs.
		auto ValeOak=[&](const FVector& P,FRandomStream& Seedling,double H,bool Old)
		{
			const double W=H*Seedling.FRandRange(1.04f,1.37f);
			const FRotator Tilt(Seedling.FRandRange(-5,5),Seedling.FRandRange(0,360),Seedling.FRandRange(-4,4));
			const int Variant=Old ? Seedling.RandRange(8,9) : Seedling.RandRange(0,2);
			Rows[Variant].Emplace(Tilt,P-FVector(0,0,20.+H*21.),FVector(W,W*.89,H));
			AddTree(P,float(W*62.));
		};
		FRandomStream EdgeOaks(91417);
		for (int I=0;I<3;++I)
		{
			const double D=I==0 ? 3840. : I==1 ? 5570. : 7360.;
			const double W=I==0 ? -1970. : I==1 ? 2950. : -2410.;
			const FVector P=Point(D,W);
			if (Plantable(D,W,P)) ValeOak(P,EdgeOaks,I==0 ? .86 : .69,true);
		}
		for(int Group=0;Group<11;++Group)
		{
			const double Along=Grove.FRandRange(3900,10600);
			const double Rim=(Group%2?1:-1)*(Along*.48+Grove.FRandRange(100,2340));
			for(int J=0;J<9;++J)
			{
				const double D=Along+Grove.FRandRange(-1270,1270),W=Rim+Grove.FRandRange(-1280,1280);
				const FVector Tree=Point(D,W);
				if (FMath::Abs(W)<D*.23+510. || !Plantable(D,W,Tree)) continue;
				if ((Group%3==1 && J<6) || J==8)
					ValeOak(Tree,EdgeOaks,EdgeOaks.FRandRange(.30f,.78f),false);
				else
				{
					// Shorter, wind-shaped crowns on the exposed meadow side.
					// Vary only height, keeping the original roots and trunk radii.
					const float Size=Grove.FRandRange(.41f,.91f)*(J<5 ? .89f : .51f);
					const float Shelter=FMath::SmoothStep(-.45f,.45f,
						FMath::PerlinNoise2D(FVector2D(Tree)*.00091));
					const float Aspect=(J<5 ? .70f : .79f)+.19f*Shelter;
					// Keep dense modelled forks nearest the road. Alternate
					// those with fine needles along the exposed upper shoulder.
					const bool Upper=D*D+W*W>FMath::Square(6100.) && (Group+J)%3!=0;
					Fir(Tree,Grove,Size,Aspect,Upper ? (Group+2*J)%3 : -1);
				}
			}
		}
		// The default woodland excludes an entire 110 m circle around
		// the Vale. A side view from the caravan therefore saw an empty
		// shelf behind the first oaks. Tuck an irregular return of young
		// trees into that shelf, using the low-detail forest batches.
		FRandomStream ReturnWood(907252);
		for (int Cluster=0;Cluster<4;++Cluster)
		{
			const double Run=-4760.+2460.*Cluster;
			const double Bank=ReturnWood.FRandRange(7340,9520);
			for(int J=0;J<5;++J)
			{
				const double D=Run+ReturnWood.FRandRange(-1190,1190);
				const double W=Bank+ReturnWood.FRandRange(-920,920);
				const FVector P=Point(D,W);
				if(!Plantable(D,W,P)) continue;
				// Mix mature field oaks and slim, asymmetric young firs.
				// Vary the crown width separately from the leader's height.
				const int Variant=J==1 || J==4 ? (J+Cluster)%3 : 3+(J+Cluster)%3;
				const float H=ReturnWood.FRandRange(.47f,1.07f)*(J==4 ? .53f : J==2 ? 1.18f : 1.f);
				const float Width=H*ReturnWood.FRandRange(.81f,1.26f)*(Variant<3 ? 1.31f : .82f);
				const double Lean=(J-2)*2.4+Cluster*1.1;
				const double Yaw=ReturnWood.FRandRange(0,360);
				// Keep the original root and spacing across crown variants.
				const int Form=J==4 ? 5 : J==1 ? 4 : (Cluster+J)%4;
				const double Top=Form==5 ? H*1160. : Form==4 ? 420.+H*625. : 465.+H*998.;
				if(FieldTree(Form,P,Top,Yaw,.84+.12*(J%3),true)) continue;
				Rows[Variant].Emplace(FRotator(Lean,Yaw,-Lean*.42),
					P-FVector(0,0,27.+H*15.),FVector(Width,Width*.91,H));
				AddTree(P,Width*(Variant<3 ? 62.f : 36.f));
			}
		}
		Coppice();
		// At distance, opaque overlapping branch fans replace the bright
		// horizontal cards. Batch by hillside, with a single painted material.
		auto* Needles=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint"));
		auto* Twigs=DBAssets::Find<UMaterialInterface>(TEXT("Materials/M_fir"));
		int CrestBudget[2]={0,0};
		int PineCores=0,BroadCores=0,SlopeTriangles=0;
		for (int Bank=0;Bank<12 && Needles;++Bank)
		{
			const double Sign=Bank%2 ? 1. : -1.;
			const double Depth=9750.+(Bank/2)*5940.;
			const FVector Origin=Point(Depth,Sign*5900.);
			float StandCull=Bank<6 ? 34500.f : 44800.f;
			const bool bExtended=Bank>=10;
			TArray<FVector> V,Normals;
			TArray<int32> Indices;
			TArray<FColor> Colours;
			// Only the closest two slopes need individual needle silhouettes.
			// Each spray bends down at its tip and turns around the branch,
			// exposing the edge from above as well as from the forest floor.
			FFirSprays Sprays;
			if(Twigs && Bank<2) Sprays.Reserve(18000,12000);
			// Thin the branch geometry with distance. The two farthest
			// layers give the skyline depth without rendering full fir meshes.
			const int MaxFans=Bank<2 ? 90 : 58;
			const int Capacity=Bank<2 ? 47000 : Bank<4 ? 48000 : Bank<6 ? 34200 : 25100;
			V.Reserve(Capacity); Normals.Reserve(Capacity); Colours.Reserve(Capacity);
			Indices.Reserve(Capacity*3);
			auto Vertex=[&](const FVector& P,const FVector& Normal,FColor Colour)
			{
				V.Add(P);Normals.Add(Normal);Colours.Add(Colour);
			};
			// Fill only the shadowed centre between radial boughs. Keep the
			// shoulder and tip open to the sky: a full-width opaque interior
			// swallows all the fine branches when viewed down the valley.
			// Two rings and their caps cost one four-triangle fan per side.
			auto FillCrown=[&](const FVector& Base,const FVector& Stem,double Width,double Phase,
				double Tone,double Cool,bool Broad,int Sides,int Lobes)
			{
				if(Broad) ++BroadCores; else ++PineCores;
				for(int Lobe=0;Lobe<Lobes;++Lobe)
				{
					const double Offset=Phase+Lobe*2.65;
					const FVector Windward(FMath::Cos(Offset),FMath::Sin(Offset),0.);
					const double Span=Width*(Lobe ? .235 : Broad ? .41 : .30);
					const FVector Foot=Lobe ? Base+Stem*(.08+.14*Lobe)+Windward*(Width*.21) :
						Base+Stem*.055;
					const FVector Shoot=Lobe ? Stem*(.52-.045*Lobe)+Windward*(Width*.14) :
						Stem*(Broad ? .81 : .85);
					const int First=V.Num();
					auto Tint=[&](double Illumination)
					{
						const double Light=Tone*Illumination*(Lobe ? .78 : .73);
						return FColor(uint8((Broad ? 25. : 15.)*Light),uint8((Broad ? 34. : 27.)*Light),
							uint8((Broad ? 14. : 17.)*Light*Cool));
					};
					Vertex(Foot,-FVector::UpVector,Tint(.34));
					Vertex(Foot+Shoot+Windward*(Span*.14),FVector::UpVector,Tint(.98));
					for(int K=0;K<Sides;++K)
					{
						const double Az=Offset+UE_TWO_PI*K/Sides;
						const FVector Out(FMath::Cos(Az),FMath::Sin(Az),0.);
						const FVector Side(-Out.Y,Out.X,0.);
						const double Drift=FMath::Sin(Az*2.74+Phase);
						const double Fold=FMath::Sin(Az*4.51-Phase);
						const double Lower=(Broad ? .30 : .16)+.106*Drift;
						const double Upper=(Broad ? .72 : .56)+.129*Fold;
						Vertex(Foot+Shoot*Lower+Out*(Span*(.94+.23*Fold)),
							(Out+FVector::UpVector*.19).GetSafeNormal(),Tint(.58+.12*Drift));
						const FVector Facing=Out+Side*(.41+.07*Drift);
						Vertex(Foot+Shoot*Upper+Facing*(Span*((Broad ? .71 : .47)-.19*Drift)),
							(Facing+FVector::UpVector*.96).GetSafeNormal(),Tint(.93+.12*Fold));
						const int A=First+2+K*2,B=First+2+((K+1)%Sides)*2;
						Indices.Append({First,A,B,A,A+1,B,B,A+1,B+1,A+1,First+1,B+1});
					}
				}
				return Sides*Lobes;
			};
			// Keep the saddles open between stands on the opposite slope.
			// The two noise scales control open glades and stand age. Adjacent
			// trees lean together, but keep different profiles and branch heights.
			if (Bank>=2)
			{
				FRandomStream Ridge(73823+Bank*739);
				constexpr int Spokes=59;
				const int Columns=Bank<6 ? 35 : 31;
				const double RowStep=5940./14.,ColumnStep=14700./Columns;
				// Survey the visible crest from the Vale overlook. A spoke
				// tracks the highest terrain angle, including nearer hills
				// that may hide an otherwise suitable planting site.
				struct FCrest
				{
					double Bearing=0.,DepthCM=0.,Skyline=-1.e6;
				};
				FCrest Crests[Spokes];
				FRandomStream Upland(6287+Bank*173);
				const double EyeZ=Site.Position.Z+260.;
				if (bExtended)
				{
					// Find real local high points, not the last sample of an
					// uphill slope. Occasionally choose a second visible ridge.
					for(int S=0;S<Spokes;++S)
					{
						auto& Crest=Crests[S];
						Crest.Bearing=Sign*(.61*(S+Upland.FRandRange(.09f,.91f))/Spokes);
						double Previous=-1.e6,Highest=-1.e6,Best=-1.e6;
						bool bRising=false;
						constexpr double Step=880.;
						for(double D=4200.;D<=166000.;D+=Step)
						{
							const double Grade=(Point(D,D*Crest.Bearing).Z-EyeZ)/D;
							if(bRising && Grade<Previous && D-Step>46000. && Previous>=Highest-.004)
							{
								const double Score=Previous+Upland.FRandRange(-.004f,.004f);
								if(Score>Best)
								{
									Best=Score;
									Crest.DepthCM=D-Step;
									Crest.Skyline=Highest;
								}
							}
							bRising=Grade>=Previous;
							Previous=Grade;
							Highest=FMath::Max(Highest,Grade);
						}
					}
				}
				// Only accepted back-row trees fund skyline batches 10/11.
				// A former crest tree spent 8 stem + 12*4 branch triangles.
				// Each new silhouette costs 8 + 8*4. Never borrow from near trees.
				const int RidgeRows=bExtended ? 40 : Bank>=8 ? 30 : 14;
				int& Budget=CrestBudget[Bank%2];
				TSet<FIntPoint> CrestCells;
				int ReclaimedFans=0;
				for (int Row=0;Row<RidgeRows;++Row) for (int Column=0;Column<Columns;++Column)
				{
					if(bExtended && Budget<40) break;
					const bool BackRidge=bExtended || Row>=14;
					double D,W;
					FVector P;
					if(bExtended)
					{
						// Permute the spokes so a small budget still spans the view.
						const FCrest& Crest=Crests[((Row*Columns+Column)*23)%Spokes];
						if(Crest.DepthCM<=0.) continue;
						D=Crest.DepthCM+Upland.FRandRange(-2450,730);
						W=D*Crest.Bearing+Upland.FRandRange(-690,690);
						const FIntPoint Bin(FMath::FloorToInt(D/350.),FMath::FloorToInt(W/350.));
						if(CrestCells.Contains(Bin) || FMath::Abs(W-D*(4050./15500.))<D*.024) continue;
						P=Point(D,W);
						if((P.Z+560.-EyeZ)/D<Crest.Skyline || !Plantable(D,W,P)) continue;
						if(Stops.ContainsByPredicate([&](const FStop& Stop)
							{return FVector::DistSquared2D(P,Stop.Position)<FMath::Square(6500.);})) continue;
						CrestCells.Add(Bin);
						Budget-=40;
					}
					else
					{
						const double Jitter=Ridge.FRandRange(.03f,.97f);
						D=BackRidge ? Depth+2970.+(Row-14+Jitter)*565. :
							Depth-2970.+(Row+Jitter)*RowStep;
						W=Sign*(Column+Ridge.FRandRange(.03f,.97f))*(BackRidge ? 605. : ColumnStep);
					}
					const FVector2D XY(D,W);
					const float StandAge=FMath::PerlinNoise2D(XY*.00023+FVector2D(51.5,11.3));
					const float Patch=FMath::PerlinNoise2D(XY*.00071+FVector2D(13.7,23.4));
					const float Thicket=FMath::PerlinNoise2D(XY*.00013+FVector2D(6.2,13.7));
					// A low notch exposes the old watchtower and lets a ribbon
					// of meadow wind up the slope towards the distant town.
					const double Basin=FMath::Abs(W-1170.*FMath::Sin(D*.00047));
					const double Opening=(1.-FMath::SmoothStep(750.,3130.,Basin))*
						(1.-FMath::SmoothStep(16900.,23900.,D));
					// Narrow spurs descend obliquely into the saddle. Keep the
					// bottom open and break up the straight edges of the stands.
					const double Spur=FMath::Abs(W-1700.+.29*(D-21800.)+860.*Patch);
					const double Toe=(1.-FMath::SmoothStep(370.,1550.,Spur))*
						(1.-FMath::SmoothStep(1150.,3950.,FMath::Abs(D-21700.)));
					const double Cover=Thicket*.91+Patch*.24+StandAge*.26-.46*Opening+.34*Toe+
						(BackRidge ? .067+.072*Sign : 0.);
					const double Chance=FMath::SmoothStep(-.115,.237,Cover)*
						(BackRidge ? .69 : .84-.18*FMath::SmoothStep(10800.,14700.,FMath::Abs(W)));
					if(!bExtended)
					{
						if(Ridge.FRand()>Chance) continue;
						P=Point(D,W);
						if(!Plantable(D,W,P)) continue;
						if(BackRidge && Upland.FRand()<(Sign>0. ? .82f : .59f))
						{
							Budget+=56;
							// Preserve the stream for the remaining mid-ground trees.
							for(int Skip=0;Skip<6;++Skip) (void)Ridge.FRand();
							continue;
						}
					}
					const double GroveForm=FMath::PerlinNoise2D(FVector2D(P)*.00039);
					const bool FirShape=StandAge+.52f*Patch+Ridge.FRandRange(-.36f,.36f)>-.10f+.17*GroveForm;
					const double Maturity=FMath::SmoothStep(-.42,.35,Cover);
					const double LeftScale=Sign<0. && !BackRidge ? .73+.27*FMath::SmoothStep(15000.,30000.,D) : 1.;
					const double Height=(FirShape ? 912. : 659.)*(.54+.59*Maturity)*
						Ridge.FRandRange(.69f,1.23f)*(1.+StandAge*.44)*(1.-.31*Opening-.20*Toe)*LeftScale*(bExtended ? 1.56 : 1.);
					// The exposed crest behind the arch carries narrower,
					// wind-pruned crowns. Keep the original stem radius and
					// random stream so movement clearance does not change.
					const double CrestWind=BackRidge ? FMath::SmoothStep(.14,.37,W/D)*
						(1.-FMath::SmoothStep(.44,.65,W/D)) : 0.;
					const bool Broad=!FirShape || (GroveForm>.27 && StandAge>.13);
					const double Breadth=Height*Ridge.FRandRange(.89f,1.21f)*(Broad ? .359 : .247)*
						(BackRidge ? 1.24-.18*CrestWind : 1.);
					const double Trunk=FMath::Max(13.,Height*(FirShape ? .021 : .031));
					// Distinguish young, full skirts from crowns that have shed
					// their lowest boughs. Reuse the existing height and stand
					// samples so collision, tree placement and every seed stay fixed.
					const double Age=FMath::SmoothStep(.46,1.24,
						Height/((FirShape ? 912. : 659.)*(bExtended ? 1.56 : 1.))+.28*Patch);
					const double Skirt=FMath::Clamp(Ridge.FRandRange(.16f,.32f)+.09*Patch+
						.155*(Age-.5)+(FirShape ? -.028 : .039),.11,.41);
					const double Bend=Ridge.FRandRange(0.f,6.28f);
					const FVector Lean=Across*(Height*(.095*Patch+.048*FMath::Sin(Bend)))+
						Axis*(Height*.055*FMath::Cos(Bend));
					const FVector Root=P-Origin-FVector(0,0,25.+Trunk*.48);
					const FVector Spine=FVector(0,0,Height*(1.-CrestWind*(.17+.11*GroveForm)))+Lean;
					AddTree(P,float(Trunk));
					// Run the stem almost to the tip so every bough is supported.
					const int StemBase=V.Num();
					for (int K=0;K<4;++K)
					{
						const double A=Bend+K*UE_TWO_PI/4.;
						const FVector Out(FMath::Cos(A),FMath::Sin(A),0);
						Vertex(Root+Out*Trunk,Out,FColor(13,10,7));
						Vertex(Root+Spine*.976+Out*Trunk*.085,Out,FColor(8,7,5));
						const int L=StemBase+2*K,RIndex=StemBase+2*((K+1)%4);
						Indices.Append({L,L+1,RIndex,RIndex,L+1,RIndex+1});
					}
					// Each bough starts at the stem and has its own drooping
					// tip. Nothing links the outside edges between tiers.
					FRandomStream Boughs(27391+Bank*7919+Row*197+Column);
					const double Hue=Ridge.FRandRange(.85f,1.29f)*(1.-.22*Thicket)*(1.14-.21*Age);
					const double Cool=1.+.29*Patch+.17*(Age-.5)+.20*FMath::SmoothStep(18200.,49500.,D);
					const double Whorls=UE_TWO_PI*Boughs.FRandRange(4.4f,6.8f);
					const int Reuse=Bank==4 || Bank==5 ? 3 : 0;
					ReclaimedFans+=Reuse;
					const int Sides=BackRidge ? 4 : 5;
					const int Lobes=!Broad || BackRidge ? 1 : Bank>=6 ? 2 : 3;
					const int Filled=FillCrown(Root+Spine*(Skirt-.07),Spine*(1.04-Skirt),
						Breadth,Bend,Hue,Cool,Broad,Sides,Lobes);
					const int Branches=(bExtended ? 8 : BackRidge ? 15 : Bank<4 ? 48 : Bank<6 ? 37 : Bank<8 ? 28 : 22)-Reuse-Filled;
					for (int K=0;K<Branches;++K)
					{
						const double F=double(K)/(Branches-1);
						const double Az=Bend+K*2.39996+Boughs.FRandRange(-.34f,.34f);
						const FVector Out(FMath::Cos(Az),FMath::Sin(Az),0);
						const FVector Side(-Out.Y,Out.X,0);
						const double Tier=F+.47*Boughs.FRandRange(-1.f,1.f)/Branches;
						const double Wind=FMath::Cos(Az-Thicket*4.);
						const double Variation=1.+.19*FMath::Sin(Whorls*F+Bend)+.14*Wind;
						// A rounded shoulder on old pines and a narrower leader
						// on saplings break the repeating conical skyline.
						const double Profile=Broad ? (.52+.98*F+.16*Age)*(1.-.91*F*F) :
							1.-F*.936+(GroveForm+.81*Age-.06)*F*(1.-F);
						const double Span=Breadth*Profile*Variation*Boughs.FRandRange(.69f,1.25f);
						const FVector BasePoint=Root+Spine*(Skirt+(.974-Skirt)*Tier);
						const FVector Tip=Out*Span-FVector::UpVector*(Span*(Boughs.FRandRange(.19f,.66f)-.32*F-(Broad ? .31 : 0.)));
						const FVector Fan=Side*(Span*(bExtended ? .88 : BackRidge ? .67 : Bank<6 ? .39 : .51));
						const FVector Normal=(Out+FVector::UpVector*(.38+.36*F)).GetSafeNormal();
						const double Value=Hue*(.57+.45*F+.09*Wind)*Boughs.FRandRange(.76f,1.18f);
						const FColor Light(uint8((Broad?31.:20.)*Value),uint8(37.*Value),uint8(19.*Value*Cool));
						const FColor Shade(uint8(9.*Value),uint8(17.*Value),uint8(11.*Value*Cool));
						const double Rise=(bExtended ? .206 : BackRidge ? .156 : Bank<6 ? .084 : .119)*(1.-F*.75);
						const int Id=V.Num();
						// Split the exposed tips on alternating tiers in the
						// middle distance as well as on the far skyline. Keep
						// full inner boughs between them to avoid bare stems.
						if(BackRidge || (K%2==0 && F<.87))
						{
							// At a few pixels per branch the old broad, closed
							// diamonds caught the sky on both faces. Four
							// triangles now form a spray with three hanging
							// points. Vary the exposed side and how much of
							// the next spray overlaps the inner notches.
							const FVector Down=Spine*(Rise*(.39+.25*F));
							const FVector Outer=BasePoint+Tip*.81-Down*.54;
							const FVector Inner=BasePoint+Tip*.44+Down*.17;
							const FVector Left=(Normal-Side*.33).GetSafeNormal();
							const FVector Right=(Normal+Side*.33).GetSafeNormal();
							Vertex(BasePoint+Spine*Rise,Normal,Light);
							Vertex(Outer-Fan*(.91+.21*Wind)-Down*(.45+.33*Wind),Left,Shade);
							Vertex(Inner-Fan*.30,Left,Light);
							Vertex(BasePoint+Tip*(1.12+.11*Wind)-Down*.83,Normal,Shade);
							Vertex(Inner+Fan*.24-Down*.39,Right,Light);
							Vertex(Outer+Fan*(.78-.21*Wind)-Down*(.46-.24*Wind),Right,Shade);
							Indices.Append({Id,Id+2,Id+1,Id,Id+3,Id+2,Id,Id+4,Id+3,Id,Id+5,Id+4});
							continue;
						}
						Vertex(BasePoint+Spine*Rise,Normal,Light);
						// Stagger the shoulders of the closer boughs around the spine.
						const FVector Lift=Spine*(Rise*(.27*Wind+.13*Patch));
						Vertex(BasePoint+Tip*.57-Fan+Lift,(Normal-Side*.33).GetSafeNormal(),Shade);
						Vertex(BasePoint+Tip,Normal,Light);
						Vertex(BasePoint+Tip*.64+Fan-Lift,(Normal+Side*.33).GetSafeNormal(),Shade);
						Vertex(BasePoint-Spine*(Rise*.69),Normal,Shade);
						Indices.Append({Id,Id+2,Id+1,Id,Id+3,Id+2,Id+1,Id+2,Id+4,Id+2,Id+3,Id+4});
					}
				}
				// Redistribute a few interior four-triangle boughs into low
				// thickets that trail down from the tree line. Same section,
				// same or fewer triangles, no new obstacle or masked cards.
				FRandomStream Scrub(49161+Bank);
				for(int J=0;J<32 && ReclaimedFans>=9;++J)
				{
					const double D=Scrub.FRandRange(18400,24100);
					const double W=Sign*(1110.+J%4*760.+Scrub.FRandRange(-705,611))+(D-21000.)*.41;
					const FVector P=Point(D,W);
					if(!Plantable(D,W,P) || FMath::Abs(W)<690.) continue;
					const double Size=Scrub.FRandRange(109,238);
					const double Phase=Scrub.FRandRange(0,6.28f);
					// Retain the original nine samples per site. Two uneven,
					// interlocking crowns use 26 vertices and 36 triangles in
					// place of nine tall, flat fans converging at one point.
					double Form[9];
					for(double& F:Form) F=Scrub.FRandRange(.76f,1.22f);
					const double Hue=Form[8];
					for(int Lobe=0;Lobe<2;++Lobe)
					{
						const double Along=D+Lobe*Size*.67*FMath::Sin(Phase);
						const double Lateral=W+Lobe*Sign*Size*.94*Form[0];
						const FVector Centre=Lobe ? Point(Along,Lateral) : P;
						if(Lobe && !Plantable(Along,Lateral,Centre)) continue;
						const FVector Base=Centre-Origin;
						const double Radius=Size*(Lobe ? .57 : .83);
						const double Height=Size*(Lobe ? .35 : .54)*Form[6+Lobe];
						const int Peak=V.Num();
						Vertex(Base+Across*(Radius*.17*FMath::Cos(Phase))+FVector(0,0,Height),
							FVector::UpVector,FColor(uint8(31*Hue),uint8(41*Hue),uint8(18*Hue)));
						for(int K=0;K<6;++K)
						{
							const double A=Phase+Lobe*.83+K*UE_TWO_PI/6.;
							const double Reach=Radius*Form[(K+3*Lobe)%9];
							const double X=.78*Reach*FMath::Cos(A),Y=Reach*FMath::Sin(A);
							const FVector Foot=Point(Along+X,Lateral+Y)-Origin;
							const FVector Out=(Axis*X+Across*Y).GetSafeNormal();
							const double Fold=Form[(K+4+Lobe)%9];
							const FVector Shoulder=FMath::Lerp(Base,Foot,.81)+FVector(0,0,Height*.72*Fold);
							Vertex(Foot-FVector(0,0,16),Out,FColor(10,14,7));
							Vertex(Shoulder,(Out+FVector::UpVector*.97).GetSafeNormal(),
								FColor(uint8(21*Hue*Fold),uint8(29*Hue*Fold),uint8(13*Hue)));
						}
						for(int K=0;K<6;++K)
						{
							const int I=Peak+1+2*K,L=Peak+1+2*((K+1)%6);
							Indices.Append({I,I+1,L,L,I+1,L+1,I+1,Peak,L+1});
						}
					}
					ReclaimedFans-=9;
				}
			}
			FRandomStream StandSeed(21417+Bank*1691);
			// Richer branches in the foreground and a few contrasting firs
			// among the first tier of the denser forest.
			for (int Group=0;Group<(Bank<2 ? 5 : Bank<4 ? 3 : 0);++Group)
			{
				// Alternate interlocking spurs and glades across the far
				// valley. Preserve a lower saddle in front of Alder Hollow.
				const double Along=Depth+StandSeed.FRandRange(-2480,2540);
				const double Rim=Sign*(Group==0 ? StandSeed.FRandRange(100,1480)
					: Group==1 ? StandSeed.FRandRange(1850,3120)
					: Group==2 ? StandSeed.FRandRange(3850,5230)
					: StandSeed.FRandRange(5070,13100));
				// Orient elongated groups along the local contour.
				const double SlopeD=Point(Along+320.,Rim).Z-Point(Along-320.,Rim).Z;
				const double SlopeW=Point(Along,Rim+320.).Z-Point(Along,Rim-320.).Z;
				const double Bearing=FMath::Atan2(SlopeD,-SlopeW)+StandSeed.FRandRange(-.61f,.61f);
				const double A=FMath::Cos(Bearing),B=FMath::Sin(Bearing);
				const double Reach=StandSeed.FRandRange(1470,3160);
				const int Count=StandSeed.RandRange(14,26);
				const double Mean=StandSeed.FRandRange(790,1250);
				const float Green=StandSeed.FRandRange(.84f,1.19f);
				const float Blue=StandSeed.FRandRange(.79f,1.19f);
				const double Form=StandSeed.FRandRange(.189f,.26f);
				for (int J=0;J<Count;++J)
				{
					const double Angle=StandSeed.FRand()*UE_TWO_PI;
					const double Radius=FMath::Sqrt(StandSeed.FRand());
					const double U=Reach*FMath::Cos(Angle)*Radius;
					const double T=(810.+480.*FMath::Sin(Bank+Group*.71))*FMath::Sin(Angle)*Radius;
					const double D=Along+A*U-B*T,W=Rim+B*U+A*T;
					const FVector P=Point(D,W);
					if (D<6850. || D>36700. || (D<10400. && FMath::Abs(W)<1550.) || !Plantable(D,W,P)) continue;
					// Keep open runs of grass between the spurs and a taper
					// of lower crowns where the ridge descends to the trail.
					const float Cover=FMath::PerlinNoise2D(FVector2D(D*.00039,W*.00057));
					if (Cover<-.29f && Radius>.48) continue;
					const bool Young=Grove.FRand()<.20f;
					const double Saddle=FMath::SmoothStep(0.,2400.,FMath::Abs(W-D*.165));
					const double Shelter=FMath::SmoothStep(0.,4900.,FMath::Abs(W));
					const double H=Mean*Grove.FRandRange(.71f,1.22f)*(1.11-.39*Radius)
						*(Young ? .61 : 1.)*(.67+.33*Saddle)*(1.+.31*Cover)*(.67+.32*Shelter)*
						(W<0. ? .71+.25*Shelter : 1.);
					// Seedlings follow the margins. On the sheltered parts of
					// the spur, oak crowns interlock between the taller pines.
					const bool Broad=!Young && Cover+.16*FMath::Sin(Angle*2.+Group)>.11;
					const double Spread=H*Form*Grove.FRandRange(.9f,1.11f)*(Broad ? 1.48 : Young ? 1.19 : 1.08);
					const double Trunk=H*.023;
					const int Fans=Young ? MaxFans*2/3 : MaxFans;
					const FVector Root=P-Origin-FVector(0,0,28.+Trunk*.60);
					const FVector Lean=Axis*Grove.FRandRange(-49,49)+Across*Grove.FRandRange(-56,56);
					const FVector Spine=FVector(0,0,H)+Lean;
					AddTree(P,float(Trunk));
					const int Base=V.Num();
					for (int K=0;K<5;++K)
					{
						const double Az=K*UE_TWO_PI/5.;
						const FVector Radial(FMath::Cos(Az),FMath::Sin(Az),0);
						Vertex(Root+Radial*Trunk,Radial,FColor(15,10,6));
						Vertex(Root+Spine*.94+Radial*Trunk*.12,Radial,FColor(9,8,5));
						const int I=Base+2*K,L=Base+2*((K+1)%5);
						Indices.Append({I,I+1,L,L,I+1,L+1});
					}
					const double Skirt=Young ? .14 : Grove.FRandRange(.16f,.30f);
					const float Hue=Grove.FRandRange(.81f,1.29f)*(1.f-.18f*Cover);
					const double Whorls=Grove.FRandRange(5.8f,9.2f)*UE_TWO_PI;
					const double Windward=Grove.FRandRange(0,6.28f);
					const double Tier=Bank<2 ? .032 : .046;
					const int Branches=Fans-FillCrown(Root+Spine*(Skirt-.037),Spine*(1.01-Skirt),
						Spread,Windward,Hue,Blue,Broad,6,Broad ? 3 : 1);
					for (int K=0;K<Fans;++K)
					{
						// Take the original four samples even if this bough paid
						// for a crown. Grove also places all subsequent trunks.
						const double Az=Angle+K*2.39996+Grove.FRandRange(-.31f,.31f);
						const float ReachScale=Grove.FRandRange(.63f,1.22f);
						const float Droop=Grove.FRandRange(.21f,.63f);
						const float Tone=Grove.FRandRange(.79f,1.23f);
						if(K>=Branches) continue;
						const double F=double(K)/(Branches-1);
						const FVector Out(FMath::Cos(Az),FMath::Sin(Az),0);
						const FVector Side(-Out.Y,Out.X,0);
						const double Envelope=(Broad ? (.57+F)*(1.-.89*F*F) : 1.-.94*F+Cover*F*(1.-F))*
							(1.+.23*FMath::Sin(F*Whorls+Angle)+.14*FMath::Cos(Az-Windward));
						const double Span=Spread*Envelope*ReachScale;
						const bool Feathered=!Broad && Twigs && Bank<2 && F<.86 && K%3!=0;
						const double Length=Span*(Feathered ? .68 : 1.);
						const FVector Centre=Root+Spine*(Skirt+(.968-Skirt)*F);
						const FVector Direction=Out-FVector(0,0,Droop-.42*F-(Broad ? .28 : 0.));
						const FVector Tip=Centre+Direction*Length;
						if (Feathered)
						{
							const double Twist=FMath::Sin(Az*3.4+Angle);
							const FVector Cross=(Side+FVector::UpVector*(Twist*1.38)).GetSafeNormal();
							Sprays.Add(Centre+Direction*(Span*.29),Direction*(Span*.95)+Side*(Span*.09*Twist),
								Cross*(Span*.36),Out,.74+.24*Hue,true);
						}
						const FVector Fan=Side*(Length*(Broad ? .34 : .235));
						// Round the lighting across each bough so a glint on
						// one tip does not brighten an entire flat triangle.
						const FVector Normal=(Out+FVector(0,0,.45+.31*F)).GetSafeNormal();
						const FVector Shoulder=(Normal+FVector::UpVector*.28).GetSafeNormal();
						const float Value=Hue*(.48f+.52f*float(F))*Tone;
						const FColor Light(uint8((Broad ? 25 : 15)*Value),uint8((Broad ? 35 : 29)*Value*Green),uint8(17*Value*Blue));
						const FColor Dark(uint8(5*Value),uint8(12*Value*Green),uint8(8*Value*Blue));
						const int I=V.Num();
						Vertex(Centre+Spine*(Tier*(1.-.76*F)+.011),Shoulder,Light);
						Vertex(Centre+(Tip-Centre)*.63-Fan,(Normal-Side*.31).GetSafeNormal(),Dark);
						Vertex(Tip,Normal,Light);
						Vertex(Centre+(Tip-Centre)*.71+Fan,(Normal+Side*.31).GetSafeNormal(),Dark);
						Vertex(Centre-Spine*(Tier*.68),Normal,Dark);
						Indices.Append({I,I+2,I+1,I,I+3,I+2,I+1,I+2,I+4,I+2,I+3,I+4});
						// Split the outer boughs on the nearer slopes. Small
						// off-axis tips break the outline without alpha cards.
						if (!Feathered && Bank<4 && K%3!=0 && F<.88)
						{
							const FVector Fork=Centre+(Tip-Centre)*.91-Fan*.71-FVector(0,0,Length*.23);
							Vertex(Fork,(Normal-Side*.36).GetSafeNormal(),Dark);
							Vertex(Centre+(Tip-Centre)*.46+Spine*(Tier*.63),Normal,Light);
							Indices.Append({I+1,I+6,I+5,I+5,I+6,I+2});
						}
					}
				}
			}
			if (V.IsEmpty()) continue;
			auto* Stand=NewObject<UProceduralMeshComponent>(this);
			Stand->SetupAttachment(RootComponent);
			Stand->SetRelativeLocation(Origin);
			Stand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Stand->SetCanEverAffectNavigation(false);
			Stand->SetCastShadow(false);
			// Distance culling uses the bounds centre. Retain the previous
			// limit unless the relocated trees shifted it towards the crest.
			if(bExtended)
			{
				const FVector BoundsCentre=Origin+FBox(V.GetData(),V.Num()).GetCenter();
				StandCull=FMath::Max(StandCull,float(FVector::Dist(Site.Position,BoundsCentre)+10500.));
			}
			Stand->SetCullDistance(StandCull);
			Stand->CreateMeshSection(0,V,Indices,Normals,TArray<FVector2D>(),Colours,TArray<FProcMeshTangent>(),false);
			Stand->SetMaterial(0,Needles);
			Sprays.Upload(Stand,1,Twigs);
			SlopeTriangles+=(Indices.Num()+Sprays.Indices.Num())/3;
			Stand->RegisterComponent();
		}
		UE_LOG(LogTemp,Display,TEXT("Woodland Vale slopes pine=%d broad=%d triangles=%d"),
			PineCores,BroadCores,SlopeTriangles);
		const FCartway& Trail=Cartways[UE_ARRAY_COUNT(Cartways)-1];
		// Bridge the mobile grass window and the far woodland. These low
		// wind-swept tussocks are built once, directly on the height field.
		// Open the spacing gradually down the valley, with four triangles
		// per clump. Keep this out of the moving tile rebuild.
		if(auto* Wind=DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTile")))
		{
			FRandomStream Drift(88267);
			const FVector Anchor=Point(16300.,0.);
			TArray<FVector> Stems,Normals;
			TArray<int32> Faces;
			TArray<FColor> Paint;
			Stems.Reserve(144000); Normals.Reserve(144000);
			Faces.Reserve(144000); Paint.Reserve(144000);
			for(double Row=2950.;Row<31800.;)
			{
				const double Falloff=FMath::SmoothStep(6700.,28400.,Row);
				const double Step=109.+127.*Falloff;
				const double ReachAcross=FMath::Min(10900.,3050.+Row*.31);
				const double Along=Row;
				Row+=Step;
				for(double Col=-ReachAcross;Col<ReachAcross;Col+=Step)
				{
					const double D=Along+Drift.FRand()*Step;
					const double W=Col+Drift.FRand()*Step;
					const double Gap=FMath::Abs(W-Trail.Centre(D))/Trail.Width(D);
					if(D<Trail.End+150. && Gap<261.) continue;
					const FVector FromGate(D-15500.,W-4050.,0.);
					if(FromGate.SizeSquared2D()<FMath::Square(1320.) ||
						(FMath::Abs(FromGate|GateDirection)<2740. &&
						FMath::Abs(FromGate.Y*GateDirection.X-FromGate.X*GateDirection.Y)<420.)) continue;
					const double Margin=FMath::SmoothStep(2950.,5320.,D)*
						(1.-FMath::SmoothStep(25400.,31800.,D))*(1.-FMath::SmoothStep(.69,1.,FMath::Abs(W)/ReachAcross));
					const FVector ClumpOrigin=Point(D,W);
					const float Bank=ValeDryness(ClumpOrigin);
					const float Sweep=ValeSweep(ClumpOrigin);
					const float Swell=FMath::Clamp(.48f+.58f*Sweep+.28f*(Bank-.5f),0.f,1.f);
					if(Drift.FRand()>Margin*(.46+.96*Swell) || !ClearGround(ClumpOrigin)) continue;
					const FVector Flow=ValeWind(Sweep);
					const double Heading=Drift.FRandRange(-.89f,.89f);
					const FVector Fan=Across*FMath::Cos(Heading)+Axis*FMath::Sin(Heading);
					const FVector Normal=(FVector::UpVector-Axis*.29-Fan*.22).GetSafeNormal();
					// The caravan viewpoint is inside the first band of these
					// silhouettes. Ease in their width and height alongside the
					// moving grass instead of exposing 20 cm wide spikes.
					const double Blend=FMath::SmoothStep(4050.,10200.,D);
					const double Height=(23.+42.*Swell)*Drift.FRandRange(.72f,1.25f)*(.65+.35*Blend);
					const double Tone=Drift.FRandRange(.69f,1.03f)*(.79+.28*Bank);
					for(int Leaf=0;Leaf<4;++Leaf)
					{
						const FVector Offset=Fan*((Leaf-1.5)*Step*.19)+Axis*Drift.FRandRange(-26,26);
						const FVector Base=Point(D+(Offset|Axis),W+(Offset|Across))-Anchor-FVector(0,0,5);
						const FVector Half=Fan*(Drift.FRandRange(5,10)*(.18+.82*Blend+Falloff*.53));
						const FVector Reach=Fan*((Leaf-1.5)*13.)+Flow*(Height*(.43+.28*Sweep))+Axis*Drift.FRandRange(-11,11);
						const int I=Stems.Num();
						Stems.Append({Base-Half,Base+Half,Base+Reach+FVector(0,0,Height*Drift.FRandRange(.62f,1.19f))});
						Normals.Append({Normal,Normal,Normal});
						Faces.Append({I,I+2,I+1});
						const FColor Root(uint8((45+23*Bank)*Tone),uint8(48*Tone),uint8(18*Tone),0);
						Paint.Append({Root,Root,FColor(uint8((76+47*Swell+64*Bank)*Tone),uint8((84+47*Swell+14*Bank)*Tone),uint8(45*Tone),255)});
					}
				}
			}
			auto* Heath=NewObject<UProceduralMeshComponent>(this);
			Heath->SetupAttachment(RootComponent);
			Heath->SetRelativeLocation(Anchor);
			Heath->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Heath->SetCanEverAffectNavigation(false);
			Heath->SetCastShadow(false);
			Heath->SetCullDistance(36800.f);
			Heath->CreateMeshSection(0,Stems,Faces,Normals,TArray<FVector2D>(),Paint,TArray<FProcMeshTangent>(),false);
			Heath->SetMaterial(0,Wind);
			Heath->RegisterComponent();
		}
		// Keep full overlapping fescue out to the bend where the caravan
		// passes. Use a looser spacing beyond the first two banks and
		// replace the corresponding dark tufts in RefreshMeadow. Build
		// these once, with local bounds and no per-frame wind updates.
		for(int PatchIndex=0;PatchIndex<6;++PatchIndex)
		{
			FRandomStream Grass(13573+PatchIndex);
			const bool FirstBanks=PatchIndex<2;
			const int Steps=FirstBanks ? 60 : 38;
			const int AcrossSteps=FirstBanks ? 60 : 40;
			const double Length=1240.;
			const double Start=PatchIndex*Length-370.;
			const FVector Base=Point(Start+Length*.5,0);
			TArray<FVector> V,BladeNormals;
			TArray<FColor> Paint;
			TArray<int32> Faces;
			const int Stalks=Steps*AcrossSteps*8;
			V.Reserve(Stalks*5);
			BladeNormals.Reserve(Stalks*5);
			Paint.Reserve(Stalks*5);
			Faces.Reserve(Stalks*9);
			// Keep the curved seed heads. Exchange some hidden two-segment
			// blades for straight shoots, spending the saved triangles on
			// the open hillside in this same section.
			int FringeBudget=0;
			auto Shoot=[&](const FVector& Root,const FVector& Tip,const FVector& Wing,const FVector& Normal,FColor Tint)
			{
				const int Id=V.Num();
				const FColor Foot(uint8(Tint.R*.57),uint8(Tint.G*.61),uint8(Tint.B*.52),0);
				Tint.A=213;
				V.Append({Root-Wing,Root+Wing,Tip});
				BladeNormals.Append({Normal,Normal,Normal});
				Paint.Append({Foot,Foot,Tint});
				Faces.Append({Id,Id+2,Id+1});
			};
			auto Stem=[&](FVector Root,FVector Tip,FVector Bend,FVector AcrossBlade,FColor Tint,bool Plume)
			{
				const int Id=V.Num();
				const FVector Joint=Root+(Tip-Root)*.61+Bend*(Plume ? .21 : .31);
				const FVector Mid=AcrossBlade*.47+FVector(-AcrossBlade.Y,AcrossBlade.X,0.)*.12;
				V.Append({Root-AcrossBlade,Root+AcrossBlade,Joint-Mid,Joint+Mid,Tip+Bend});
				const FVector Normal=(FVector::UpVector*.89-Bend.GetSafeNormal()*.36).GetSafeNormal();
				for(int B=0;B<5;++B)
				{
					BladeNormals.Add(Normal);
					const float Shade=B<2?.43f:B<4?.78f:1.f;
					Paint.Emplace(uint8(Tint.R*Shade),uint8(Tint.G*Shade),uint8(Tint.B*Shade),B<2 ? 0 : B<4 ? 96 : 240);
				}
				Faces.Append({Id,Id+2,Id+1,Id+1,Id+2,Id+3,Id+2,Id+4,Id+3});
				if(Plume)
				{
					const FVector End=Tip+Bend,Along=(End-Joint).GetSafeNormal();
					const FVector Neck=End+Along*5.;
					const FVector Ear=AcrossBlade*1.32;
					V.Append({End-Along*2.,Neck-Ear,Neck+Ear,End+Along*14.+Bend*.09-FVector(0,0,5.)});
					for(int B=0;B<4;++B)
					{
						BladeNormals.Add(Normal);
						Paint.Emplace((Tint.R+217)/2,(Tint.G+171)/2,(Tint.B+93)/2,240);
					}
					Faces.Append({Id+5,Id+6,Id+7,Id+6,Id+8,Id+7});
				}
			};
			for(int Row=0;Row<Steps;++Row) for(int Col=-AcrossSteps;Col<AcrossSteps;++Col)
			{
				const double D=Start+(Row+Grass.FRand())*(Length/Steps);
				const double W=(Col+Grass.FRand())*(1170./AcrossSteps);
				const double Gap=FMath::Abs(W-Trail.Centre(D))/Trail.Width(D);
				if(Gap<150.+Grass.FRandRange(-6,12)) continue;
				const float Patch=.5f+.5f*FMath::PerlinNoise2D(FVector2D(D*.0015,W*.0031));
				const FVector ClumpOrigin=Site.Position+Axis*D+Across*W;
				const float Bank=ValeDryness(ClumpOrigin);
				const float Sweep=ValeSweep(ClumpOrigin);
				// Bands run across the slope, with taller seed heads on the
				// lee side of each swell and darker olive hollows between.
				const float Crest=FMath::SmoothStep(-.33f,.4f,.69f*Sweep+.86f*(Patch-.5f)+.29f*(Bank-.5f));
				const FVector Flow=ValeWind(Sweep+.9*(Patch-.5));
				const double Edge=FMath::Max(ValeBankCover(D,W),.46*ValeBankCover(D,W*.42));
				const double Size=(.83+.42*Patch+.33*Crest)*Grass.FRandRange(.84f,1.15f)*
					(.16+.84*FMath::SmoothStep(146.,276.,Gap))*(.22+.78*Edge);
				const float Tone=Grass.FRandRange(.66f,1.f)*(.79f+.17f*Bank);
				const FColor Straw(uint8((50+57*Patch+61*Bank+35*Crest)*Tone),
					uint8((62+35*Patch+27*Bank+32*Crest)*Tone),uint8((17+19*Patch+33*Crest)*Tone),255);
				const double Lean=Grass.FRandRange(7,17)+Patch*11.+Crest*14.;
				const double Phase=Grass.FRand()*UE_TWO_PI;
				for(int J=0;J<4;++J)
				{
					const FVector Root=Point(D+Grass.FRandRange(-8,8),W+Grass.FRandRange(-7,7))-Base-FVector(0,0,2);
					const double Angle=Phase+J*UE_TWO_PI*.25+Grass.FRandRange(-.44f,.44f);
					const FVector Fan(FMath::Cos(Angle),FMath::Sin(Angle),0);
					const bool Plume=J==0 && Grass.FRand()<.095f+.37f*Crest+.14f*Bank;
					const double Height=(Plume ? Grass.FRandRange(52,67) : Grass.FRandRange(26,54))*Size;
					const FVector Bend=(Fan*Grass.FRandRange(11,29)+Flow*(Plume ? Lean*.71 : Lean))*Size;
					const double Width=Plume ? .85 : Grass.FRandRange(.79f,1.34f)*(FirstBanks ? 1. : 1.24);
					const FVector Wing=FVector(-Fan.Y,Fan.X,0)*Width;
					if(J==2 || (J==3 && (!FirstBanks || ((Row+Col)&1))))
					{
						Shoot(Root,Root+FVector(0,0,Height)+Bend,Wing*1.06,
							(FVector::UpVector-Flow*.39).GetSafeNormal(),Straw);
						FringeBudget+=2;
					}
					else Stem(Root,Root+FVector(0,0,Height),Bend,Wing,Straw,Plume);
				}
			}
			// The deer graze across the old 11.7 m edge. Taper from the
			// dense wheat into loose, shorter olive stems in winding bands.
			// An independent stream preserves the settled road and bloom.
			FRandomStream Fringe(52891+PatchIndex*97);
			for(double Lateral=775.;Lateral<3530. && FringeBudget>=5;)
			{
				const double Falloff=FMath::SmoothStep(1070.,3210.,Lateral);
				const double Step=36.+63.*Falloff;
				const int Runs=FMath::CeilToInt(Length/Step);
				for(int Run=0;Run<Runs && FringeBudget>=5;++Run) for(int Sign:{-1,1})
				{
					if(FringeBudget<5) break;
					const double D=Start+(Run+Fringe.FRand())*(Length/Runs);
					const double Offset=Lateral+Fringe.FRand()*Step;
					const double W=Sign*Offset;
					const FVector P=Point(D,W);
					const float Sweep=ValeSweep(P);
					const float Bank=ValeDryness(P);
					const double Patch=FMath::PerlinNoise2D(FVector2D(D*.0013,W*.0031));
					const double Fade=FMath::SmoothStep(775.,1130.,Offset)*
						(1.-FMath::SmoothStep(1980.,3490.,Offset+390.*Sweep+240.*Patch));
					if(Fringe.FRand()>Fade || !ClearGround(P)) continue;
					const double Swell=FMath::Clamp(.56+.42*Patch+.26*Sweep,.14,1.);
					const double Size=(.73+.51*Swell)*(.42+.58*ValeBankCover(D,0.))*
						(.88+.34*Falloff)*Fringe.FRandRange(.81f,1.13f);
					const double Tone=Fringe.FRandRange(.69f,.99f)*(.91+.17*Patch);
					const FColor Tint(uint8((82.+61.*Bank+33.*Swell)*Tone),
						uint8((86.+28.*Bank+27.*Swell)*Tone),uint8((24.+32.*Bank)*Tone));
					const FVector Flow=ValeWind(Sweep+.66*Patch);
					const double Phase=Fringe.FRandRange(-1.3f,1.3f);
					const FVector Fan=Across*FMath::Cos(Phase)+Axis*FMath::Sin(Phase);
					const FVector Normal=(FVector::UpVector-Flow*.37+Fan*.19).GetSafeNormal();
					for(int J=0;J<5;++J)
					{
						const double F=(J-2)*.19;
						const FVector Slide=(Fan*F+Flow*Fringe.FRandRange(-.24f,.24f))*Step;
						const FVector Root=Point(D+(Slide|Axis),W+(Slide|Across))-Base-FVector(0,0,2.5);
						const double H=Fringe.FRandRange(23,53)*Size;
						const FVector Bend=Flow*(H*(.48+.31*Sweep))+Fan*(F*H*1.13);
						const double Width=Fringe.FRandRange(.95f,1.81f)*(1.+.76*Falloff);
						Shoot(Root,Root+Bend+FVector(0,0,H),Fan*Width,Normal,Tint);
					}
					FringeBudget-=5;
				}
				Lateral+=Step;
			}
			auto* Sward=NewObject<UProceduralMeshComponent>(this);
			Sward->SetupAttachment(RootComponent);
			Sward->SetRelativeLocation(Base);
			Sward->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sward->SetCastShadow(false);
			Sward->SetCullDistance(4200.f);
			Sward->CreateMeshSection(0,V,Faces,BladeNormals,TArray<FVector2D>(),Paint,TArray<FProcMeshTangent>(),false);
			Sward->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("World/M_WindgrassTile")));
			Sward->RegisterComponent();
		}
		const int32 FirstValeBloom=Layer[6].Num();
		for (int A=-18;A<78;++A) for (int B=-43;B<=43;++B)
		{
			const double D=A*123.+Seed.FRandRange(-57,57), W=B*123.+Seed.FRandRange(-57,57);
			const double Border=FMath::Abs(W-Trail.Centre(D));
			if (Border<185.*Trail.Width(D)) continue;
			const FVector P=Point(D,W);
			const float Swell=.5f+.5f*FMath::PerlinNoise2D(FVector2D(D*.0012,W*.0026));
			if (Seed.FRand()>Swell+.18f || !ClearGround(P)) continue;
			const float Dry=ValeDryness(P);
			const float H=(.62f+.86f*Swell+.32f*ValeSweep(P))*Seed.FRandRange(.68f,1.23f);
			const float Span=Seed.FRandRange(1.55f,2.53f);
			const FRotator Turn(0,Seed.FRandRange(0,360),0);
			// Let olive grass show through in sheltered hollows. Hand off the
			// dry clumps progressively to the cheaper fans beyond the bend.
			// Under the permanent wind-blown banks the dry mesh is a
			// third layer over both the ribbons and the rolling tufts.
			// Keep its outer silhouette, reduce hidden stems in the core.
			const double Fescue=FMath::Max(ValeBankCover(D,W),.63*ValeBankCover(D,W*.42));
			const double Retain=(.65+.35*Dry)*(1.-.54*FMath::SmoothStep(3820.,9060.,D))*(1.-.66*Fescue);
			const uint32 Sample=(uint32(A)*2654435761u ^ uint32(B)*2246822519u)>>16;
			if (Sample<65536.*Retain)
				Layer[5].Emplace(Turn,P-FVector(0,0,6),FVector(Span,Span,H));
			if (Border<510. && Swell>.55f)
				Layer[6].Emplace(FRotator(0,Seed.FRandRange(0,360),0),P-FVector(0,0,3),FVector(Seed.FRandRange(.93f,1.65f)));
		}
		if (FParse::Param(FCommandLine::Get(),TEXT("HeatherPreview")))
		{
			// Broad runs of bent seed heads over the lower olive sward. Keep
			// their lean aligned with the same gust field as the moving tiles.
			FRandomStream Gust(87411);
			TArray<FTransform> Bent;
			for (const FVector2D& Centre : {FVector2D(90,-201),FVector2D(303,241),
				FVector2D(790,-405),FVector2D(1290,596),FVector2D(1730,-414)})
			{
				for (int32 K=-2; K<=2; ++K)
				{
					const double D=Centre.X+K*54.+Gust.FRandRange(-16,16);
					const double W=Trail.Centre(D)+Centre.Y+K*24.+Gust.FRandRange(-27,27);
					const FVector SoilPoint=Point(D,W);
					if (!ClearGround(SoilPoint) || FMath::Abs(W-Trail.Centre(D))<162. ||
						FMath::Abs(W-.261*D)<163.) continue;
					const float Sweep=ValeSweep(SoilPoint);
					const double Angle=ValeWind(Sweep).Rotation().Yaw+Gust.FRandRange(-19,19);
					const double H=(1.05-.087*FMath::Abs(K))*Gust.FRandRange(.84f,1.14f);
					Bent.Emplace(FRotator(0.,Angle,0.),SoilPoint-FVector(0.,0.,2.),FVector(.94,1.13,H));
				}
			}
			const int32 Budget=PlantAccents(*this,
				TEXT("ArtExpansion/Grasslands/Sunfield/Sunfield/StaticMeshes/SF_Bent_Far"),Bent,
				TuftMaterial(),432,103,2900);
			// Replace a share of the uniform 98-triangle bellflowers on this
			// slope only. The purple heather clumps have their own batches.
			TradeScatter(Layer[6], FirstValeBloom, 3, FMath::DivideAndRoundUp(Budget,98));
		}
	}
	// Nothing of the open wood grows in the spiders' cave.
	if(HasSpiderLair()) for (auto& Bed:Layer) Bed.RemoveAll([](const FTransform& Pose){ return DBSpiderLair::Cleared(Pose.GetLocation()); });
	if(PreviewRequested) for(const auto& Type:FieldTrees)
		UE_LOG(LogTemp,Display,TEXT("Field canopy %s ready=%d instances=%d"),Type.Name,Type.Mesh!=nullptr,Type.Count);
	// The bandit camp keeps its yard and its track free.
	// So does the gate on the Lantern road, where it is built.
	const bool LanternYard=Stops.IsValidIndex(DBLanternGate::GateStop);
	for (auto& Bed:Layer) Bed.RemoveAll([this,LanternYard](const FTransform& Pose){ return DBOutlawCamp::Cleared(Pose.GetLocation()) || InArena(Pose.GetLocation()) || (LanternYard && DBLanternGate::Cleared(Pose.GetLocation())); });
	for (int K=0;K<int(UE_ARRAY_COUNT(Kinds));++K)
	{
		const bool Windblown=K==5 || K==6;
		UStaticMesh* Mesh=K==2 && PreviewRequested ? BankFern : Windblown ? Piece(Kinds[K]) : DBAssets::Mesh(Kinds[K]);
		if (!Mesh || Layer[K].IsEmpty()) continue;
		if(K==2) FitFrontierFern(Mesh,Layer[K]);
		auto* Plants=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batches.Add(TEXT("Slope_")+Kinds[K],Plants);
		Plants->SetupAttachment(RootComponent);
		Plants->SetStaticMesh(Mesh);
		if (Windblown) Plants->SetMaterial(0,TuftMaterial());
		Plants->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plants->SetCastShadow(false);
		const int Range=K<2 ? 14600 : K==5 ? 8900 : 5400;
		Plants->SetCullDistances(Range-1700,Range);
		Plants->RegisterComponent();
		Plants->AddInstances(Layer[K],false,true);
	}
	if(Vale && Stops.IsValidIndex(12))
	{
		const int32 Capacity=SpruceSavings/FirLeaderTriangles;
		if(FieldSpruces.Num()>Capacity) FieldSpruces.SetNum(Capacity);
		CompleteFirLeaders(*this,Rows,Vale->Position,Stops[12].Position,FieldSpruces,FieldTrees[5].Top);
	}
	if(HasSpiderLair()) for(auto& Stand:Rows) Stand.RemoveAll([&](const FTransform& Pose)
	{
		const FVector P=Pose.GetLocation();
		if(!DBSpiderLair::Cleared(P)) return false;
		if(auto* Near=Trunks.Find(Cell(P)))
			Near->RemoveAll([&](const FObstacle& Trunk){ return FVector2D::DistSquared(Trunk.Centre,FVector2D(P))<400.; });
		return true;
	});
	// The deep forest grows its own trees. Drop the plain ones that older
	// stands left inside it, together with the trunk that blocks the way.
	if(Deepwood)
	{
		const FVector Cave=Stops.IsValidIndex(14) ? Stops[14].Position : FVector(1.e9,0,0);
		int32 Cleared=0;
		for(auto& Stand:Rows) Cleared+=Stand.RemoveAll([&](const FTransform& Pose)
		{
			const FVector P=Pose.GetLocation();
			if(DBDeepwood::Depth(P)<.05 || FVector::DistSquared2D(P,Cave)<FMath::Square(3300.)) return false;
			if(auto* Near=Trunks.Find(Cell(P)))
				Near->RemoveAll([&](const FObstacle& Trunk){ return FVector2D::DistSquared(Trunk.Centre,FVector2D(P))<400.; });
			return true;
		});
		UE_LOG(LogTemp,Display,TEXT("Deepwood cleared %d older trees"),Cleared);
	}
	{
		int32 Felled=0;
		for(auto& Stand:Rows) Felled+=Stand.RemoveAll([&](const FTransform& Pose)
		{
			const FVector P=Pose.GetLocation();
			if(!DBOutlawCamp::Cleared(P) && !InArena(P,4.) && !(LanternYard && DBLanternGate::Cleared(P))) return false;
			if(auto* Near=Trunks.Find(Cell(P)))
				Near->RemoveAll([&](const FObstacle& Trunk){ return FVector2D::DistSquared(Trunk.Centre,FVector2D(P))<400.; });
			return true;
		});
		UE_LOG(LogTemp,Display,TEXT("Outlaw camp and Lanternwood Gate cleared %d trees"),Felled);
	}
	for (int I=0;I<10;++I)
	{
		const bool Painted=I==6 || I==7;
		const bool Canopy=I>=8;
		const FString Name=FString::Printf(TEXT("%s%d"),I<3 || Canopy ? TEXT("oak"):TEXT("fir"),I%3);
		auto* Trees=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Batches.Add((Canopy ? TEXT("Canopy_") : Painted ? TEXT("Silhouette_") : TEXT("Distant_"))+Name,Trees);
		Trees->SetupAttachment(RootComponent);
		Trees->SetMobility(EComponentMobility::Movable);
		Trees->SetStaticMesh(Painted ? Piece(Name) : DBAssets::Mesh(Name));
		if (Painted) Trees->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
		Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Trees->SetCullDistances(I>=6 ? 12600 : 17500+I*650,I>=6 ? 16400 : 21600+I*650);
		Trees->SetCastShadow(Canopy && !Fast);
		Trees->RegisterComponent();
		Trees->AddInstances(Rows[I],false,true);
	}
	// Light the first hunting track and leave an open lane through its centre.
	for (int I=0;I<16;++I)
	{
		FVector P(221900-I*940,23718+(I%2 ? 470:-470),0);
		P.Z=Elevation(P.X,P.Y);
		Waylamp(P,I%2 ? -90 : 90);
	}
}
