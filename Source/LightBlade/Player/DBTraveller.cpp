#include "Player/DBHero.h"
#include "Player/DBCape.h"
#include "Player/DBCast.h"
#include "DBAssets.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"
#include "RawIndexBuffer.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	using V=FVector;
	enum ETravelFabric { Pine, Leather, Binding, Brass, Steel, Saddle, EyePaint, Chestnut, FabricCount };
	const FColor Wool(28,39,26);
	const FColor Hem(41,50,31);
	const FColor Lining(17,25,18);

	struct FTravelMesh
	{
		TArray<V> Points,Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UV;
		TArray<FColor> Paint;
		TArray<FProcMeshTangent> Tangents;

		template<class Surface>
		void Patch(int U,int W,Surface Shape,FColor Tint=FColor::White,bool Reverse=false)
		{
			const int Base=Points.Num();
			for (int J=0;J<=W;++J) for (int I=0;I<=U;++I)
			{
				const double X=double(I)/U,Y=double(J)/W;
				const int A=Points.Add(Shape(X,Y)),B=A+U+1;
				Paint.Add(Tint);
				UV.Add(FVector2D(X,Y));
				if (J<W && I<U)
				{
					if (Reverse) Triangles.Append({A,A+1,B,B,A+1,B+1});
					else Triangles.Append({A,B,A+1,B,B+1,A+1});
				}
			}
			for (int J=0;J<=W;++J) for (int I=0;I<=U;++I)
			{
				const int A=Base+J*(U+1)+I;
				const V DX=Points[A+(I<U)]-Points[A-(I>0)];
				const V DY=Points[A+(J<W)*(U+1)]-Points[A-(J>0)*(U+1)];
				Normals.Add(V::CrossProduct(DX,DY).GetSafeNormal()*(Reverse?-1.:1.));
				Tangents.Emplace(DX.GetSafeNormal(),Reverse);
			}
		}
		void Tube(V A,V B,double Radius,double End,FColor Tint=FColor::White)
		{
			const V Axis=(B-A).GetSafeNormal();
			V X,Y;
			Axis.FindBestAxisVectors(X,Y);
			Y=V::CrossProduct(Axis,X);
			Patch(10,1,[&](double U,double T)
			{
				return FMath::Lerp(A,B,T)+(X*FMath::Cos(U*2*PI)+Y*FMath::Sin(U*2*PI))*FMath::Lerp(Radius,End,T);
			},Tint);
		}
		// A soft-edged leather pouch or strap with an elliptical bevel at each seam.
		void Pack(V C,V R,double Power=.36)
		{
			const auto Curve=[&](double X){return FMath::Sign(X)*FMath::Pow(FMath::Abs(X),Power);};
			const bool Pouch=R.Z>7. && R.X>4. && C.Y<-20.;
			Patch(Pouch?48:24,Pouch?26:12,[&](double U,double W)
			{
				const double H=(W-.5)*(PI-.001),A=U*2*PI;
				const double S=Curve(FMath::Cos(H));
				V P(R.X*Curve(FMath::Cos(A))*S,R.Y*Curve(FMath::Sin(A))*S,R.Z*Curve(FMath::Sin(H)));
				if(Pouch)
				{
					const double Z=P.Z/R.Z;
					P.X*=1.-.105*Z+.025*FMath::Sin(3.*Z+A);
					P.Y*=1.-.06*Z+.033*FMath::Cos(8.*A+3.*Z)+.025*FMath::Sin(16.*Z+4.*A);
					P.Z+=.045*P.X+.43*FMath::Sin(A*3.)*S;
				}
				return C+P;
			});
		}
		// Fit the assembled bag in bind space. The shoulder anchors stay
		// high while the load settles into the bottom between the straps.
		void FitSatchel(int32 First)
		{
			for(int32 I=First;I<Points.Num();++I)
			{
				const V P=Points[I];
				const double X=P.X,Z=P.Z-121.,Depth=(-P.Y-16.)/27.;
				const double Width=.839-.0024*Z;
				const double Sag=.0042*X*X+.038*X-1.9;
				// Each strap presses a shallow channel into the rolled leather.
				const double Left=1./(1.+.095*(X+8.)*(X+8.));
				const double Right=1./(1.+.095*(X-8.)*(X-8.));
				const double Draw=.004*X*X+1.04*Left+.86*Right;
				const double Slope=.008*X-.19*(1.04*(X+8.)*Left*Left+.86*(X-8.)*Right*Right);
				Points[I]=V(X*Width+1.1-.028*Z,P.Y+Depth*Draw,P.Z+Depth*Sag);

				// Carry the original seam normals and tangent frame through
				// the same deformation without welding the separate pieces.
				const V DX(Width,Depth*Slope,Depth*(.0084*X+.038));
				const V DY(0,1.-Draw/27.,-Sag/27.);
				const V DZ(-.0024*X-.028,0,1);
				const V N=Normals[I],T=Tangents[I].TangentX;
				Normals[I]=(V::CrossProduct(DY,DZ)*N.X+V::CrossProduct(DZ,DX)*N.Y+V::CrossProduct(DX,DY)*N.Z).GetSafeNormal();
				Tangents[I].TangentX=(DX*T.X+DY*T.Y+DZ*T.Z).GetSafeNormal();
			}
		}
		void Localise(const FTransform& Bind)
		{
			for (auto& P:Points) P=Bind.InverseTransformPosition(P);
			for (auto& N:Normals) N=Bind.InverseTransformVectorNoScale(N);
			for (auto& T:Tangents) T.TangentX=Bind.InverseTransformVectorNoScale(T.TangentX);
		}
	};
	UMaterialInterface* TravellerFinish(int Kind)
	{
		switch(Kind)
		{
		case EyePaint: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_wet"));
		case Chestnut: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_hair"));
		case Pine: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_TravellerWool"));
		case Brass: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Dawn_gold"));
		case Steel: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Dawn_steel2"));
		case Leather:
		case Saddle: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_TravellerHide"));
		default: return DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Dawn_dark"));
		}
	}

	// Stain the cloth and hide in the bind frame, in centimetres. Features
	// then travel with the skin, even when the player turns in direct sun.
	// Keep the sculpted occlusion in the export's original vertex colours.
	FColor WeatherTrailGear(FColor Base,const FVector& P,bool Mantle,bool Roll)
	{
		const double Mottle=FMath::PerlinNoise3D(P*.154);
		const double Grain=FMath::PerlinNoise3D(P*FVector(.36,.43,.68));
		double Value=1.,Dust=0.;
		if(Mantle)
		{
			// Rub the ridges back toward a faded green, keeping some colour
			// in the dark channels. The irregular hem picks up road dust.
			const double Fold=FMath::SmoothStep(110.,230.,double(Base.G));
			const double Shoulder=FMath::SmoothStep(141.,170.,P.Z);
			Value=1.18-.09*Fold+.22*Mottle+.12*Grain+.04*Shoulder;
			Dust=1.-FMath::SmoothStep(37.,57.,P.Z+5.*Mottle+2.*Grain);
		}
		else if(Roll)
		{
			// The bedroll is bound down by a pair of straps. Darken the
			// compressed fibres beside each, as well as the tucked ends.
			const double Strap=1.-FMath::SmoothStep(1.2,3.5,FMath::Abs(FMath::Abs(P.X-1.)-12.));
			Value=.96+.15*Mottle+.095*Grain-.26*Strap-.15*FMath::SmoothStep(19.,23.,FMath::Abs(P.X-1.));
		}
		else
		{
			const double Flap=1.-FMath::SmoothStep(-36.,-31.,P.Y);
			const double Seam=FMath::Min(FMath::Abs(P.Z-124.6),FMath::Abs(FMath::Abs(P.X)-14.1));
			const double Edge=Flap*(1.-FMath::SmoothStep(.15,1.65,Seam));
			const double Strap=1.-FMath::SmoothStep(1.35,3.3,FMath::Abs(FMath::Abs(P.X)-9.8));
			const double Shade=FMath::SmoothStep(136.,142.,P.Z);
			Value=1.+.28*Mottle+.19*Grain+.23*Edge-.28*Strap*Flap-.30*Shade;
			Dust=.65*Edge+.36*(1.-FMath::SmoothStep(107.,115.,P.Z));
		}
		auto Channel=[&](uint8 Source,double Bias)
		{
			return uint8(FMath::Clamp(FMath::RoundToInt(Source*Value+Bias*Dust),0,255));
		};
		return FColor(Channel(Base.R,44.),Channel(Base.G,13.),Channel(Base.B,-12.),Base.A);
	}

	int32 ApplyTrailWear(USkeletalMeshComponent* Outfit)
	{
		auto* Render=Outfit->GetSkeletalMeshRenderData();
		if(!Render) return 0;
		const int32 CapeSlot=Outfit->GetMaterialIndex(TEXT("pine"));
		const int32 PackSlot=Outfit->GetMaterialIndex(TEXT("pack"));
		const int32 ThreadSlot=Outfit->GetMaterialIndex(TEXT("thread"));
		int32 Painted=0;
		for(int32 LODIndex=0;LODIndex<Render->LODRenderData.Num();++LODIndex)
		{
			const auto& LOD=Render->LODRenderData[LODIndex];
			const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
			const auto& Colours=LOD.StaticVertexBuffers.ColorVertexBuffer;
			// Cooked assets can release either CPU buffer. Leave those on
			// the same material palette without requiring extra CPU retention.
			const uint32 Count=Positions.GetNumVertices();
			if(!Count || Colours.GetNumVertices()!=Count || !Positions.GetAllowCPUAccess() ||
				!Colours.GetAllowCPUAccess() || !Positions.GetVertexData() || !Colours.GetVertexData()) continue;
			TArray<FColor> Paint;
			Paint.SetNumUninitialized(int32(Count));
			for(uint32 I=0;I<Count;++I) Paint[I]=Colours.VertexColor(I);
			int32 Changed=0;
			for(const auto& Section:LOD.RenderSections)
			{
				const bool Mantle=Section.MaterialIndex==CapeSlot;
				const bool Thread=Section.MaterialIndex==ThreadSlot;
				if(!Mantle && !Thread && Section.MaterialIndex!=PackSlot) continue;
				const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
				if(End>Count) continue;
				for(uint32 I=Section.BaseVertexIndex;I<End;++I)
				{
					const FVector P(Positions.VertexPosition(I));
					// Thread also carries front stitching and hood trim.
					if(Thread && (P.Y>-16. || P.Z<135. || P.Z>156.)) continue;
					Paint[I]=WeatherTrailGear(Paint[I],P,Mantle,Thread);
					++Changed;
				}
			}
			if(Changed) Outfit->SetVertexColorOverride(LODIndex,Paint);
			Painted+=Changed;
		}
		return Painted;
	}

	// The trail pack and hood use one joint each on both exports. Fit their
	// outer layers in the same centimetre bind frame, once at equip time.
	void FitTravelLayer(USkeletalMeshComponent* Outfit,FName Bone,FTravelMesh& Layer,ETravelFabric Fabric,
		UMaterialInterface* Original=nullptr)
	{
		const auto& Rig=Outfit->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Index=Rig.FindBoneIndex(Bone);
		auto* Material=Original ? Original : TravellerFinish(Fabric);
		if(Index==INDEX_NONE || !Material) return;
		FTransform Bind=Rig.GetRefBonePose()[Index];
		for(int32 P=Rig.GetParentIndex(Index);P!=INDEX_NONE;P=Rig.GetParentIndex(P))
			Bind*=Rig.GetRefBonePose()[P];
		Layer.Localise(Bind);
		auto* Piece=NewObject<UProceduralMeshComponent>(Outfit->GetOwner());
		Piece->SetupAttachment(Outfit,Bone);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetGenerateOverlapEvents(false);
		Piece->CreateMeshSection(0,Layer.Points,Layer.Triangles,Layer.Normals,Layer.UV,Layer.Paint,Layer.Tangents,false);
		Piece->SetMaterial(0,Material);
		Piece->RegisterComponent();
	}

	// TravellerWool and TravellerHide take linear vertex dye rather than
	// multiplying StormCanvas's greyscale wear by a uniform dye. Their
	// grazing response is modulated by the actual weave and occlusion, so
	// a lamp can pick up one side and leave a cool, dim edge on the other.
	FColor TrailPine(double Tone,double Dust)
	{
		return FColor(uint8(12.*Tone+5.*Dust),uint8(18.*Tone-1.5*Dust),uint8(9.*Tone-2.*Dust));
	}

	// Both Kaelen exports have a single pine section. The hood and the
	// wrapped collar are rigid on the head and upper spine respectively.
	// Every triangle of the dense, fluted cape has a pelvis influence.
	// Keep the two original rigid pieces, complete with their UVs and
	// tangent frames, so only the hanging cloth needs to be replaced.
	bool SeparateTrailMantle(USkeletalMeshComponent* Outfit,int32 Slot,
		UMaterialInterface* WoolFinish,FTravelMesh& Satchel,int32& WearVertices)
	{
		const auto* Render=Outfit->GetSkeletalMeshRenderData();
		if(!WoolFinish || !Render || Render->LODRenderData.IsEmpty() || Slot==INDEX_NONE) return false;
		const auto& Rig=Outfit->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Head=Rig.FindBoneIndex(TEXT("head"));
		const int32 Spine=Rig.FindBoneIndex(TEXT("spine_03"));
		const int32 Thread=Outfit->GetMaterialIndex(TEXT("thread"));
		if(Thread==INDEX_NONE || Head==INDEX_NONE || Spine==INDEX_NONE) return false;
		const int32 Pack=Outfit->GetMaterialIndex(TEXT("pack"));
		if(Pack==INDEX_NONE || !TravellerFinish(Leather)) return false;

		// Cooked builds can discard CPU data. In that case keep the
		// complete skinned outfit, without forcing other meshes resident.
		const auto& LOD=Render->LODRenderData[0];
		const auto* Indices=LOD.MultiSizeIndexContainer.GetIndexBuffer();
		const auto* Weights=LOD.GetSkinWeightVertexBuffer();
		const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
		const auto& Colours=LOD.StaticVertexBuffers.ColorVertexBuffer;
		const auto& Basis=LOD.StaticVertexBuffers.StaticMeshVertexBuffer;
		const uint32 Count=Positions.GetNumVertices();
		if(!Count || !Positions.GetAllowCPUAccess() || !Positions.GetVertexData() ||
			!Indices || !Indices->GetNeedsCPUAccess() || Indices->Num()<=0 ||
			!Weights || !Weights->GetNeedsCPUAccess() || !Weights->GetDataVertexBuffer()->GetWeightData() ||
			!Basis.GetAllowCPUAccess() || !Basis.GetTangentData() || !Basis.GetTexCoordData() || !Basis.GetNumTexCoords() ||
			!Colours.GetAllowCPUAccess() || !Colours.GetVertexData() ||
			Weights->GetNumVertices()!=Count || Colours.GetNumVertices()!=Count || Basis.GetNumVertices()!=Count) return false;

		FTravelMesh Hood,Collar,Stitches,Bedroll,Bag;
		for(const auto& Section:LOD.RenderSections)
		{
			// The loose ends below the old hem share the thread material
			// with the bedroll and sewn hood facing. Keep the latter two.
			const bool Trim=Section.MaterialIndex==Thread;
			const bool Hide=Section.MaterialIndex==Pack;
			if(!Hide && !Trim && Section.MaterialIndex!=Slot) continue;
			auto& HeadPiece=Trim ? Stitches : Hood;
			auto& ChestPiece=Hide ? Bag : (Trim ? Bedroll : Collar);
			const uint32 First=Section.BaseVertexIndex;
			const uint32 Size=Section.NumVertices;
			const uint32 MaxIndex=uint32(Indices->Num());
			if(First>=Count || Size>Count-First || Section.BaseIndex>=MaxIndex ||
				Section.NumTriangles>(MaxIndex-Section.BaseIndex)/3) return false;
			// Signed one-based indices keep hood and collar separate.
			// Zero marks vertices belonging to the flexible back panel.
			TArray<int32> Map;
			Map.SetNumZeroed(int32(Size));
			for(uint32 I=First;I<First+Size;++I)
			{
				const bool Rigid=Weights->GetBoneWeight(I,0)==MAX_uint16;
				if(Hide && !Rigid) return false;
				if(!Rigid) continue;
				const int32 Local=int32(Weights->GetBoneIndex(I,0));
				if(!Section.BoneMap.IsValidIndex(Local)) return false;
				const int32 Bone=Section.BoneMap[Local];
				if(Hide && Bone!=Spine) return false;
				if(Bone!=Head && Bone!=Spine) continue;
				auto& Piece=Bone==Head ? HeadPiece : ChestPiece;
				const V P(Positions.VertexPosition(I));
				const auto N=Basis.VertexTangentZ(I);
				const auto T=Basis.VertexTangentX(I);
				const int32 ID=Piece.Points.Add(P);
				Map[I-First]=Bone==Head ? ID+1 : -ID-1;
				Piece.Normals.Emplace(N.X,N.Y,N.Z);
				Piece.Tangents.Emplace(V(T.X,T.Y,T.Z),N.W<0.f);
				Piece.UV.Emplace(Basis.GetVertexUV(I,0));
				const FColor Base=Colours.VertexColor(I);
				const bool Roll=Trim && P.Y<=-16. && P.Z>=135. && P.Z<=156.;
				const FColor Weathered=Trim && !Roll ? Base : WeatherTrailGear(Base,P,!Trim && !Hide,Roll);
				// The top of the hood and the convex edges of the leather
				// fade with wear. Keep the compressed folds and seams dark.
				const double Edge=.14*FMath::Max(0.,double(N.Z))+.12*N.X*N.X;
				const double Tone=Weathered.G/220.*(1.+Edge);
				if(Hide)
					Piece.Paint.Emplace(uint8(56.*Weathered.R/211.*(1.+Edge)),uint8(38.*Tone),
						uint8(25.*Weathered.B/220.*(1.+Edge)));
				else if(Trim)
					Piece.Paint.Emplace(uint8(33.*Tone),uint8(26.*Tone),uint8(19.*Tone));
				else Piece.Paint.Add(TrailPine(.90*Tone,0.));
			}
			const uint32 End=Section.BaseIndex+3*Section.NumTriangles;
			for(uint32 I=Section.BaseIndex;I<End;I+=3)
			{
				const uint32 A=Indices->Get(I)-First,B=Indices->Get(I+1)-First,C=Indices->Get(I+2)-First;
				if(A>=Size || B>=Size || C>=Size) return false;
				const int32 X=Map[A],Y=Map[B],Z=Map[C];
				if(X>0 && Y>0 && Z>0) HeadPiece.Triangles.Append({X-1,Y-1,Z-1});
				if(X<0 && Y<0 && Z<0) ChestPiece.Triangles.Append({-X-1,-Y-1,-Z-1});
			}
		}
		// Reject a different export or a streamed-out section before
		// changing visibility. Both source hoods have over 10k faces.
		if(Hood.Triangles.Num()<24000 || Collar.Triangles.Num()<9000 ||
			Bedroll.Triangles.Num()<12000 || Stitches.Triangles.IsEmpty() || Bag.Triangles.IsEmpty()) return false;
		WearVertices=Hood.Paint.Num()+Collar.Paint.Num()+Stitches.Paint.Num()+Bedroll.Paint.Num()+Bag.Paint.Num();
		Satchel=MoveTemp(Bag);
		FitTravelLayer(Outfit,TEXT("head"),Hood,Pine,WoolFinish);
		FitTravelLayer(Outfit,TEXT("spine_03"),Collar,Pine,WoolFinish);
		FitTravelLayer(Outfit,TEXT("head"),Stitches,Pine,WoolFinish);
		FitTravelLayer(Outfit,TEXT("spine_03"),Bedroll,Pine,WoolFinish);
		for(int32 I=0;I<Render->LODRenderData.Num();++I)
		{
			Outfit->ShowMaterialSection(Slot,INDEX_NONE,false,I);
			Outfit->ShowMaterialSection(Thread,INDEX_NONE,false,I);
			Outfit->ShowMaterialSection(Pack,INDEX_NONE,false,I);
		}
		return true;
	}

	void FitTrailPack(USkeletalMeshComponent* Outfit,FTravelMesh& Hide)
	{
		// The rigid pack and its new fastenings share the same spine bind
		// and hide shader. Batch them and weather only the added pieces.
		const int32 FirstPatch=Hide.Points.Num();
		// The flap curls over the top seam and drops around the stamped
		// compass. Let the side gussets carry more of its weight.
		auto Flap=[](double U,double T)
		{
			const double X=U*2.-1.;
			const double Edge=FMath::Pow(FMath::Abs(X),5.);
			const double Cut=FMath::SmoothStep(.16,.55,FMath::Abs(X));
			const double Sag=5.7*Cut-3.4*Edge;
			const double Press=FMath::Exp(-FMath::Square((FMath::Abs(X)-.6)*8.));
			const double Wrinkle=.34*FMath::Sin(15.*X+3.*T)+.19*FMath::Sin(26.*X-7.*T);
			return V(X*(16.7-.94*T*T),
				-31.2-8.45*FMath::Sin(1.82*T)+4.9*Edge+.7*Press+Wrinkle,
				143.1-7.1*T-Sag*T*T+.38*X+.3*Wrinkle);
		};
		Hide.Patch(48,12,Flap,FColor(54,34,22),true);
		Hide.Patch(48,2,[&](double U,double T)
		{
			return Flap(U,.952+.048*T)+V(0.,-.17,-.12);
		},FColor(86,61,42),true);
		Hide.Patch(48,2,[&](double U,double T)
		{
			return Flap(U,1.)+V(0.,5.2*T,-.22*FMath::Sin(PI*T));
		},FColor(24,14,9),true);
		for(double Side : {-1.,1.})
		{
			Hide.Patch(2,12,[&](double U,double T)
			{
				return Flap(.5+.5*Side,T)+V(-1.5*U*Side,5.*U,0.);
			},FColor(37,22,14),Side>0.);
			// Bridge the existing buckles to the bedroll. Use the same
			// strap centreline for both burnished edges.
			auto Strap=[&](double U,double T)
			{
				const double X=Side*(9.4+2.65*T*T)+3.12*(U-.5);
				const double Roll=FMath::Square(FMath::Max(0.,(T-.66)/.34));
				return V(X,-40.44+.48*FMath::Square(2.*U-1.)+8.12*Roll,
					121.1+21.8*T+.42*Side*T);
			};
			Hide.Patch(6,16,Strap,FColor(28,16,10));
			for(double Edge : {0.,.925})
				Hide.Patch(1,16,[&](double U,double T)
				{
					return Strap(Edge+.075*U,T)+V(0.,-.09,0.);
				},FColor(60,40,26));
		}
		for(int32 I=FirstPatch;I<Hide.Points.Num();++I)
		{
			const V& P=Hide.Points[I];
			const double Fade=1.+.34*FMath::PerlinNoise3D(P*.31)+.15*FMath::PerlinNoise3D(P*.87)
				-.33*FMath::SmoothStep(136.,142.,P.Z);
			FColor& C=Hide.Paint[I];
			C=FColor(uint8(C.R*Fade),uint8(C.G*Fade),uint8(C.B*Fade));
		}
		FitTravelLayer(Outfit,TEXT("spine_03"),Hide,Leather);
	}

	void FitTrailCowl(USkeletalMeshComponent* Outfit)
	{
		// The original hood splits above the temples in profile. The
		// folded facing bridges that gap, with clearance over the eyes.
		FTravelMesh Facing;
		auto Peak=[](double U,double T)
		{
			const double X=2.*U-1.;
			const double S=X*X;
			const double Fold=.48*FMath::Sin(8.*X+3.*T)+.24*FMath::Cos(14.*X-5.*T);
			return V(12.85*X*(1.-.22*T*T)+1.1*T,
				19.5-5.7*S-21.*T+.42*Fold,
				170.6-6.7*S+11.5*FMath::Sin(1.69*T)-5.1*T*T*T*T+Fold);
		};
		Facing.Patch(32,14,Peak,FColor(17,26,13),true);
		Facing.Patch(32,5,[&](double U,double T)
		{
			const double A=T*PI;
			return Peak(U,0.)+V(0.,.44*FMath::Sin(A)-1.2*T*T,.24*FMath::Cos(A)-.46*T);
		},FColor(25,32,17));
		FitTravelLayer(Outfit,TEXT("head"),Facing,Pine);
	}
}

bool ADBHero::TryTrailOutfit()
{
	if(bCheckedTrailOutfit) return TrailOutfit!=nullptr;
	bCheckedTrailOutfit=true;
	if(!FParse::Param(FCommandLine::Get(),TEXT("KaelenPreview"))) return false;
	TrailOutfit=DBCast::DressTraveller(this,Body.Get());
	if(TrailOutfit)
	{
		TravellerMantle=NewObject<UDBCape>(this);
		TravellerMantle->SetupAttachment(TrailOutfit.Get());
		TravellerMantle->RegisterComponent();
		UMaterialInterface* Mantle=DBCast::Cloak();
		TravellerMantle->Wear(Body.Get(),Mantle ? Mantle : TravellerFinish(Pine));
		auto* Gear=NewObject<UDBTravelGear>(this);
		Gear->SetupAttachment(RootComponent);
		Gear->RegisterComponent();
		Gear->Carry(Body.Get(),Blade.Get());
		return true;
	}
	// The Close export can't part with its stiff cloak. Every look wears
	// this one, with the cloth cloak and the finishes of the Close pass.
	const FString Name=TEXT("KaelenTrail"),Folder=TEXT("Artisans");
	const FString Base=TEXT("ArtExpansion/Characters/")+Folder+TEXT("/")+Name+TEXT("/")+Name;
	auto* Mesh=DBAssets::Find<USkeletalMesh>(Base+TEXT("/SkeletalMeshes/")+Name);
	if(!Mesh || !Body->GetSkeletalMeshAsset()) return false;

	// Interchange may remap the source hierarchy. Validate the actual imported
	// bind poses before sharing the combat pose, including the weapon socket.
	const auto& Driver=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto& Outfit=Mesh->GetRefSkeleton();
	if(Outfit.GetNum()!=Driver.GetNum() || Outfit.FindBoneIndex(TEXT("hand_r"))==INDEX_NONE) return false;
	for(int32 I=0;I<Outfit.GetNum();++I)
	{
		const FName Bone=Outfit.GetBoneName(I);
		const int32 J=Driver.FindBoneIndex(Bone);
		const int32 Parent=Outfit.GetParentIndex(I);
		const int32 Expected=Parent==INDEX_NONE ? INDEX_NONE : Driver.FindBoneIndex(Outfit.GetBoneName(Parent));
		if(J==INDEX_NONE || Driver.GetParentIndex(J)!=Expected ||
			!Outfit.GetRefBonePose()[I].Equals(Driver.GetRefBonePose()[J],.001))
		{
			UE_LOG(LogTemp,Warning,TEXT("KaelenPreview bind mismatch at %s"),*Bone.ToString());
			return false;
		}
	}
	TrailOutfit=NewObject<USkeletalMeshComponent>(this);
	TrailOutfit->SetupAttachment(RootComponent);
	TrailOutfit->SetRelativeTransform(Body->GetRelativeTransform());
	TrailOutfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailOutfit->SetCanEverAffectNavigation(false);
	TrailOutfit->SetSkeletalMeshAsset(Mesh);
	// The two trail exports share the exact UVs on these four sections.
	// Use the woven canvas and scuffed leather from the Close pass even
	// on the lighter mesh, without loading the second skeletal mesh.
	int32 Finishes=0;
	bool MattePack=false;
	for(int32 Slot=0;Slot<Mesh->GetMaterials().Num();++Slot)
	{
		const auto& Section=Mesh->GetMaterials()[Slot];
		if(!Section.MaterialInterface) continue;
		const FName Fabric=Section.MaterialSlotName;
		const bool Cloak=Fabric==TEXT("pine");
		const bool Pack=Fabric==TEXT("pack");
		if(Fabric==TEXT("plate"))
		{
			// The reference pictures give him layered shoulder guards of brown leather.
			// The export's bare metal finish could also turn solid black on this mesh.
			if(auto* Hide=DBAssets::Find<UMaterialInterface>(TEXT("ArtExpansion/Materials/Close/MI_Close_Kaelen_jerkin")))
			{
				TrailOutfit->SetMaterial(Slot,Hide);
				continue;
			}
		}
		if(Fabric==TEXT("latten"))
		{
			// The export's own brass still turned black here with little metal in it.
			// Aged brass on the rough linen finish keeps its colour in any light.
			if(auto* Linen=DBAssets::Find<UMaterialInterface>(TEXT("ArtExpansion/Materials/Close/MI_Close_Kaelen_thread")))
				if(auto* Brass=TrailOutfit->CreateDynamicMaterialInstance(Slot,Linen))
				{
					Brass->SetVectorParameterValue(TEXT("Dye"),FLinearColor(.48f,.30f,.12f));
					continue;
				}
		}
		if(Fabric==TEXT("plate") || Fabric==TEXT("latten"))
		{
			// Keep a narrow glint on the brass while breaking up the
			// mirror-like highlights on the sword guard and shoulder lames.
			const bool Buckle=Fabric==TEXT("latten");
			if(auto* Metal=TrailOutfit->CreateDynamicMaterialInstance(Slot))
			{
				Metal->SetScalarParameterValue(TEXT("RoughnessFactor"),Buckle ? .52f : .59f);
				// Keep a diffuse response on the weathered shoulder plates
				// when the only strong reflection is above the wearer.
				// Old dull brass shows its own colour even with nothing bright to reflect.
				Metal->SetScalarParameterValue(TEXT("MetallicFactor"),Buckle ? .25f : .64f);
				Metal->SetVectorParameterValue(TEXT("BaseColorFactor"),Buckle ?
					FLinearColor(.43f,.283f,.142f) : FLinearColor(.211f,.191f,.171f));
			}
			continue;
		}
		if(Fabric==TEXT("thread"))
		{
			// The bedroll and its end stitching use a shared rough linen map.
			auto* Linen=DBAssets::Find<UMaterialInterface>(TEXT("ArtExpansion/Materials/Close/MI_Close_Kaelen_thread"));
			if(Linen)
				if(auto* Roll=TrailOutfit->CreateDynamicMaterialInstance(Slot,Linen))
					Roll->SetVectorParameterValue(TEXT("Dye"),FLinearColor(.36f,.235f,.133f));
			continue;
		}
		if(!Cloak && !Pack && Fabric!=TEXT("jerkin") && Fabric!=TEXT("shirt")) continue;
		auto* Finish=DBAssets::Find<UMaterialInterface>(
			TEXT("ArtExpansion/Materials/Close/MI_Close_Kaelen_")+Fabric.ToString());
		if(Finish)
		{
			TrailOutfit->SetMaterial(Slot,Finish);
			++Finishes;
		}
		if(!Cloak && !Pack) continue;
		// TackLeather's roughness is fixed in its master. On the pack
		// retain the scanned hide pattern and use the softer, dry grain
		// of StormCanvas (mean roughness .735, versus .515 on the straps).
		if(Pack && Finish)
		{
			auto* Dry=DBAssets::Find<UMaterialInterface>(TEXT("ArtExpansion/Materials/Close/MI_Close_Kaelen_shirt"));
			auto* Hide=DBAssets::Find<UTexture2D>(TEXT("ArtExpansion/Characters/Close/KaelenTrailClose/KaelenTrailClose/Textures/fabric_leather_02_diff"));
			if(Dry && Hide)
				if(auto* Satchel=TrailOutfit->CreateDynamicMaterialInstance(Slot,Dry))
				{
					Satchel->SetTextureParameterValue(TEXT("Pattern"),Hide);
					Satchel->SetVectorParameterValue(TEXT("Dye"),FLinearColor(.87f,.965f,1.1f));
					MattePack=true;
					continue;
				}
		}
		// StormCanvas multiplies the linen, weave and baked fold shadows.
		// Keep a deep, muted pine in daylight. Moonlit folds get their
		// separation from the cool skylight.
		const FLinearColor PineDye=Finish ?
			FLinearColor(.279f,.289f,.099f) :
			FLinearColor(.18f,.39f,.17f);
		if(auto* Dye=TrailOutfit->CreateDynamicMaterialInstance(Slot))
			Dye->SetVectorParameterValue(Finish ? TEXT("Dye") : TEXT("BaseColorFactor"),
				Cloak ? PineDye : FLinearColor(.87f,.73f,.65f));
	}
	TrailOutfit->SetLeaderPoseComponent(Body.Get());
	TrailOutfit->RegisterComponent();
	int32 WearVertices=0;
	FitTrailCowl(TrailOutfit.Get());
	const int32 PineSlot=TrailOutfit->GetMaterialIndex(TEXT("pine"));
	FTravelMesh Satchel;
	auto* WoolFinish=TravellerFinish(Pine);
	if(SeparateTrailMantle(TrailOutfit.Get(),PineSlot,WoolFinish,Satchel,WearVertices))
	{
		// Attach to the outfit so T hides the entire traveller together.
		TravellerMantle=NewObject<UDBCape>(this);
		TravellerMantle->SetupAttachment(TrailOutfit.Get());
		TravellerMantle->RegisterComponent();
		TravellerMantle->Wear(Body.Get(),WoolFinish);
	}
	else
	{
		// A separated outfit already has weathering on every visible
		// piece. Avoid allocating and uploading a second vertex buffer
		// for the hidden skinned sections on the standard gameplay rig.
		WearVertices=ApplyTrailWear(TrailOutfit.Get());
	}
	FitTrailPack(TrailOutfit.Get(),Satchel);
	UE_LOG(LogTemp,Display,TEXT("Kaelen moving pine mantle=%d"),int32(TravellerMantle!=nullptr));
	UE_LOG(LogTemp,Display,TEXT("Kaelen gear matte pack=%d weathered vertices=%d"),int32(MattePack),WearVertices);
	UE_LOG(LogTemp,Display,TEXT("KaelenPreview active %s bones=%d close finishes=%d"),*Name,Outfit.GetNum(),Finishes);
	return true;
}

void ADBHero::ShowTraveller(bool bShow)
{
	if(bShow && TryTrailOutfit())
	{
		// Body remains the animation driver and owns the real hand_r sword.
		Body->SetVisibility(false);
		TrailOutfit->SetVisibility(true,true);
		return;
	}
	if(TrailOutfit) TrailOutfit->SetVisibility(false,true);
	// The uncovered style protrudes at the temples. Swap just the hair and
	// brows on this rig for the fitted fringe when wearing the hood.
	const int32 HairSlot=Body->GetMaterialIndex(TEXT("hair_short"));
	if(HairSlot!=INDEX_NONE)
		Body->ShowMaterialSection(HairSlot,HairSlot,!bShow,0);
	const int32 BrowSlot=Body->GetMaterialIndex(TEXT("brows"));
	if(BrowSlot!=INDEX_NONE)
		Body->ShowMaterialSection(BrowSlot,BrowSlot,!bShow,0);
	for (auto& Piece:TravellerGear) Piece->SetVisibility(bShow);
	if (!bShow || TravellerGear.Num()) return;
	const auto& Ref=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FTransform> Bind;
	for (int I=0;I<Ref.GetNum();++I)
	{
		const auto& Local=Ref.GetRefBonePose()[I];
		const int Parent=Ref.GetParentIndex(I);
		Bind.Add(Parent<0?Local:Local*Bind[Parent]);
	}
	FTravelMesh Batch[FabricCount];
	auto Mount=[&](FName Bone)
	{
		const int Index=Ref.FindBoneIndex(Bone);
		if (Index==INDEX_NONE) return;
		auto* Piece=NewObject<UProceduralMeshComponent>(this);
		Piece->SetupAttachment(Body,Bone);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetGenerateOverlapEvents(false);
		Piece->RegisterComponent();
		TravellerGear.Add(Piece);
		int Section=0;
		for (int I=0;I<FabricCount;++I)
		{
			auto& M=Batch[I];
			if (!M.Points.Num()) continue;
			if(I==Leather || I==Saddle)
			{
				// Scuffed high points catch more light than the underside of the flap.
				const FColor Hide=I==Leather ? FColor(57,33,22) : FColor(86,55,36);
				for(int J=0;J<M.Paint.Num();++J)
				{
					const V& P=M.Points[J];
					// Rounded corners and the rolled top fade first. The added
					// desaturated wear stays fixed to the hide as the wearer turns.
					const V& N=M.Normals[J];
					const double Scuff=FMath::Square(N.X)*.55+FMath::Max(0.,N.Z);
					const double Grain=FMath::Sin(P.X*.74+P.Z*.83)+.68*FMath::Cos(P.Y*1.68-P.Z*.4);
					const double Rub=FMath::Max(0.,FMath::Sin(.41*P.X-.25*P.Z+.78*Grain));
					const double Wear=(.85+.17*N.Z+.103*Grain+.09*Rub)*(M.Paint[J].R/255.);
					const double GrainBreak=FMath::Sin(P.Z*3.2+P.X*2.73+Grain)+FMath::Cos(P.Y*4.29-P.X*1.14);
					const double Fade=Scuff*12.+Rub*Rub*(12.+4.*GrainBreak);
					M.Paint[J]=FColor(uint8(Hide.R*Wear+Fade),uint8(Hide.G*Wear+.86*Fade),uint8(Hide.B*Wear+.68*Fade));
				}
			}
			M.Localise(Bind[Index]);
			Piece->CreateMeshSection(Section,M.Points,M.Triangles,M.Normals,M.UV,M.Paint,M.Tangents,false);
			Piece->SetMaterial(Section++,TravellerFinish(I));
			M=FTravelMesh();
		}
	};
	// Cut a face opening in an arched hood. The brim reaches past the brow.
	const auto Hood=[](double U,double T)
	{
		const double Edge=FMath::Pow(FMath::Abs(U*2-1),3.);
		const double Gather=1.-FMath::SmoothStep(.08,.53,T);
		const double A=(U-.5)*2.*(PI-.78+.24*T+Edge*(.055+.24*Gather));
		// The skull holds the crown round while loose fabric settles into
		// the nape and gathers against the shoulder carrying the scabbard.
		const double Crown=FMath::Max(0.,(T-.52)/.48);
		const double Round=FMath::Sqrt(1.-.946*Crown*Crown);
		const double Nape=FMath::Max(0.,FMath::Cos(A));
		const double Pinch=T-.37-.14*FMath::Sin(A*1.4+.26);
		// One diagonal compression fold catches on the collar. The opposite
		// side hangs loose, with a softer ridge running up toward the crown.
		const double Rear=FMath::Max(0.,FMath::Cos(A*.85));
		const double Roll=1./(1.+168.*FMath::Square(Pinch+.105));
		const double Crease=1./(1.+202.*Pinch*Pinch);
		const double Bias=A-.68+.62*(T-.49);
		const double Slouch=Rear*FMath::Sin(PI*T)/(1.+7.*Bias*Bias);
		// A fold from the crown collapses to one side as it meets the nape.
		// Keep both ridges outside the face opening and clear of the sword.
		const double Tuck=A-.71+.84*(T-.43)+.11*FMath::Sin(9.*T);
		const double Pull=FMath::SmoothStep(.28,.51,T)*(1.-FMath::SmoothStep(.85,1.,T));
		const double Pleat=Pull*(1.35/(1.+32.*FMath::Square(Tuck-.18))
			-1.54/(1.+68.*Tuck*Tuck));
		const double Wrinkle=(1.-T)*(.43*FMath::Sin(A*6.+T*8.)+.71*FMath::Sin(T*15.+A*2.4))
			+Rear*((1.-T)*(3.65*Roll-4.1*Crease)+Pleat)+2.35*Slouch;
		const double R=(14.6-1.2*T)*Round+Wrinkle+.19*FMath::Cos(10*A+T*4.);
		return V((R-.93*Rear*Pull)*FMath::Sin(A)+1.2*T*T+.56*FMath::Sin(7.*T)+Rear*1.45*FMath::Sin(T*PI*1.7),
			2.-2.8*T-R*1.26*FMath::Cos(A)+Edge*(3.9-5.1*Gather)-Nape*(1.-T)*2.8-1.2*Slouch,
			147.+33.*T+Edge*1.32*T+1.12*FMath::Sin(A*3.+3.*T)*(1.-T)-1.7*Slouch);
	};
	Batch[Pine].Patch(64,34,Hood,Wool);
	auto& HoodMesh=Batch[Pine];
	for(int I=0;I<HoodMesh.Paint.Num();++I)
	{
		const auto Tex=HoodMesh.UV[I];
		const double Weave=FMath::Cos(Tex.X*129.+Tex.Y*54.)*.065+FMath::Sin(Tex.X*73.-Tex.Y*81.)*.042;
		// Darken compressed fabric, leaving the nap lighter on exposed ribs.
		const double Bend=I%65!=0 && I%65!=64 ?
			V::DotProduct(HoodMesh.Normals[I+1]-HoodMesh.Normals[I-1],
				(HoodMesh.Points[I+1]-HoodMesh.Points[I-1]).GetSafeNormal()) : 0.;
		const double Tone=.72+Tex.Y*.28+Weave+.11*FMath::Max(0.,HoodMesh.Normals[I].Z)
			+FMath::Clamp(.27*Bend,-.23,.13);
		HoodMesh.Paint[I]=FColor(uint8(Wool.R*Tone),uint8(Wool.G*Tone),uint8(Wool.B*Tone));
	}
	Batch[Pine].Patch(48,6,[&](double U,double T)
	{
		return FMath::Lerp(Hood(U,1.),V(1.57,-.84,180.79),T)+V(0,0,.26*FMath::Sin(T*PI));
	},Wool);
	// The opening narrows beneath the jaw, then the brim arches over the
	// fringe. Reuse its boundary for the turned-under facing on both sides.
	constexpr double BrimHeight=.655;
	const auto Brow=[&](double U,double T)
	{
		const double H=BrimHeight+(1.-BrimHeight)*T;
		V P=FMath::Lerp(Hood(0,H),Hood(1,H),U);
		P.Y+=FMath::Sin(PI*U)*(3.74-1.84*T);
		P.Z+=FMath::Sin(PI*U)*(1.89-1.19*T)+.45*FMath::Sin(2.*PI*U)*(1.-T);
		return P;
	};
	Batch[Pine].Patch(24,12,Brow,Wool,true);
	Batch[Pine].Patch(24,3,[&](double U,double T)
	{
		return Brow(U,0.)+V(0,-T*4.2,.52*T-.49*FMath::Sin(PI*T));
	},Lining);
	for(int I=0;I<16;++I)
		Batch[Pine].Tube(Brow(I/16.,0.),Brow((I+1)/16.,0.),.47,.47,Hem);
	for(int S=0;S<2;++S)
	{
		Batch[Pine].Patch(8,21,[&](double U,double T)
		{
			const double Sign=S?1.:-1.;
			const V Rim=Hood(S,T*BrimHeight);
			const V Inside(Sign*(8.8+.54*FMath::Sin(PI*T)),6.7+2.*T,Rim.Z+.52*T);
			return FMath::Lerp(Rim,Inside,U)+V(-Sign*.69*FMath::Sin(PI*U),0,.55*FMath::Sin(PI*U+T*4.)*U);
		},Lining,S==0);
		for(int I=0;I<20;++I)
			Batch[Pine].Tube(Hood(S,BrimHeight*I*.05),Hood(S,BrimHeight*(I+1)*.05),.43,.43,Hem);
	}
	const auto BackSeam=[&](double T)
	{
		return Hood(.5+.047*FMath::Sin(PI*T)*(.45+T),T);
	};
	for(int I=0;I<34;++I)
		Batch[Pine].Tube(BackSeam(I/34.),BackSeam((I+1)/34.),.31,.31,FColor(37,47,33));

	// The forehead falls away quite sharply past the temples. Give each
	// lock a curved cross-section and a fine end instead of a flat cutout.
	// All lengths are in hero.glb bind coordinates, with +Y facing out.
	auto& Hair=Batch[Chestnut];
	const auto Lock=[&](V A,V B,V C,V D,double Width,double Depth,FColor Tone)
	{
		Hair.Patch(4,9,[&](double U,double T)
		{
			const double W=1.-T,X=U*2.-1.;
			const V P=A*(W*W*W)+B*(3.*T*W*W)+C*(3.*W*T*T)+D*(T*T*T);
			const V Axis=(B-A)*(W*W)+(C-B)*(2.*T*W)+(D-C)*(T*T);
			const V Across=V(-Axis.Z,0,Axis.X).GetSafeNormal();
			const double Taper=(.48+2.05*T)*(1.01-T);
			return P+Across*(X*Width*Taper)+V(0,Depth*(1.-X*X)*Taper,0);
		},Tone);
	};
	const FColor Umber(13,7,5),Brown(25,13,8),Glaze(45,25,14);
	// A continuous base keeps the scalp covered between the swept locks.
	Hair.Patch(28,8,[](double U,double T)
	{
		const double X=(U-.5)*(13.6-4.1*T),XX=X*X;
		const double Z=170.1+4.45*T-.042*XX+.32*FMath::Sin(.74*X);
		return V(X,15.93-.41*(Z-170.)-.047*XX-.0013*XX*XX,Z);
	},Umber,true);
	for(int Side:{-1,1})
	{
		const double S=Side;
		// Distinct parting, with the longer sweep falling across one brow.
		for(int K=0;K<8;++K)
		{
			const double U=K/7.,Jitter=FMath::Sin(K*4.33+S);
			const double X=1.62+S*(.9+5.34*U)-(S<0.?1.34:0.);
			const double Z=169.6-1.48*U*U+.76*Jitter+(S>0. ? .48 : 0.);
			const V Root(1.5+S*U*2.9,14.1-1.34*U,174.-.83*U);
			const V Arc(1.6+S*U*4.3,16.07-1.73*U,173.3+.37*Jitter);
			const V Curl(X-.66*S,16.58-.062*X*X,171.+.54*Jitter);
			const V End(X,16.23-.055*X*X-.00061*X*X*X*X,Z);
			Lock(Root,Arc,Curl,End,1.19+.21*Jitter,.51,K%3?Brown:Umber);
			Lock(Root,Arc+V(.16,.36,0),Curl+V(.13,.39,0),End+V(.17,.06,-.44),.118,.075,K%2?Glaze:Umber);
		}
		for(int K=0;K<6;++K)
		{
			const double U=K/5.,Jitter=FMath::Cos(3.7*K+S);
			const V A(S*(4.4+1.7*U),12.8-3.*U,172.-1.6*U);
			const V B(S*(6.7+1.04*U),14.9-3.6*U,169.8);
			const V C(S*(6.25+1.68*U),13.46-4.5*U,166.+Jitter);
			const V D(S*(6.06+1.77*U+.21*Jitter),12.68-5.1*U,163.4+1.52*Jitter);
			Lock(A,B,C,D,1.22,.65,K%2?Umber:Brown);
			Lock(A,B+V(0,.44,0),C+V(0,.55,0),D+V(-.17*S,0,-.79),.145,.08,Glaze);
		}
		// A soft inner brow flows into a continuous tapered arch. Leave a
		// clear gap above the eye surface and the bridge of the nose.
		const V Inner(.84*S,15.84,167.86+.06*S);
		const V Rise(2.24*S,16.22,168.22+.17*S);
		const V Arch(3.9*S,15.63,168.96+.17*S);
		const V Tail(5.64*S,13.96,167.42);
		Lock(Inner,Rise,Arch,Tail,.46,.14,Umber);
		for(int K=0;K<4;++K)
		{
			const double H=K*.099-.148;
			Lock(Inner+V(.05*S*K,.055,H),Rise+V(.11*S,.09,H+.05),
				Arch+V(-.11*S,.11,H+.04),Tail+V(-.12*S*K,.22,H),.087,.043,K==2?Brown:Umber);
		}
	}
	Lock(V(1.8,14.1,174),V(2.2,16.5,172.8),V(.26,16.8,171.4),V(.44,16.2,169.18),.68,.17,Brown);
	Lock(V(1.6,14.2,174),V(1.91,16.6,172.2),V(.02,16.97,171.7),V(-.07,16.23,168.94),.119,.08,Glaze);
	// hero.glb uses plain eyeballs. Follow the corneal curvature in bind space
	// so the eyelids still occlude the iris when seen in profile.
	auto& Eyes=Batch[EyePaint];
	for (int Side : {-1,1})
	{
		const auto Cornea=[Side](double X,double Z,double Radius)
		{
			return V(Side*2.9375+X,13.0385+FMath::Sqrt(Radius*Radius-X*X-Z*Z),165.8755+Z);
		};
		const int Start=Eyes.Paint.Num();
		Eyes.Patch(28,8,[&](double U,double T)
		{
			const double A=UE_TWO_PI*U,R=.002+.607*T;
			return Cornea(FMath::Cos(A)*R-Side*.025,FMath::Sin(A)*R+.015,1.411);
		});
		for (int J=0;J<=8;++J) for (int I=0;I<=28;++I)
		{
			const int Fleck=(I%28*13)%19;
			Eyes.Paint[Start+J*29+I]=J<4 ? FColor(3,4,4) : J>=7 ? FColor(13,16,12)
				: FColor(52+Fleck,47+Fleck,27+Fleck/2);
		}
		Eyes.Patch(10,1,[&](double U,double T)
		{
			const double A=UE_TWO_PI*U,R=.001+.068*T;
			return Cornea(FMath::Cos(A)*R-.17,FMath::Sin(A)*R+.16,1.425);
		},FColor(185,185,167));
	}
	Mount(TEXT("head"));

	// Three overlapping shoulder folds and a leather-lined collar.
	for(int K=0;K<3;++K)
	{
		const auto Cowl=[K](double U,double T)
		{
			const double A=U*PI*2,Drape=FMath::Cos(2*A);
			const double Fall=FMath::Sin(A+.63*K)+.54*FMath::Cos(3.*A-K*.88);
			const double Chin=FMath::Square(FMath::Max(0.,-FMath::Cos(A)));
			const double Gather=Chin*(1.-.33*K);
			// The shoulder carrying the sword compresses the lower layer.
			// Ease the upper one across it instead of stacking concentric rolls.
			const double Shoulder=FMath::Max(0.,FMath::Cos(A+.85));
			const double Tension=Shoulder*Shoulder*(K-1.);
			const double Ridge=FMath::Max(0.,FMath::Cos(A-.6))*FMath::Sin(4.*A+K*.8+T*1.4);
			const double R=18.1+4.56*K+1.67*FMath::Sin(3.6*T)-T*2.6+.48*FMath::Sin(7*A+K)+Fall
				-Gather*(1.26+.91*FMath::Sin(6.*A+T))-.81*Tension+.67*Ridge;
			return V(R*FMath::Sin(A),-1.8-R*(1.-.094*K)*FMath::Cos(A),
				151.5-K*4.1+7.4*T-2.7*Drape+1.2*FMath::Sin(A*3+K)+1.3*FMath::Sin(2*A+T)-1.8*Fall
				-Gather*(1.78+1.08*FMath::Sin(4.*A-.8*K))+1.21*Tension-.95*Ridge);
		};
		Batch[Pine].Patch(64,11,Cowl,K==1?FColor(30,42,28):Wool);
		Batch[Pine].Patch(64,2,[&](double U,double T)
		{
			const double A=U*PI*2.;
			return Cowl(U,0.)+V(-FMath::Sin(A),FMath::Cos(A),0.)*(1.12*(1.-T))
				-V(0.,0.,.32*FMath::Sin(PI*T));
		},K==2?Hem:Lining);
	}
	// Rounded satchel, flap and reinforced corners.
	int32 BagStart[FabricCount];
	for(int I=0;I<FabricCount;++I) BagStart[I]=Batch[I].Points.Num();
	Batch[Binding].Pack(V(0,-24,121),V(17.6,9.,22.1),.55);
	Batch[Leather].Pack(V(0,-26,121),V(17.4,9.4,21.6),.54);
	Batch[Leather].Pack(V(0,-37.2,110),V(13,4.8,9.4),.59);
	// A single sheet wraps each pocket. The straps, piping and stitches
	// share its curved surface, including the turnover above the opening.
	for(int Lid=0;Lid<2;++Lid)
	{
		const double Width=Lid?13.4:17.4;
		const auto Flap=[Lid,Width](double U,double T)
		{
			const double X=2.*U-1., E=X*X, A=FMath::Max(0.,T-.56)*4.05;
			const double Rise=FMath::Min(T,.56)*(Lid?13.6:23.7);
			const double Radius=Lid?4.6:8.6;
			const double Curl=FMath::Square(FMath::Max(0.,1.-T*4.));
			const double Tension=FMath::Exp(-86.*FMath::Square(FMath::Abs(X)-8./Width));
			const double Pucker=FMath::Sin(X*13.+T*4.)*.25+.17*FMath::Sin(X*5.-T*14.+X*T*13.);
			const double Dent=(.44*Tension+Pucker)*(1.-.72*T);
			return V(X*Width*(1.-.041*T-.068*E*Curl)+.34*FMath::Sin(T*3.9),
				(Lid?-44.1:-39.)+E*1.91+Radius*(1.-FMath::Cos(A))+Dent-Curl*.35,
				(Lid?109.5:123.)+Rise+Radius*FMath::Sin(A)+E*(Lid?2.:3.3)*(1.-1.63*T)
				+.39*X+.24*FMath::Sin(7.*X+T)+.87*Curl*E*E);
		};
		Batch[Saddle].Patch(44,23,Flap);
		// A split in the upper hide has been saddle-stitched by hand. Keep
		// the patch and thread on the same surface as the creased leather.
		if(!Lid)
		{
			const auto Repair=[&](double U,double T)
			{
				const double X=.079+.159*U+.013*FMath::Sin(5.1*T);
				return Flap(X,.102+T*.28+.068*U+.01*FMath::Sin(6.*U))+V(0,-.24,0);
			};
			Batch[Leather].Patch(9,10,Repair);
			const FColor Thread(143,91,47);
			for(int J=0;J<6;++J)
			{
				const double T=.06+J*.15;
				for(double Side:{.04,.96})
					Batch[Pine].Tube(Repair(Side-.054,T)+V(0,-.17,0),
						Repair(Side+.054,T+.028)+V(0,-.17,0),.113,.103,Thread);
				Batch[Pine].Tube(Repair(T,.94)+V(0,-.14,0),Repair(T+.07,.98)+V(0,-.14,0),.104,.098,Thread);
			}
		}
		// Short worn creases at the strap tension points fan across each lid.
		for(double S:{-1.,1.})
			for(int J=0;J<3;++J)
				Batch[Leather].Patch(8,2,[&](double U,double T)
				{
					const double X=.5+S*(3.24/Width-U*(.07+.026*J));
					const double Y=.145+J*.086+.012*T+(.13-.031*J)*U+.015*FMath::Sin(5.*U);
					return Flap(X,Y)+V(0,-.094-.061*FMath::Sin(PI*U),0);
				},FColor(178,178,178),S>0.);
		// Flexible gussets close the side below the rolled lid.
		for(double Side:{0.,1.})
		{
			Batch[Leather].Patch(9,16,[&](double U,double T)
			{
				const V Edge=Flap(Side,.92*T);
				const V Inside((Side-.5)*(Lid?21.:26.),Lid?-36.:-27.,(Lid?108.:121.)+T*(Lid?10.:20.));
				return FMath::Lerp(Edge,Inside,U)+V((Side-.5)*FMath::Sin(U*PI)*FMath::Sin(13.*T),0,0);
			},FColor(195,195,195),Side==0.);
		}
		Batch[Leather].Patch(40,2,[&](double U,double T)
		{
			return Flap(U,T*.088)+V(0,-.15,0);
		});
		for(double S:{-1.,1.})
		{
			const auto Strap=[&](double U,double T)
			{
				const double Vary=(U-.5)*(Lid?2.38:2.87);
				const double Path=(S*8.+Vary+.24*FMath::Sin(T*5.+S))/(Width*(1.-.041*T));
				const double Arc=FMath::Max(0.,T-.56)*4.05;
				const double Lift=.42+.21*FMath::Sin(PI*U);
				return Flap(.5+.5*Path,T)+V(0,-Lift*FMath::Cos(Arc),Lift*FMath::Sin(Arc));
			};
			Batch[Leather].Patch(6,23,Strap,FColor(198,198,198));
			if(!Lid)
			{
				Batch[Leather].Patch(6,7,[&](double U,double T)
				{
					const V Anchor(S*7.+(U-.5)*2.8,-16.,138.);
					return FMath::Lerp(Strap(U,1.),Anchor,T)+V(0,0,1.14*FMath::Sin(T*PI));
				},FColor(198,198,198));
			}
			for(double Side:{0.,1.})
				Batch[Saddle].Patch(1,22,[&](double U,double T)
				{
					return Strap(Side*.937+.063*U,T)+V(0,-.045,.046);
				});
			for(int J=0;J<(Lid?2:4);++J)
			{
				const V Rivet=Strap(.5,.32+J*.074);
				Batch[Binding].Pack(Rivet+V(0,-.07,0),V(.24,.11,.24),.95);
			}
		}
		// Puckering and recessed tooling around the rolled leather perimeter.
		for(int Side=0;Side<2;++Side)
		{
			const double Edge=Side?.979:.021;
			for(int J=0;J<13;++J)
			{
				const V Q=Flap(Edge,J/13.);
				const V Next=Flap(Edge,(J+1)/13.);
				Batch[Leather].Tube(Q,Next,.27,.27);
				const V Shift(Side?-.51:.51,-.16,0);
				Batch[Pine].Tube(Q+Shift,FMath::Lerp(Q,Next,.56)+Shift,.087,.087,FColor(157,97,48));
			}
		}
		for(int J=0;J<40;++J)
		{
			Batch[Leather].Tube(Flap(J/40.,0),Flap((J+1)/40.,0),.36,.36);
			const V Offset(0,-.25,0);
			const double Stitch=Lid?.067:.047;
			Batch[Pine].Tube(Flap(J/40.,Stitch)+Offset,Flap((J+.63)/40.,Stitch)+Offset,.115,.115,FColor(164,114,71));
		}
	}
	// Worn carrying loop anchored just behind the rolled lip.
	Batch[Leather].Patch(8,18,[](double U,double T)
	{
		const double A=PI*T,H=2.*PI*U;
		return V((7.4+.61*FMath::Cos(H))*FMath::Cos(A),-26.8+1.37*FMath::Sin(H),
			142.1+(6.45+.61*FMath::Cos(H))*FMath::Sin(A)+.35*FMath::Sin(3.*A));
	});
	auto Buckle=[&](double X,double Y,double H,double Width)
	{
		for(int S:{-1,1})
		{
			Batch[Brass].Tube(V(X+Width*S,Y,H-1.45),V(X+Width*S,Y,H+1.45),.26,.26);
			Batch[Brass].Tube(V(X-Width,Y,H+1.45*S),V(X+Width,Y,H+1.45*S),.26,.26);
		}
		Batch[Brass].Tube(V(X,Y,H-1.45),V(X,Y-.34,H+.68),.16,.16);
	};
	for(int S:{-1,1})
	{
		const double X=S*8.;
		Batch[Leather].Pack(V(X,-38.84,125.6),V(1.53,.55,3.37));
		// The straps bend around the lip of the smaller pocket.
		Batch[Leather].Patch(6,15,[X](double U,double T)
		{
			return V(X+2.56*(.5-U)+.36*FMath::Sin(T*PI),-39.24-4.67*T*T-.16*FMath::Sin(U*PI),
				124.-8.3*T+.24*FMath::Sin(PI*T));
		});
		Batch[Leather].Patch(6,10,[X,S](double U,double T)
		{
			const double D=U-.5;
			return V(X+2.42*D+.35*S*T,-44.2+1.66*T-.27*FMath::Sin(PI*U),
				111.-T*(6.5+.56*S)+T*T*D*D*3.2);
		},FColor(202,202,202),true);
		Buckle(X,-39.91,127.6,1.67);
		Buckle(X,-44.65,109.6,1.44);
		Batch[Saddle].Pack(V(X,-39.77,125.14),V(1.62,.37,.51));
		Batch[Saddle].Pack(V(X,-44.35,107.36),V(1.46,.38,.46));
		Batch[Leather].Pack(V(18.1*S,-26.4,112),V(5.,6.8,8.4));
		Batch[Saddle].Pack(V(19.5*S,-27,117),V(4.4,7.4,4.),.63);
		Batch[Binding].Pack(V(19*S,-34,114),V(1.26,.62,5.3));
		Buckle(19*S,-34.7,113.5,1.57);
	}
	// A few loops of braided hemp lashed to the free side of the pack.
	for(int K=0;K<4;++K)
	{
		Batch[Pine].Patch(7,44,[K](double U,double T)
		{
			const double A=T*2.*PI;
			const double Twist=U*2.*PI+A*11.;
			const double R=.66+.078*FMath::Sin(Twist*3.);
			const double Radial=R*FMath::Cos(Twist);
			const double C=FMath::Cos(A),S=FMath::Sin(A);
			return V(18.53+K*.51+(3.45+Radial)*C-.78*S,
				-31.85-K*.9+R*FMath::Sin(Twist)-C*.93,
				129.+(8.2+.34*K+Radial)*S+.27*C);
		},K%2?FColor(113,78,40):FColor(139,96,52));
	}
	Batch[Leather].Pack(V(18.2,-32.6,137.75),V(1.55,4.64,1.84),.64);
	Batch[Brass].Pack(V(18.2,-37.2,137.75),V(.49,.31,.49),.9);
	for(int I=0;I<FabricCount;++I) Batch[I].FitSatchel(BagStart[I]);
	// A second blade rides under the pack. Its chape emerges low over the left hip.
	const V Guard(-15,-26,147);
	const V Hilt=V(-.5,.13,.86).GetSafeNormal();
	const V Cross=V(.86,0,.5).GetSafeNormal();
	const auto Along=[&](double D){return Guard+Hilt*D;};
	Batch[Leather].Tube(Along(-72),Guard,1.86,3.28);
	Batch[Steel].Tube(Along(-79),Along(-71),.08,2.02);
	for(double D:{-71.,-69.7,-11.,-9.8,-2.7,-1.})
	{
		const double R=3.45+.02*D;
		Batch[Binding].Tube(Along(D-.58),Along(D+.58),R,R);
		Batch[Brass].Tube(Along(D-.18),Along(D+.18),R+.08,R+.08);
	}
	for(int Side:{-1,1})
	{
		const V Elbow=Guard+Cross*(Side*6.);
		const V Tip=Guard+Cross*(Side*10.)-Hilt*1.28;
		Batch[Steel].Tube(Guard,Elbow,1.51,.76);
		Batch[Steel].Tube(Elbow,Tip,.79,.59);
		Batch[Steel].Pack(Tip,V(.9,.79,.92),.87);
	}
	Batch[Steel].Pack(Guard,V(2.92,2.11,2.31),.75);
	Batch[Brass].Pack(Guard+V(0,-2.,0),V(1.16,.52,1.24),.87);
	Batch[Leather].Tube(Guard,Along(22),1.65,1.45);
	// Wind a continuous raised leather strip around the grip.
	Batch[Saddle].Patch(132,4,[&](double U,double T)
	{
		const double A=U*PI*20.;
		const V Radial=Cross*FMath::Cos(A)+V::CrossProduct(Hilt,Cross)*FMath::Sin(A);
		return Along(1.45+19.*U+.65*T)+Radial*(1.65-.17*U+.14*FMath::Sin(T*PI));
	});
	for(double D:{2.,20.9}) Batch[Steel].Tube(Along(D-.56),Along(D+.56),1.91,1.91);
	// Faceted scent-stopper pommel and collar following the grip axis.
	const V PommelNormal=V::CrossProduct(Hilt,Cross).GetSafeNormal();
	Batch[Steel].Patch(12,10,[&](double U,double T)
	{
		const double A=2.*PI*U;
		const double R=1.54+1.27*FMath::Sin(PI*T)-.46*T;
		return Along(21.+4.92*T)+(Cross*FMath::Cos(A)+PommelNormal*FMath::Sin(A))*R;
	});
	Batch[Brass].Tube(Along(21.35),Along(21.83),2.16,2.24);
	Batch[Brass].Tube(Along(25.38),Along(25.96),1.67,1.15);
	Batch[Steel].Tube(Along(25.96),Along(26.37),1.16,.01);
	Mount(TEXT("spine_03"));

	for(int S:{-1,1})
	{
		const V Axis=V(-S*.66,0,.75).GetSafeNormal();
		const V Shoulder(S*19,2,142);
		for(int K=0;K<3;++K)
		{
			const V Rim=Shoulder-Axis*(6.+K*4.8);
			const double R=13.-K*1.25;
			const V Across=V::CrossProduct(Axis,V(0,1,0));
			const auto Plate=[&](double U,double T)
			{
				const double A=2.*PI*U;
				const V Normal=Across*FMath::Sin(A)+V(0,1,0)*FMath::Cos(A);
				return Rim+Axis*(T*7.1+1.5*FMath::Cos(2*A))+
					Normal*(R*(1.-.17*T)+.86*FMath::Sin(T*PI));
			};
			Batch[Leather].Patch(32,8,Plate);
			Batch[Binding].Patch(32,4,[&](double U,double T)
			{
				const V P=Plate(U,.16*T);
				return P+(P-Rim).GetSafeNormal()*(.21+.31*FMath::Sin(T*PI));
			});
			for(double U:{.41,.5,.59})
			{
				const V P=Plate(U,.29);
				Batch[Brass].Pack(P,V(.49,.53,.49),.92);
			}
		}
		Batch[Leather].Pack(Shoulder,V(10.8,10.5,9.8),.96);
		Mount(S>0?TEXT("upperarm_l"):TEXT("upperarm_r"));
	}
	TravellerMantle=NewObject<UDBCape>(this);
	TravellerMantle->SetupAttachment(Body.Get());
	TravellerMantle->RegisterComponent();
	TravellerMantle->Wear(Body.Get(),TravellerFinish(Pine));
	TravellerGear.Add(TravellerMantle);
}
