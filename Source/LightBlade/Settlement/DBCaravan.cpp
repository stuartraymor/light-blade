#include "Settlement/DBCaravan.h"

#include "DBAssets.h"
#include "CollisionShape.h"
#include "Player/DBAnimInstance.h"
#include "World/DBWorld.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace CaravanArt
{
	constexpr double WheelRadius = 52.;
	constexpr double WheelTrack = 80.;
	constexpr double CartSpeed = 118.;
	// A_stroll and A_walk move a planted sole 74 cm in 20 frames at 30 Hz.
	// Scale the clip clock independently of the cart's cruise speed.
	constexpr double StrideSpeed = 111.;
	constexpr double ShaftLength = 163.;
	FVector DrawPin(double Side) { return FVector(74., 48.*Side, 65.); }

	// Hearthhaven's parked cart bakes both wheels into the chassis. Use
	// the same local oak and iron and its dimensions, but split the axle,
	// canted spokes and iron tyres into independently rotating assemblies.
	struct FJoinery
	{
		TArray<FVector> Vertices, Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colours;
		TArray<int32> Triangles;
		TArray<FProcMeshTangent> Tangents;

		template<typename Surface>
		void Sheet(int32 Across, int32 Along, const FVector2D& Repeat, FColor Tint, Surface Point)
		{
			const int32 First = Vertices.Num();
			const int32 Row = Across + 1;
			for (int32 J = 0; J <= Along; ++J)
				for (int32 I = 0; I <= Across; ++I)
				{
					const double U = double(I) / Across, V = double(J) / Along;
					const int32 A = Vertices.Add(Point(U, V));
					UVs.Emplace(Repeat.X * U, Repeat.Y * V);
					Colours.Add(Tint);
					if (I < Across && J < Along)
						Triangles.Append({ A, A + Row, A + 1, A + 1, A + Row, A + Row + 1 });
				}
			for (int32 J = 0; J <= Along; ++J)
				for (int32 I = 0; I <= Across; ++I)
				{
					const int32 A = First + I + J * Row;
					const FVector DX = Vertices[A + (I < Across)] - Vertices[A - (I > 0)];
					const FVector DY = Vertices[A + Row * (J < Along)] - Vertices[A - Row * (J > 0)];
					Normals.Add(FVector::CrossProduct(DX, DY).GetSafeNormal());
					Tangents.Emplace(DX.GetSafeNormal(), false);
				}
		}

		void Beam(FVector A, FVector B, double Width, double Height, FColor Tint = FColor::White)
		{
			const FVector Direction = (B - A).GetSafeNormal();
			const FVector Right = FVector::CrossProduct(
				FMath::Abs(Direction.Y) > .96 ? FVector::UpVector : FVector::RightVector, Direction).GetSafeNormal();
			const FVector Centre = (A + B) * .5;
			const FVector Axes[] = { (B - A) * .5, Right * (Width * .5),
				FVector::CrossProduct(Direction, Right) * (Height * .5) };
			for (int32 Face = 0; Face < 3; ++Face)
				for (int32 Side : {-1, 1})
				{
					const FVector X = Axes[(Face + 1) % 3] * Side;
					const FVector Y = Axes[(Face + 2) % 3];
					Sheet(1, 1, FVector2D(X.Size() / 42., Y.Size() / 42.), Tint,
						[&](double U, double V)
						{
							return Centre + Axes[Face] * Side + X * (2.*U - 1.) + Y * (2.*V - 1.);
						});
				}
		}

		// A low domed fastener pressed into the garment, batched with
		// its rolled edge. The dipped skirt hides the join on a curve.
		void Rivet(FVector P, FVector Normal, double Radius)
		{
			Normal.Normalize();
			FVector X,Y;
			Normal.FindBestAxisVectors(X,Y);
			Y=FVector::CrossProduct(Normal,X);
			Sheet(7,3,{.1,.03},FColor::White,[&](double U,double V)
			{
				const double A=2.*PI*U;
				const double R=Radius*FMath::Cos(1.55*V);
				return P+X*(R*FMath::Cos(A))+Y*(R*FMath::Sin(A))
					+Normal*(Radius*(.87*FMath::Sin(1.55*V)-.23));
			});
		}

		void Band(double Radius, double Inner, double HalfWidth, FColor Tint)
		{
			// Revolve a rectangular section around the axle, keeping the
			// tyre's sharp edges distinct from the wood beneath it.
			const FVector2D Profile[] = { {Radius,-HalfWidth}, {Radius,HalfWidth},
				{Inner,HalfWidth}, {Inner,-HalfWidth}, {Radius,-HalfWidth} };
			for (int32 I = 0; I < 4; ++I)
				Sheet(40, 1, FVector2D(Radius / 10., .24), Tint, [&](double U, double V)
				{
					const FVector2D P = FMath::Lerp(Profile[I], Profile[I+1], V);
					const double A = -2.*PI*U;
					return FVector(P.X * FMath::Cos(A), P.Y, P.X * FMath::Sin(A));
				});
		}

		void Finish(UProceduralMeshComponent* Mesh, int32 Section, const TCHAR* Path)
		{
			Mesh->CreateMeshSection(Section, Vertices, Triangles, Normals, UVs, Colours, Tangents, false);
			Mesh->SetMaterial(Section, DBAssets::Find<UMaterialInterface>(Path));
		}
	};

	constexpr auto Oak = TEXT("Trial/Town/cart/cart/Materials/lb_oak_grey");
	constexpr auto Iron = TEXT("Trial/Town/cart/cart/Materials/lb_iron");
	constexpr auto Canvas = TEXT("Trial/Wardrobe/M_TravellerWool");
	constexpr auto Saddle = TEXT("Trial/Wardrobe/M_TravellerHide");
	constexpr auto Steel = TEXT("Trial/Wardrobe/M_BlackenedSteel");
	constexpr auto Brass = TEXT("Trial/Wardrobe/M_Dawn_gold");
	constexpr auto Trade = TEXT("ArtExpansion/Characters/Tools/TradeTools/TradeTools/StaticMeshes/");

	void Decor(UPrimitiveComponent* Piece)
	{
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCanEverAffectNavigation(false);
	}

	UStaticMeshComponent* Prop(USceneComponent* Parent, const FString& Path, const FTransform& Local,
		FName Bone = NAME_None)
	{
		auto* Mesh = DBAssets::Find<UStaticMesh>(Path);
		if (!Mesh) return nullptr;
		auto* Part = NewObject<UStaticMeshComponent>(Parent->GetOwner());
		Part->SetupAttachment(Parent, Bone);
		Part->SetRelativeTransform(Local);
		Part->SetStaticMesh(Mesh);
		Decor(Part);
		Part->RegisterComponent();
		return Part;
	}

	FTransform At(double X, double Y, double Z, double Scale = 1., double Yaw = 0.)
	{
		return FTransform(FRotator(0., Yaw, 0.), FVector(X, Y, Z), FVector(Scale));
	}

	// All measurements below are in the walking skeleton's bind frame.
	// A single rigid section follows each joint instead of rebuilding it
	// in Tick. The helmet, hood and lames follow the turns in the pose layer.
	void Wear(USkeletalMeshComponent* Walker, FName Joint, FJoinery& Garment,
		const TCHAR* Material, FJoinery& Trim, const TCHAR* TrimMaterial)
	{
		const auto& Ref = Walker->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 I = Ref.FindBoneIndex(Joint);
		if (I == INDEX_NONE) return;
		FTransform Rest = Ref.GetRefBonePose()[I];
		for (int32 P = Ref.GetParentIndex(I); P != INDEX_NONE; P = Ref.GetParentIndex(P))
			Rest *= Ref.GetRefBonePose()[P];
		auto* Piece = NewObject<UProceduralMeshComponent>(Walker->GetOwner());
		Piece->SetupAttachment(Walker,Joint);
		Piece->SetRelativeTransform(Rest.Inverse());
		Decor(Piece);
		Piece->SetCullDistance(Walker->LDMaxDrawDistance);
		Garment.Finish(Piece,0,Material);
		if (!Trim.Vertices.IsEmpty()) Trim.Finish(Piece,1,TrimMaterial);
		Piece->RegisterComponent();
	}

	void FitWatchHelm(USkeletalMeshComponent* Walker, bool Captain)
	{
		// The guard already wears a round steel cap, widest at 174 cm.
		// Keep clearance up to the temples, then draw the bascinet to a
		// swept point with a raised centre ridge above the narrow sight.
		FJoinery Plate, Edges;
		auto Crown = [Captain](double U, double V)
		{
			const double A = (.5-U)*2.*PI;
			const double R = 1.-.995*FMath::Pow(V,4.1);
			const double Front = FMath::Cos(A);
			const double Peak = FMath::Max(Front,0.);
			const double Ridge = FMath::Pow(Peak,48.)*R;
			const double Tip = Captain ? 0. : V*V*V*V;
			return FVector(13.85*R*FMath::Sin(A),
				2.8+16.8*R*Front-3.7*V*V+1.1*Peak*Peak*(1.-V)+1.54*Ridge-1.8*Tip,
				167.35+22.7*V-7.9*(1.-Peak)*FMath::Pow(1.-V,3.)+.34*Ridge+.36*Tip);
		};
		Plate.Sheet(40,14,{1.55,.42},FColor::White,Crown);
		Edges.Sheet(40,3,{1.2,.03},FColor::White,[&](double U,double V)
		{
			FVector P = Crown(U,V*.047);
			return P + (P-FVector(0.,3.,167.)).GetSafeNormal()*(.27+.19*FMath::Sin(PI*V));
		});
		if (!Captain)
		{
			// Catch the skylight on the arris of the travelling watch helm.
			Edges.Sheet(4,16,{.05,.48},FColor::White,[&](double U,double V)
			{
				const double W=2.*U-1.,Lift=.28+.49*(1.-FMath::Abs(W));
				return Crown(.5+(.011+.013*V)*W,.965*V)+FVector(0.,Lift*(1.-V),Lift*V);
			});
			for(double U : {.145,.24,.32,.41,.59,.68,.76,.855})
			{
				const FVector P=Crown(U,.114);
				Edges.Rivet(P,FVector(P.X,P.Y-2.8,0.),.76);
			}
		}
		auto Visor = [Captain](double U,double V)
		{
			const double A = (.5-U)*3.64;
			const double Front = FMath::Cos(A);
			const double R = 11.1+2.6*V+.44*FMath::Sin(PI*V);
			const double Keel = FMath::Exp(-FMath::Abs(A)*5.);
			// Break the visor over the nose. The cheeks tuck in toward
			// the jaw, with a pronounced upper lip framing the sight.
			const double Jaw=Captain ? 0. : FMath::Square(1.-V);
			const double Beak=Captain ? 0. : (.79+.56*V)*FMath::Exp(-FMath::Abs(A)*2.3);
			return FVector((R-1.13*Jaw)*FMath::Sin(A),4.+Front*(R+3.1)+(1.2+2.1*V)*Keel+Beak,
				151.7+V*(Captain ? 13.5 : 14.07)-1.2*Front+1.16*V*Keel+Jaw*(2.7-2.2*Front));
		};
		if(Captain)
			Plate.Sheet(36,9,{.88,.27},FColor::White,Visor);
		else
		{
			// Real openings between the raised steel ribs. A recessed
			// backing keeps the beard from coming through the breaths.
			Plate.Sheet(40,3,{.88,.09},FColor::White,[&](double U,double V){return Visor(U,.28*V);});
			Plate.Sheet(40,3,{.88,.09},FColor::White,[&](double U,double V){return Visor(U,.72+.28*V);});
			for(double Side : {-1.,1.})
			{
				auto Cheek=[&](double T,double V)
				{
					return Visor(.5+Side*T,.28+.44*V);
				};
				Plate.Sheet(14,4,{.32,.11},FColor::White,[&](double U,double V)
				{
					return Cheek(.14+.36*(Side>0. ? U : 1.-U),V);
				});
				Plate.Sheet(10,4,{.16,.11},FColor::White,[&](double U,double V)
				{
					return Cheek(.14*(Side>0. ? U : 1.-U),V)-FVector(0.,1.64,0.);
				});
				for(double Offset : {.0175,.0575,.0975,.1375})
					Plate.Sheet(4,4,{.04,.11},FColor::White,[&](double U,double V)
					{
						const double W=2.*U-1.;
						return Cheek(Offset+.014*W*Side,V)+FVector(0.,.23-.72*W*W*W*W,0.);
					});
			}
			Plate.Sheet(4,4,{.03,.11},FColor::White,[&](double U,double V)
			{
				return Visor(.5+.016*(U-.5),.28+.44*V);
			});
		}
		Edges.Sheet(36,2,{.8,.025},FColor::White,[&](double U,double V)
		{
			return Visor(U,.936+.064*V)+FVector(0.,.32,0.);
		});
		// The flared throat lame overlaps the tunic collar, stopping
		// above the baldric. Keep the overlapping lip on the helmet.
		auto Throat = [](double U,double V)
		{
			const double A = (.5-U)*3.91;
			const double Front = FMath::Cos(A);
			const double Flare = FMath::Square(1.-V);
			return FVector((12.5+6.3*Flare)*FMath::Sin(A),
				3.7+(15.1+4.65*Flare)*Front+.73*FMath::Pow(FMath::Max(0.,Front),16.),
				148.7+5.2*V-5.65*Front*Flare);
		};
		Plate.Sheet(28,5,{1.1,.26},FColor::White,Throat);
		Edges.Sheet(28,1,{1.,.02},FColor::White,[&](double U,double V)
		{
			return Throat(U,V*.045)+FVector(0.,.14,-.22);
		});
		// A rolled edge and domed pins on the rotating cheek plates.
		for (double S : {-1.,1.})
		{
			Edges.Sheet(12,4,{.17,.07},FColor::White,[S](double U,double V)
			{
				const double A = S*2.*PI*U;
				const double Radius = 2.05*FMath::Cos(1.56*V);
				return FVector(S*(13.53+1.36*FMath::Sin(1.56*V)),
					4.7+Radius*FMath::Cos(A),162.35+Radius*FMath::Sin(A));
			});
			if (!Captain) continue;
			for (double U : {.047,.083,.119})
			{
				const FVector A = Visor(.5+U*S,.31);
				const FVector B = Visor(.5+U*S,.77);
				Plate.Beam(A,B,.63,.94);
			}
		}
		Wear(Walker,TEXT("head"),Plate,Steel,Edges,Captain ? Brass : TEXT("Trial/Wardrobe/M_Dawn_steel2"));
	}

	// An open sallet leaves the swordsman's face visible, with a turned
	// brass lip above the brow and a longer tail over the nape.
	void FitRoadSallet(USkeletalMeshComponent* Walker)
	{
		FJoinery Skull,Binding;
		auto Shell=[](double U,double V)
		{
			const double A=(.5-U)*2.*PI;
			const double Front=FMath::Cos(A),R=FMath::Cos(1.569*V);
			const double Tail=1.-FMath::Max(Front,0.);
			const double Flare=FMath::Max(0.,-Front)*FMath::Square(1.-V);
			return FVector(13.22*R*FMath::Sin(A),3.+15.6*R*Front-3.5*V*V-5.1*Flare,
				169.5+14.65*FMath::Sin(1.569*V)-10.*Tail*(1.-V)-3.4*Flare);
		};
		Skull.Sheet(36,12,{1.6,.5},FColor::White,Shell);
		Binding.Sheet(36,4,{1.55,.04},FColor::White,[&](double U,double V)
		{
			const FVector P=Shell(U,.06*V);
			return P+FVector(P.X,P.Y-3.,0.).GetSafeNormal()*(.24+.32*FMath::Sin(PI*V));
		});
		// The swordsman keeps an open brow and beard. Riveted cheek
		// guards hang from the temples and fold back over the ears.
		for(double Side : {-1.,1.})
		{
			auto Cheek=[&](double U,double V)
			{
				const double T=Side>0. ? U : 1.-U;
				const double A=1.68-.87*T+.22*V;
				const double R=12.4-.57*FMath::Sin(PI*V)+.68*V;
				return FVector(Side*R*FMath::Sin(A),3.1+(R+2.15)*FMath::Cos(A),
					151.3+3.8*T*T+V*(11.4+1.6*T)-1.56*FMath::Sin(PI*T));
			};
			Skull.Sheet(10,6,{.36,.31},FColor::White,Cheek);
			Binding.Sheet(10,2,{.36,.05},FColor::White,[&](double U,double V)
			{
				return Cheek(U,V*.082)+FVector(.24*Side,.14,0.);
			});
			Binding.Rivet(Cheek(.5,.98),FVector(Side,.25,0.),1.3);
			for(double Delta : {.095,.3,.41})
			{
				const FVector P=Shell(.5+Side*Delta,.115);
				Binding.Rivet(P,FVector(P.X,P.Y-3.,3.),.82);
			}
		}
		Wear(Walker,TEXT("head"),Skull,Steel,Binding,Brass);
	}

	// Reuse the actual skinned fingers for leather inside the gauntlet.
	// Both road suits have separate face and hand islands on one skin
	// section. Shade the gloves and the tabard in the same bind-pose pass.
	void WeatherEscortSuit(USkeletalMeshComponent* Costume,bool Mage)
	{
		auto* Render=Costume->GetSkeletalMeshRenderData();
		const int32 Skin=Costume->GetMaterialIndex(TEXT("skin"));
		const int32 Tabard=Costume->GetMaterialIndex(TEXT("skirt"));
		const int32 Sleeve=Costume->GetMaterialIndex(TEXT("shirt"));
		const int32 Plate=Costume->GetMaterialIndex(TEXT("plate"));
		const int32 Greaves=Costume->GetMaterialIndex(TEXT("greaves"));
		const int32 Hide=Costume->GetMaterialIndex(TEXT("jerkin"));
		if(!Render || Skin==INDEX_NONE) return;
		for(int32 LODIndex=0;LODIndex<Render->LODRenderData.Num();++LODIndex)
		{
			const auto& LOD=Render->LODRenderData[LODIndex];
			const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
			const auto& Colours=LOD.StaticVertexBuffers.ColorVertexBuffer;
			const uint32 Count=Positions.GetNumVertices();
			if(!Count || Colours.GetNumVertices()!=Count || !Positions.GetAllowCPUAccess() ||
				!Colours.GetAllowCPUAccess() || !Positions.GetVertexData() || !Colours.GetVertexData()) continue;
			TArray<FColor> Paint;
			for(const auto& Section:LOD.RenderSections)
			{
				const int32 Slot=Section.MaterialIndex;
				const bool Armour=!Mage && Greaves!=INDEX_NONE && (Slot==Plate || Slot==Greaves);
				if(!Armour && Slot!=Tabard && Slot!=Hide && Slot!=(Mage ? Sleeve : Skin)) continue;
				const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
				if(End>Count) continue;
				if(Paint.IsEmpty())
				{
					Paint.SetNumUninitialized(int32(Count));
					for(uint32 I=0;I<Count;++I) Paint[I]=Colours.VertexColor(I);
				}
				for(uint32 I=Section.BaseVertexIndex;I<End;++I)
				{
					const FVector P(Positions.VertexPosition(I));
					FColor& C=Paint[I];
					if(Armour)
					{
						// Cool broad planes, worn raised edges, dark at the
						// belt and greave cuffs. Follow the original skinned
						// plate so the finish bends with the armour.
						const bool Shin=Slot==Greaves;
						const double Height=(P.Z-(Shin ? 14. : 108.))/(Shin ? 39. : 40.);
						const double Border=FMath::Min(Height,1.-Height);
						const double Rim=1.-FMath::SmoothStep(.01,.115,FMath::Abs(Border-.082));
						const double Recess=FMath::SmoothStep(0.,.31,Border);
						const double Ridge=Shin ? FMath::SmoothStep(6.,10.,P.Y) :
							1.-FMath::SmoothStep(1.,9.,FMath::Abs(P.X));
						const double Tone=.34+.24*Recess+.29*Rim+.12*Ridge+.13*FMath::PerlinNoise3D(P*.28);
						const double Patina=FMath::Clamp(Tone,.24,1.);
						C=FColor(uint8(C.R*Patina),uint8(C.G*Patina),uint8(C.B*Patina),C.A);
					}
					else if(Slot==Hide)
					{
						const double Bind=FMath::Abs(P.X);
						const double Raised=1.-FMath::SmoothStep(.3,3.7,FMath::Abs(Bind-6.));
						const double Burnish=.73+.18*Raised+.22*FMath::PerlinNoise3D(P*.18);
						const double Tone=FMath::Clamp(Burnish,.51,1.);
						C=FColor(uint8(C.R*Tone),uint8(C.G*Tone),uint8(C.B*Tone),C.A);
					}
					else if(Mage && Slot==Sleeve)
					{
						// The open collar shows ivory. Continue indigo onto
						// each sleeve head under the mantle during a swing.
						const double Cover=FMath::SmoothStep(110.,119.,P.Z)*
							FMath::SmoothStep(8.,18.,FMath::Abs(P.X));
						C=FColor(uint8(C.R*(1.-.86*Cover)),uint8(C.G*(1.-.76*Cover)),
							uint8(C.B*(1.-.52*Cover)),C.A);
					}
					else if(Slot==Tabard)
					{
						// Deepen the woven side panels, with a dirtied border
						// over the last two rows of the skinned hem.
						const double Angle=FMath::Atan2(P.X,P.Y-2.7);
						const double Pleat=Mage ? .76+.21*FMath::Cos(10.*Angle+.014*(P.Z-57.)) :
							.86+.115*FMath::Cos(12.*Angle+.022*(P.Z-62.));
						const double Soil=Mage ? 1.-FMath::SmoothStep(14.,28.,P.Z) : 1.-FMath::SmoothStep(62.5,71.,P.Z);
						const double Depth=FMath::Abs(Angle)>.54 ? Pleat*(Mage ? .86 : .68) : Pleat;
						C=FColor(uint8(C.R*Depth*(1.-.17*Soil)),uint8(C.G*Depth*(1.-.34*Soil)),
							uint8(C.B*Depth*(1.-.53*Soil)),C.A);
					}
					else if(P.Z<=120. && FMath::Abs(P.X)>36.)
					{
						C=FColor(uint8(C.R*36/255),uint8(C.G*40/255),uint8(C.B*47/255),C.A);
					}
				}
			}
			if(!Paint.IsEmpty()) Costume->SetVertexColorOverride(LODIndex,Paint);
		}
	}

	void FitGauntlets(USkeletalMeshComponent* Walker)
	{
		for(double S : {-1.,1.})
		{
			FJoinery Shell,Empty;
			const FVector Wrist(48.825*S,20.683,109.85);
			const FVector Along=FVector(.43*S,.75,-.51).GetSafeNormal();
			const FVector Out=FVector(.77*S,0.,.64).GetSafeNormal();
			const FVector Across=FVector::CrossProduct(Out,Along).GetSafeNormal();
			// Three overlapping plates cover the back of the hand only.
			// Leave the palm and flexing fingertips clear of the sword.
			for(int32 K=0;K<3;++K)
				Shell.Sheet(3,12,{.09,.27},FColor::White,[&](double U,double V)
				{
					const double A=(V-.5)*3.;
					const double R=4.3+K*.25+.25*U;
					return Wrist+Along*(-2.8+K*3.1+3.7*U)+Across*(R*FMath::Sin(A))+
						Out*((3.18-.39*K+.13*U)*FMath::Cos(A)+.19*FMath::Cos(4.*A));
				});
			Wear(Walker,S>0. ? TEXT("hand_l") : TEXT("hand_r"),Shell,Steel,Empty,Steel);
		}
	}

	void FitArmour(USkeletalMeshComponent* Walker, bool Watch)
	{
		// Overlapping rerebrace lames taper from the upper pauldron to
		// the elbow. Slightly different widths distinguish the two guards.
		for (double S : {-1.,1.})
		{
			FJoinery Plates, Hems;
			const FVector Down = FVector(.66*S,0.,-.75).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(FVector::RightVector,Down);
			const bool Road=Walker->GetOwner()->IsA<ADBCaravan>();
			auto Radial=[&](double U)
			{
				return Across*FMath::Cos(2.*PI*U)+FVector::RightVector*FMath::Sin(2.*PI*U);
			};
			if (Road)
			{
				// The forward flange protects the unarmed side. Keep the
				// sword side lower so the lames follow the arm swing.
				auto Bell=[&](double U,double V)
				{
					const double A=2.*PI*U;
					const double Outside=FMath::Max(0.,-S*FMath::Cos(A));
					const double Flange=(S>0. ? 2.35 : .78)*Outside*FMath::Square(1.-V);
					const double R=(Watch ? 13.75 : 12.6)-7.2*FMath::Pow(1.-V,3.)
						+.74*FMath::Sin(PI*V)+.55*FMath::Cos(8.*A)*V+Flange;
					const double Apron=1.2*FMath::Cos(2.*A)+1.88*Outside*Outside;
					return FVector(18.8*S,2.,141.8)+Down*(-12.-Flange+20.*V+V*Apron)+Radial(U)*R;
				};
				Plates.Sheet(32,10,{1.35,.43},FColor::White,Bell);
				Hems.Sheet(32,3,{1.28,.03},FColor::White,[&](double U,double V)
				{
					return Bell(U,.94+.06*V)+Radial(U)*(.18+.23*FMath::Sin(PI*V));
				});
				for(double Shift : {-.188,-.094,0.,.094,.188})
				{
					const double U=(S>0. ? .5 : 0.)+Shift;
					Hems.Rivet(Bell(U,.81),Radial(U),.85);
				}
			}
			for (int32 K = 0; K < 3; ++K)
			{
				const double Width = (Watch ? 12.9 : 11.9) - 1.05*K;
				auto Lame = [&](double U,double V)
				{
					const double A = 2.*PI*U;
					const double Radius = Width*(.86+.14*V)+.77*FMath::Sin(PI*V);
					const double Shoulder=Road ? FMath::Max(0.,-S*FMath::Cos(A)) : 0.;
					const double Tip=Shoulder*Shoulder*(2.1-.38*K+.65*FMath::Sin(A));
					return FVector(18.8*S,2.,141.8)+Down*(6.+K*4.95+6.8*V+1.3*FMath::Cos(2.*A)+Tip)
						+Radial(U)*(Radius+.32*Shoulder*FMath::Cos(8.*A));
				};
				Plates.Sheet(24,6,{1.12,.16},FColor::White,Lame);
				Hems.Sheet(24,2,{1.,.02},FColor::White,[&](double U,double V)
				{
					return Lame(U,.9+.1*V)+Down*.21;
				});
				if(Road)
					for(double Shift : {-.156,.156})
					{
						const double U=(S>0. ? .5 : 0.)+Shift;
						Hems.Rivet(Lame(U,.66),Radial(U),.73);
					}
			}
			Wear(Walker,S>0. ? TEXT("upperarm_l") : TEXT("upperarm_r"),
				Plates,Steel,Hems,Watch ? TEXT("Trial/Wardrobe/M_Dawn_steel2") : Brass);
		}
	}

	void FitSwordCarry(USkeletalMeshComponent* Driver,UDBAnimInstance* Animation,bool Watch)
	{
		// The bare-hand stroll projects an equipped sword almost level.
		// Leave space at the hip, bend the elbow and relax the wrist into
		// a low carry. The attachment stays in the authored palm socket.
		auto& Joints=Animation->Resident.Layer.Joints;
		Joints[2].Index=Driver->GetBoneIndex(TEXT("upperarm_r"));
		Joints[2].Turn=FQuat(FVector::RightVector,Watch ? .067 : .124);
		Joints[3].Index=Driver->GetBoneIndex(TEXT("lowerarm_r"));
		Joints[3].Turn=FQuat(FVector::ForwardVector,Watch ? .064 : .17);
		Joints[4].Index=Driver->GetBoneIndex(TEXT("hand_r"));
		Joints[4].Turn=FQuat(FVector::ForwardVector,Watch ? -.48 : -.605);
	}

	void DyeUniform(USkeletalMeshComponent* Costume,FName Part,const FLinearColor& Colour)
	{
		const int32 Slot=Costume->GetMaterialIndex(Part);
		if(Slot==INDEX_NONE) return;
		if(auto* Material=Costume->CreateDynamicMaterialInstance(Slot))
			Material->SetVectorParameterValue(TEXT("Dye"),Colour);
	}

	void FitDroverHat(USkeletalMeshComponent* Walker)
	{
		// FarmerMaster's straw brim is six separate rings with daylight
		// beneath the crown. Fit the underside down around the temples and
		// roll the felt over the wavy reed edge, preserving the eye line.
		FJoinery Felt, Hide;
		const FVector2D Profile[] = {
			{9.,169.9},{13.6,169.7},{18.,170.3},{21.9,172.2},
			{22.6,174.6},{21.9,177.3},{19.4,178.45},{15.2,179.2},
			{14.9,181.5},{13.3,184.8},{10.7,186.6},{5.6,186.1},{.1,185.9}
		};
		auto Hat = [&](double U,double T)
		{
			const int32 K=FMath::Min(int32(T),int32(UE_ARRAY_COUNT(Profile))-2);
			const FVector2D P=FMath::Lerp(Profile[K],Profile[K+1],T-K);
			const double A=(.5-U)*2.*PI;
			const double Edge=FMath::SmoothStep(13.7,19.,P.X);
			const double Crush=FMath::SmoothStep(180.,187.,P.Y);
			const double Wrinkle=FMath::Sin(5.*A+.34*T)+.4*FMath::Sin(8.*A-T);
			const double R=P.X*(1.+.019*Wrinkle);
			return FVector(R*FMath::Sin(A)-1.4*Crush,
				2.5+R*FMath::Cos(A)*(1.04+.035*Crush),
				P.Y+2.1*Edge*FMath::Sin(2.*A)+.33*Edge*Wrinkle+.56*Crush*FMath::Cos(A)*FMath::Min(1.,P.X/5.));
		};
		Felt.Sheet(40,12,{1.55,.71},FColor(83,55,31),[&](double U,double V)
		{
			return Hat(U,12.*V);
		});
		// A scuffed leather sweatband and the narrower turned edge.
		for(double Start : {3.77,7.})
			Hide.Sheet(40,3,{1.4,.09},FColor(41,21,12),[&](double U,double V)
			{
				const FVector P=Hat(U,Start+(Start<4. ? .52 : 1.2)*V);
				const FVector Out=FVector(P.X,P.Y-2.5,0.).GetSafeNormal();
				return P+Out*(.26+.19*FMath::Sin(PI*V));
			});
		Wear(Walker,TEXT("head"),Felt,Canvas,Hide,Saddle);
	}

	void FinishMageClothes(USkeletalMeshComponent* Costume)
	{
		// MerchantMaster has the uncovered hair, plait, belt vials and
		// chain. Preserve the complexion map and both irises underneath.
		auto Paint=[&](FName Part,FLinearColor Colour,float Roughness,float Metallic)
		{
			const int32 Slot=Costume->GetMaterialIndex(Part);
			if (Slot==INDEX_NONE) return;
			if (auto* Surface=Costume->CreateDynamicMaterialInstance(Slot))
			{
				Surface->SetVectorParameterValue(TEXT("BaseColorFactor"),Colour);
				Surface->SetScalarParameterValue(TEXT("RoughnessFactor"),Roughness);
				Surface->SetScalarParameterValue(TEXT("MetallicFactor"),Metallic);
			}
		};
		Paint(TEXT("brows"),FLinearColor(.042f,.064f,.148f),.53f,0.f);
		Paint(TEXT("eyes"),FLinearColor(.88f,.966f,1.f),.235f,0.f);
		Paint(TEXT("plate"),FLinearColor(.115f,.254f,.421f),.24f,.19f);
		DyeUniform(Costume,TEXT("shirt"),FLinearColor(.73f,.624f,.49f));
		DyeUniform(Costume,TEXT("skirt"),FLinearColor(.216f,.242f,.338f));
		// The bodice and pouch share a hide map. Dye them together and
		// preserve the contrasting natural leather of the belt.
		DyeUniform(Costume,TEXT("jerkin"),FLinearColor(.225f,.398f,.993f));
	}

	void FitMageHair(USkeletalMeshComponent* Walker)
	{
		// In the walker's bind frame the centre of the eyes is at 165 cm.
		// Fit the silver moon at the temple and frame the face with locks
		// swept away from the irises. Both batches follow the head.
		FJoinery Hair, Silver;
		for (double S : {-1.,1.})
		{
			// Break the smooth scalp silhouette with broad locks falling
			// behind the temple braids. Curl the ends over the collar.
			for(int32 K=0;K<4;++K)
			{
				const FColor Shade(uint8(9+K),uint8(14+2*K),uint8(31+4*K));
				Hair.Sheet(6,12,{.16,.42},Shade,[&](double U,double V)
				{
					const double Arc=2.*PI*U;
					const double Flow=PI*V;
					const double Wave=FMath::Sin(Flow);
					const double Curl=FMath::SmoothStep(.77,1.,V);
					const double W=(.12+Wave)*(1.-.48*Curl);
					const double Sweep=.7*FMath::Sin(8.*V+K+.6*S);
					const double X=6.1+5.9*V+3.65*Wave+.86*Curl+.79*Sweep;
					return FVector(S*(X+1.18*W*FMath::Cos(Arc)),
						7.4-3.3*K-3.7*V+Sweep-2.65*Curl-2.67*S*W*FMath::Sin(Arc),
						176.4-.47*K-(18.1-.89*K+.54*S)*V-.58*Sweep);
				});
			}
			for (int32 K=0;K<3;++K)
			{
				Hair.Sheet(6,7,{.13,.41},FColor(uint8(10+2*K),uint8(15+2*K),uint8(33+4*K)),[&](double U,double V)
				{
					const double A=2.*PI*U;
					const double W=(.17+.83*FMath::Sin(PI*FMath::Pow(V,.74)))*(1.-.72*V*V);
					const double X=(1.5+2.5*K+3.6*V-.8*FMath::Sin(PI*V))*S-1.7+2.1*V;
					return FVector(X+2.3*W*FMath::Cos(A),
						11.7+5.28*FMath::Sin(2.12*V)-.052*X*X-.93*W*FMath::Sin(A),
						176.3-1.35*K-(8.5+1.24*K)*V+.45*S);
				});
			}
			for (int32 Strand=0;Strand<3;++Strand)
			{
				const FColor Tint(uint8(9+Strand*3),uint8(14+Strand*3),uint8(33+Strand*5));
				Hair.Sheet(5,21,{.17,.69},Tint,[&](double U,double V)
				{
					const double A=2.*PI*U;
					const double B=21.*V+2.*PI*Strand/3.;
					const double R=1.16-.58*V;
					const double Lift=FMath::SmoothStep(.28,.95,V);
					return FVector(S*(9.1+2.65*V+.86*FMath::Sin(V*4.))
						+R*(FMath::Cos(B)+FMath::Cos(A)),
						9.9+5.4*Lift+.81*R*(FMath::Sin(B)-FMath::Sin(A)),163.8-(19.6+S)*V);
				});
			}
			Silver.Sheet(10,2,{.15,.04},FColor::White,[&](double U,double V)
			{
				const double A=2.*PI*U;
				return FVector(11.2*S+1.55*FMath::Cos(A),15.1-1.55*FMath::Sin(A),145.3-S-1.28*V);
			});
		}
		// A tapered half-moon, open to the side and canted into the hair.
		Silver.Sheet(6,22,{.11,.36},FColor::White,[](double U,double V)
		{
			const double A=2.*PI*U,B=1.01+4.28*V;
			const double R=.076+.79*FMath::Sin(PI*V);
			const double X=(2.59+R*FMath::Cos(A))*FMath::Cos(B);
			return FVector(8.03+.82*X,12.84-.64*X-.62*FMath::Sin(B)+R*FMath::Sin(A),
				170.+(2.59+R*FMath::Cos(A))*FMath::Sin(B));
		});
		Wear(Walker,TEXT("head"),Hair,Canvas,Silver,TEXT("Trial/Wardrobe/M_Dawn_steel2"));
	}

	void FitMageMantle(USkeletalMeshComponent* Walker)
	{
		FJoinery Cape, Cord;
		// Split the blue mantle over the ivory chemise. Dip each wing
		// towards the elbow, with a turned-up violet collar at the nape.
		auto Collar=[](double U,double V)
		{
			const double Fall=1.-V;
			const double Slit=.265+.25*Fall*Fall;
			const double A=Slit+(2.*PI-2.*Slit)*(1.-U);
			const double S=FMath::Sin(A),C=FMath::Cos(A);
			const double Fold=(.6+.73*Fall)*(FMath::Sin(9.*A+V*4.)+.42*FMath::Sin(16.*A-V));
			const double Wing=FMath::Pow(FMath::Abs(S),5.);
			const double Roll=FMath::SmoothStep(.74,1.,V);
			// MerchantMaster's shoulders spread under the taller walk rig.
			// Cut the cloth across the sleeve heads first, then let it
			// fall nearly vertically instead of cutting through the shirt.
			const double Shoulder=(8.9*FMath::Sin(PI*FMath::Pow(Fall,.81))+4.6*Fall)*S*S;
			return FVector((12.6+18.6*Fall+1.9*Roll+Fold+Shoulder)*S,
				.4+(13.4+7.6*Fall+1.25*Roll+Fold+2.*FMath::Sin(PI*Fall))*C,
				151.6-3.7*C+Roll*(4.8-2.35*FMath::Max(C,0.))-Fall*(15.2+9.6*Wing+5.5*C*C)+.8*Fold);
		};
		Cape.Sheet(64,16,{1.9,.48},FColor(16,22,46),Collar);
		for(int32 I=0;I<Cape.Colours.Num();++I)
		{
			const FVector& P=Cape.Vertices[I];
			const double Fade=.77+.26*FMath::SmoothStep(125.,146.,P.Z)
				+.16*FMath::PerlinNoise3D(P*.156)+.11*Cape.Normals[I].Z;
			Cape.Colours[I]=FColor(uint8(16.*Fade),uint8(23.*Fade),uint8(48.*Fade));
		}
		auto Edge=[&](double U,double V,double Width)
		{
			const FVector P=Collar(U,V);
			return P+FVector(P.X,P.Y,0.).GetSafeNormal()*Width;
		};
		Cape.Sheet(64,4,{1.9,.15},FColor(35,20,44),[&](double U,double V)
		{
			return Edge(U,.78+.22*V,.16+.72*FMath::Sin(PI*V));
		});
		// Return the lining inside the standing collar. The folded edge
		// remains visible when the wearer glances over either shoulder.
		Cape.Sheet(64,3,{1.9,.08},FColor(26,15,33),[&](double U,double V)
		{
			return Edge(U,1.-.17*V,.16-2.2*V)+FVector(0.,0.,.5*FMath::Sin(PI*V));
		});
		for (double Height : {0.,.964})
			Cord.Sheet(64,1,{1.8,.03},FColor::White,[&](double U,double V)
			{
				return Edge(U,Height+.036*V,Height>0. ? .72 : .45);
			});
		for (double Start : {0.,.992})
			Cord.Sheet(1,15,{.02,.48},FColor::White,[&](double U,double V)
			{
				return Edge(Start+.008*U,V,.46);
			});
		// Interlaced braid along the lower edge, then the chain hanging
		// between the actual (slightly asymmetric) clasp positions.
		for(double Sign : {-1.,1.})
			Cord.Sheet(84,1,{1.8,.02},FColor::White,[&](double U,double V)
			{
				const double Motif=.5-.5*Sign*FMath::Cos(28.*PI*U);
				return Edge(U,.091+.097*Motif+.018*V,.5+.07*Sign);
			});
		// Paired linked lozenges from the mage's blue shoulder mantle.
		// Follow each changing meridian so the motif sits over the arm.
		for(double Side : {-1.,1.})
			for(double Start : {.116,.344})
				for(double Sign : {-1.,1.})
					Cord.Sheet(1,10,{.025,.26},FColor::White,[&](double U,double V)
					{
						const double Height=Start+.314*V;
						const double Slit=.265+.25*FMath::Square(1.-Height);
						const double Meridian=.5+Side*.5*PI/(2.*PI-2.*Slit);
						const double Spread=.027*(1.-FMath::Abs(2.*V-1.));
						return Edge(Meridian+Sign*Spread+.007*(U-.5),Height,.68);
					});
		auto Pin=[&](double U)
		{
			return Edge(U,.51,.69);
		};
		const FVector Left=Pin(0.),Right=Pin(1.);
		Cord.Sheet(6,18,{.075,.41},FColor::White,[&](double U,double V)
		{
			const double A=U*2.*PI;
			const double Arc=4.*V*(1.-V);
			return FMath::Lerp(Left,Right,V)+FVector(0.,3.45*Arc+.38*FMath::Cos(A),
				-2.52*Arc+.38*FMath::Sin(A));
		});
		for (double Start : {0.,1.})
		{
			const FVector P=Pin(Start);
			Cord.Sheet(4,5,{.16,.08},FColor::White,[&](double U,double V)
			{
				const double R=2.05*FMath::Cos(1.56*V);
				return P+FVector(R*FMath::Cos(2.*PI*U),1.26*V,R*FMath::Sin(2.*PI*U));
			});
		}
		Wear(Walker,TEXT("spine_03"),Cape,Canvas,Cord,Brass);
	}

	void CrownStaff(UStaticMeshComponent* Staff)
	{
		// A six-sided crystal held above the wood by three curled tines.
		// Keep the setting opaque against the pale core at moonlight.
		FJoinery Crystal, Setting;
		for (int32 I = 0; I < 6; ++I)
		{
			for (int32 Tier : {0,1})
				Crystal.Sheet(1,1,{1.,1.},FColor::White,[&](double U,double V)
				{
					const double A = (I+U)*PI/3.;
					const double W = Tier+V;
					const double R = .08+4.15*(1.-FMath::Abs(W-1.));
					return FVector(R*FMath::Cos(A),R*FMath::Sin(A),34.+W*9.);
				});
			if (I%2) continue;
			Setting.Sheet(6,14,{.08,.4},FColor::White,[&](double U,double V)
			{
				const double A = I*PI/3.+1.2*V;
				const double R = 1.5+3.6*V+2.1*FMath::Sin(PI*V);
				const double Tip = 1.32-.98*V;
				return FVector(R*FMath::Cos(A)+Tip*FMath::Cos(2.*PI*U),
					R*FMath::Sin(A)+Tip*FMath::Sin(2.*PI*U),31.+18.*V);
			});
		}
		auto* Jewel = NewObject<UProceduralMeshComponent>(Staff->GetOwner());
		Jewel->SetupAttachment(Staff);
		Decor(Jewel);
		Crystal.Finish(Jewel,0,TEXT("Trial/Wardrobe/M_Star"));
		Setting.Finish(Jewel,1,Brass);
		Jewel->RegisterComponent();
	}
}

ADBCaravan::ADBCaravan()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Axle"));
	CameraOccluder = CreateDefaultSubobject<UBoxComponent>(TEXT("CartCamera"));
	CameraOccluder->SetupAttachment(RootComponent);
	CameraOccluder->InitBoxExtent(FVector(100.,65.,74.));
	CameraOccluder->SetRelativeLocation(FVector(0.,0.,121.));
	CameraOccluder->SetCanEverAffectNavigation(false);
	CameraOccluder->SetGenerateOverlapEvents(false);
	CameraOccluder->SetCollisionResponseToAllChannels(ECR_Ignore);
	CameraOccluder->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
	CameraOccluder->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void ADBCaravan::BuildWain()
{
	using namespace CaravanArt;
	auto MakePart = [this](FVector Centre)
	{
		auto* Part = NewObject<UProceduralMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetRelativeLocation(Centre);
		Decor(Part);
		return Part;
	};
	FJoinery Wood, Metal, Cloth, Hide;
	const FColor Plank(198,165,137), Grain(178,148,117), Strap(69,40,24);
	// Raised freight bed, pegged side rails, and the two hinged thills.
	for (int32 I = 0; I < 6; ++I)
		Wood.Beam({-106.,-50.+20.*I,72.}, {106.,-50.+20.*I,72.}, 5., 19., I%2 ? Plank : Grain);
	Metal.Beam({0.,-88.,52.}, {0.,88.,52.}, 10., 10.);
	for (double S : {-1., 1.})
	{
		Wood.Beam({-100.,48.*S,63.}, {104.,48.*S,63.}, 12., 11., Grain);
		for (int32 I = 0; I < 3; ++I)
			Wood.Beam({-106.,62.*S,81.+13.*I}, {106.,62.*S,81.+13.*I}, 12., 4., Plank);
		for (double X : {-97.,0.,97.})
		{
			Wood.Beam({X,66.*S,62.}, {X,66.*S,121.}, 7., 5., Grain);
			Metal.Beam({X,66.*S,110.}, {X,66.*S,116.}, 8., 6.);
		}
		Metal.Beam({74.,40.*S,65.}, {74.,56.*S,65.}, 9., 11.);
	}
	// Grip centres are the local origins. The wooden shafts seat inside
	// iron sockets under the bed, so the hand can rise during a step.
	FJoinery Shaft, Leather, Ferrules;
	Shaft.Beam({-ShaftLength,0.,0.}, {-12.,0.,0.}, 5.3, 5.3, Plank);
	auto Sleeve = [](FJoinery& Part, double From, double To, double Radius, FColor Tint, int32 Wraps)
	{
		Part.Sheet(FMath::Max(1,Wraps*5),14,{.56,.64},Tint,[&](double U, double V)
		{
			const double A = -2.*PI*V;
			const double R = Radius + (Wraps ? .11*FMath::Cos(A+2.*PI*Wraps*U) : 0.);
			return FVector(FMath::Lerp(From,To,U), R*FMath::Cos(A), R*FMath::Sin(A));
		});
	};
	Sleeve(Leather, -13., 10., 2.13, FColor(118,73,41), 12);
	Sleeve(Ferrules, -16., -10., 2.93, FColor::White, 0);
	Sleeve(Ferrules, 8.5, 11., 2.54, FColor::White, 0);
	Ferrules.Beam({10.,0.,0.},{11.25,0.,0.},4.,4.);
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Arm = MakePart({237.,I ? 30. : -30.,92.});
		Shaft.Finish(Arm,0,Oak);
		Leather.Finish(Arm,1,Saddle);
		Ferrules.Finish(Arm,2,Iron);
		Arm->RegisterComponent();
		Drawbars[I] = Arm;
	}
	for (int32 I = 0; I < 3; ++I)
		Wood.Beam({-104.,-62.,81.+13.*I}, {-104.,62.,81.+13.*I}, 4., 12., Plank);

	// Gravity pulls the dyed canvas between five bent ash bows. A turned
	// inner lining keeps the canopy readable from either open end.
	auto Hood = [](double U, double V, double Lift)
	{
		const double A = (1.-V)*PI;
		const double Sag = FMath::Square(FMath::Sin(4.*PI*U));
		const double Fold = 1.6*FMath::Sin(14.*A+1.7*U) + .8*FMath::Sin(23.*A-4.*U);
		const double R = 65.+Lift+Fold-2.3*Sag;
		return FVector(-104.+208.*U, R*FMath::Cos(A),
			111.+(R+23.-4.1*Sag)*FMath::Sin(A));
	};
	Cloth.Sheet(56,56,{3.,3.6},FColor::White,[&](double U,double V){ return Hood(U,V,0.); });
	// Bake rain streaks, dust along the valance, compression below each
	// leather strap, and a sun-bleached crown into the existing cloth pass.
	for (int32 I = 0; I < Cloth.Vertices.Num(); ++I)
	{
		const FVector& P = Cloth.Vertices[I];
		const double Z = P.Z-111.;
		const double Wet = 1.-FMath::SmoothStep(0.,24.+5.*FMath::Sin(.39*P.X),Z);
		const double Drip = FMath::Square(FMath::Sin(.19*P.X+.022*Z+1.1*FMath::Sin(.34*P.X)));
		const double StrapMark = 1.-FMath::SmoothStep(.08,.44,FMath::Abs(FMath::Sin(PI*P.X/52.)));
		const double Fade = .92+.17*FMath::SmoothStep(18.,75.,Z)-.48*Wet-.12*Drip-.29*StrapMark;
		Cloth.Colours[I] = FColor(uint8(97.*Fade),uint8(74.*Fade),uint8(49.*Fade));
	}
	Cloth.Sheet(56,56,{3.,3.6},FColor(49,36,23),[&](double U,double V){ return Hood(U,1.-V,-.65); });
	for (double U : {.014,.25,.5,.75,.986})
	{
		Hide.Sheet(3,48,{.1,3.6},Strap,[&](double T,double V)
		{
			return Hood(U+.026*(T-.5), V, .66+.32*FMath::Sin(T*PI));
		});
		for (double S : {-1.,1.})
		{
			const double X = -104.+208.*U;
			Hide.Beam({X,65.*S,98.}, {X,66.*S,114.}, 5.,2.,Strap);
			Metal.Beam({X-3.3,68.*S,101.}, {X+3.3,68.*S,101.}, 1.7,1.35);
			Metal.Beam({X-3.3,68.*S,107.}, {X+3.3,68.*S,107.}, 1.7,1.35);
			for (double K : {-3.,3.})
				Metal.Beam({X+K,68.*S,101.}, {X+K,68.*S,107.}, 1.3,1.2);
		}
	}
	// Raised seams follow the bowed fabric, including the gathered ends.
	for (double V : {.039,.96})
		Hide.Sheet(56,2,{3.,.07},FColor(43,32,19),[&](double U,double T)
		{
			return Hood(U,V+.012*T,.51);
		});
	// Keep the rain flap tied above the load. Its alternating bindings,
	// uneven roll and woven selvage share the existing canvas and hide.
	auto Roll = [](double U,double V)
	{
		const double A=-2.*PI*U;
		const double Pleat=FMath::Sin(10.*PI*V+1.3*A);
		const double Lashing=FMath::Square(FMath::Sin(2.*PI*(V-.25)));
		const double Radius=6.2+1.2*Lashing+.36*Pleat;
		return FVector(105.+Radius*FMath::Cos(A),85.*(V-.5),
			180.+Radius*FMath::Sin(A)-1.9*Lashing);
	};
	Cloth.Sheet(16,28,{1.,1.8},FColor(87,62,38),Roll);
	for(double End : {0.,1.})
		Cloth.Sheet(16,2,{.57,.17},FColor(54,36,21),[&](double U,double T)
		{
			return FMath::Lerp(Roll(End==0. ? U : 1.-U,End),
				FVector(105.,85.*(End-.5),178.1),.997*T);
		});
	for (double V : {.25,.75})
	{
		Hide.Sheet(16,2,{.9,.12},Strap,[&](double U,double T)
		{
			return Roll(U,V+.063*(T-.5))+FVector(.65*FMath::Cos(-2.*PI*U),0.,.65*FMath::Sin(-2.*PI*U));
		});
		const double Y=85.*(V-.5);
		Hide.Beam({104.,Y,185.},{103.,Y,196.},4.4,2.6,Strap);
	}
	for(double Tail : {.08,.89})
		Cloth.Sheet(56,3,{3.,.13},FColor(24,35,21),[&](double U,double V)
		{
			return Hood(U,Tail+.03*V,.52);
		});
	// Lamp bracket projects clear of the moving wheel and illuminates the
	// merchant's approach without a second shadow pass.
	Wood.Beam({96.,-65.,108.},{96.,-65.,169.},5.,5.,Grain);
	Metal.Beam({96.,-65.,166.},{96.,-103.,166.},3.,3.);
	Metal.Beam({96.,-65.,146.},{96.,-88.,166.},2.6,2.6);
	auto* Wain = MakePart(FVector::ZeroVector);
	Wood.Finish(Wain,0,Oak);
	Metal.Finish(Wain,1,Iron);
	Cloth.Finish(Wain,2,Canvas);
	Hide.Finish(Wain,3,Saddle);
	Wain->RegisterComponent();

	FJoinery Spokes, Rim;
	for (int32 I = 0; I < 12; ++I)
	{
		const double A = PI*I/6.;
		const FVector Ray(FMath::Cos(A),0.,FMath::Sin(A));
		Spokes.Beam(Ray*6., Ray*44., 4.3, 4., Plank);
	}
	Spokes.Band(50.6,42.,4.,Grain);
	Spokes.Band(10.,.1,10.,Plank);
	Rim.Band(WheelRadius,50.3,4.5,FColor::White);
	Rim.Band(7.,.1,11.2,FColor::White);
	for (double S : {-1., 1.})
	{
		auto* Wheel = MakePart({0.,S*WheelTrack,WheelRadius});
		Spokes.Finish(Wheel,0,Oak);
		Rim.Finish(Wheel,1,Iron);
		Wheel->RegisterComponent();
		Wheels.Add(Wheel);
	}
	Prop(Wain,TEXT("Trial/Town/crate/crate/StaticMeshes/crate"),At(-66.,-28.,74.,.9));
	Prop(Wain,TEXT("Trial/Town/barrel/barrel/StaticMeshes/barrel"),At(-56.,28.,74.,.85));
	Prop(Wain,TEXT("Trial/Town/sack/sack/StaticMeshes/sack"),At(30.,18.,74.,1.1,18.));
	Prop(Wain,TEXT("Trial/Town/sack/sack/StaticMeshes/sack"),At(61.,-31.,74.,.87,-13.));
	auto* Cage = Prop(Wain,FString(Trade)+TEXT("TT_WatchLantern"),At(96.,-100.,165.,1.32));
	if (!Cage) return;
	Lantern = Cage;
	GlassSlot = Cage->GetMaterialIndex(TEXT("WF_Trade_Vellum"));
	NightGlass = DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Lantern"));
	auto* Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(Cage);
	Glow->SetRelativeLocation(FVector(0.,0.,-25.));
	Glow->SetLightColor(FLinearColor(1.f,.42f,.12f));
	Glow->SetIntensityUnits(ELightUnits::Lumens);
	Glow->SetAttenuationRadius(336.f);
	Glow->SetSourceRadius(7.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->MaxDrawDistance = 3400.f;
	Glow->RegisterComponent();
	Lamp = Glow;
}

void ADBCaravan::AddCompany()
{
	using namespace CaravanArt;
	auto* Human = DBAssets::Find<USkeletalMesh>(TEXT("Hero/hero"));
	auto* Walk = DBAssets::Find<UAnimSequence>(TEXT("Hero/A_walk"));
	auto* Stroll = DBAssets::Find<UAnimSequence>(TEXT("Hero/A_stroll"));
	auto* Idle = DBAssets::Find<UAnimSequence>(TEXT("Hero/A_idle"));
	if (!Human || !Walk || !Stroll || !Idle)
	{
		UE_LOG(LogTemp, Warning, TEXT("Caravan missing walk driver or locomotion clips"));
		return;
	}
	struct FRole { const TCHAR* Name; float Scale; };
	const FRole Roles[] = {
		// FarmerMaster supplies a brim, beard and split tunic on the same
		// bind measurements as the puller's walk and hand IK. The shorter
		// MerchantMaster skeleton stretched at shoulders and knees.
		{TEXT("FarmerMaster"),1.f},
		{TEXT("GuardMaster"),1.047f},
		{TEXT("WayfarerMaster"),.977f},
		// Same 53-joint female bind as ElderMaster, with plaits,
		// a fitted bodice, necklace and potion belt for the road mage.
		{TEXT("MerchantMaster"),1.015f}
	};
	const auto& Rig = Human->GetRefSkeleton();
	const int32 Spine = Rig.FindBoneIndex(TEXT("spine_03"));
	if (Spine == INDEX_NONE) return;
	// The boots roll from heel to ball. A single ankle sample would bob
	// the whole figure up and down each time the trailing heel rises.
	auto Probe = [&](FName Joint, FVector Offset)
	{
		const int32 Index=Rig.FindBoneIndex(Joint);
		if (Index==INDEX_NONE) return;
		FTransform Rest=Rig.GetRefBonePose()[Index];
		for (int32 P=Rig.GetParentIndex(Index);P!=INDEX_NONE;P=Rig.GetParentIndex(P))
			Rest*=Rig.GetRefBonePose()[P];
		SoleProbes.Add(FSoleProbe{Index,Rest.InverseTransformVector(Offset)});
	};
	for (const FName Foot : {FName(TEXT("foot_l")),FName(TEXT("foot_r"))})
	{
		Probe(Foot,{0.,-2.8,-8.6});
		Probe(Foot,{0.,5.6,-8.9});
	}
	for (const FName Ball : {FName(TEXT("ball_l")),FName(TEXT("ball_r"))})
	{
		Probe(Ball,{0.,1.3,-2.4});
		Probe(Ball,{0.,6.3,-1.8});
	}
	FTransform Bind = Rig.GetRefBonePose()[Spine];
	for (int32 P = Rig.GetParentIndex(Spine); P != INDEX_NONE; P = Rig.GetParentIndex(P))
		Bind *= Rig.GetRefBonePose()[P];
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Roles); ++Index)
	{
		const auto& Outfit = Roles[Index];
		auto* Suit = DBAssets::Find<USkeletalMesh>(FString::Printf(
			TEXT("ArtExpansion/Characters/Artisans/%s/%s/SkeletalMeshes/%s"), Outfit.Name, Outfit.Name, Outfit.Name));
		if (!Suit || Suit->GetRefSkeleton().GetNum() != Rig.GetNum())
		{
			UE_LOG(LogTemp, Warning, TEXT("Caravan missing 53-joint %s"), Outfit.Name);
			continue;
		}
		// Evaluate the existing walks on their native skeleton. Each artisan
		// follows by bone name, without evaluating a second animation graph.
		auto* Driver = NewObject<USkeletalMeshComponent>(this);
		Driver->SetupAttachment(RootComponent);
		Driver->SetSkeletalMeshAsset(Human);
		Decor(Driver);
		Driver->SetVisibility(false);
		Driver->SetCastShadow(false);
		Driver->SetRelativeScale3D(FVector(Outfit.Scale));
		Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Driver->RegisterComponent();
		Driver->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
		auto* Animation = Cast<UDBAnimInstance>(Driver->GetAnimInstance());
		if (!Animation)
		{
			Driver->DestroyComponent();
			continue;
		}
		Animation->ResidentClips.Add(Idle);
		Animation->ResidentClips.Add(Index == 0 || Index == 2 ? Stroll : Walk);
		Animation->Play(Animation->ResidentClips[1].Get(), .1f);
		Animation->CurrentTime = .307f * Index;
		auto& Layer = Animation->Resident.Layer;
		Layer.Active = true;
		Layer.Joints[0].Index = Driver->GetBoneIndex(TEXT("head"));
		Layer.Joints[1].Index = Spine;
		if (Index == 0)
		{
			Porter = Driver;
			Layer.Joints[1].Turn = FQuat(FVector::ForwardVector, -.114);
			const FName Arms[] = { TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l"),
				TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r") };
			for (int32 J = 0; J < 6; ++J)
				Layer.Joints[J+2].Index = Driver->GetBoneIndex(Arms[J]);
			// Warm start from frame zero of A_stroll, solved in mesh space
			// with the same lean, grip offsets and elbow poles as FitDrawbars.
			// The two hands enter that clip at different phases.
			Layer.Joints[2].Turn = FQuat(-.13319,-.04998,-.03157,.98933).GetNormalized();
			Layer.Joints[3].Turn = FQuat(.30537,-.05019,.03504,.95026).GetNormalized();
			Layer.Joints[5].Turn = FQuat(-.20953,.05960,.04944,.97473).GetNormalized();
			Layer.Joints[6].Turn = FQuat(.37554,.01458,-.05898,.92481).GetNormalized();
			Driver->RegisterOnBoneTransformsFinalizedDelegate(
				FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ADBCaravan::FitDrawbars));
		}
		auto* Costume = NewObject<USkeletalMeshComponent>(this);
		Costume->SetupAttachment(Driver);
		Costume->SetSkeletalMeshAsset(Suit);
		Decor(Costume);
		// Use the lighter artisan meshes. The leather cuffs match the
		// base guard and wayfarer UVs and the Close farmer UVs.
		const FString TradeName = FString(Outfit.Name).LeftChop(6);
		for (int32 Slot = 0; Slot < Suit->GetMaterials().Num(); ++Slot)
		{
			const FName Fabric = Suit->GetMaterials()[Slot].MaterialSlotName;
			const bool Skin = Fabric == TEXT("skin");
			const bool Cuffs = Fabric == TEXT("bracers");
			if (!Skin && !Cuffs && Fabric != TEXT("jerkin") && Fabric != TEXT("skirt") && Fabric != TEXT("pack") &&
				Fabric != TEXT("trousers") && Fabric != TEXT("shirt")) continue;
			const FString Folder = Skin ? TEXT("World/ResidentFinishes/") : TEXT("ArtExpansion/Materials/Close/");
			const bool Base = (Index == 0 && Fabric == TEXT("shirt")) || (Cuffs && Index != 0);
			const TCHAR* Prefix = Base ? TEXT("MI_") : TEXT("MI_Close_");
			if (auto* Finish = DBAssets::Find<UMaterialInterface>(
				Folder + Prefix + TradeName + TEXT("_") + Fabric.ToString()))
				Costume->SetMaterial(Slot,Finish);
		}
		if (Index == 0)
		{
			// Wine wool and ochre cloth set the trader apart from the
			// field worker. Hang the purse on the belt opposite the pouch.
			FitDroverHat(Driver);
			DyeUniform(Costume,TEXT("shirt"),FLinearColor(.38f,.097f,.069f));
			DyeUniform(Costume,TEXT("skirt"),FLinearColor(.44f,.275f,.135f));
			const int32 Hip=Rig.FindBoneIndex(TEXT("pelvis"));
			if (Hip!=INDEX_NONE)
			{
				FTransform Rest=Rig.GetRefBonePose()[Hip];
				for (int32 P=Rig.GetParentIndex(Hip);P!=INDEX_NONE;P=Rig.GetParentIndex(P))
					Rest*=Rig.GetRefBonePose()[P];
				Prop(Driver,FString(Trade)+TEXT("TT_CopperPurse"),
					At(13.5,15.5,105.,.7).GetRelativeTransform(Rest),TEXT("pelvis"));
			}
		}
		else if (Index == 1)
		{
			// Blue-grey padded wool beneath the blackened watch plate.
			DyeUniform(Costume,TEXT("shirt"),FLinearColor(.105f,.128f,.145f));
			DyeUniform(Costume,TEXT("skirt"),FLinearColor(.092f,.095f,.096f));
			for(const TCHAR* Part : {TEXT("plate"),TEXT("pauldrons"),TEXT("greaves")})
			{
				const int32 Slot=Costume->GetMaterialIndex(FName(Part));
				if(Slot==INDEX_NONE) continue;
				if(auto* Surface=Costume->CreateDynamicMaterialInstance(Slot))
				{
					Surface->SetVectorParameterValue(TEXT("BaseColorFactor"),FLinearColor(.153f,.162f,.177f));
					Surface->SetScalarParameterValue(TEXT("MetallicFactor"),.68f);
					Surface->SetScalarParameterValue(TEXT("RoughnessFactor"),.49f);
				}
			}
		}
		else if (Index == 2)
		{
			DyeUniform(Costume,TEXT("shirt"),FLinearColor(.133f,.177f,.103f));
			DyeUniform(Costume,TEXT("skirt"),FLinearColor(.12f,.139f,.091f));
		}
		Costume->SetLeaderPoseComponent(Driver);
		Costume->RegisterComponent();
		Company.Add(FWalker{Driver, FVector(233.,0.,0.), 1.f / Outfit.Scale, Index});
		if (Index == 1)
		{
			FitWatchHelm(Driver);
			// Shield rides on the back with the point below the belt.
			Prop(Driver, TEXT("Models/kite_shield"), At(0.,-21.,123.,.74,180.).GetRelativeTransform(Bind),
				TEXT("spine_03"));
		}
		if (Index == 1 || Index == 2)
		{
			if(Index==2) FitRoadSallet(Driver);
			WeatherEscortSuit(Costume,false);
			FitGauntlets(Driver);
			FitSwordCarry(Driver,Animation,Index == 1);
			FitArmour(Driver,Index == 1);
			const FRotator Grip = FRotationMatrix::MakeFromZX(FVector(.3174,.8688,.3799),
				FVector(.7466,.018,-.665)).Rotator();
			Prop(Driver, TEXT("ArtExpansion/Characters/WardSword/WardSword/StaticMeshes/WardSword"),
				FTransform(Grip, FVector(-1.83,6.65,-6.68), FVector(Index == 1 ? .76 : 1.)), TEXT("hand_r"));
		}
		if (Index == 3)
		{
			FinishMageClothes(Costume);
			WeatherEscortSuit(Costume,true);
			FitMageHair(Driver);
			FitMageMantle(Driver);
			const FTransform Staff(FRotator(0.,0.,-17.), FVector(19.,-22.,155.));
			auto* Crook = Prop(Driver, TEXT("ArtExpansion/Characters/Waystaff/Waystaff/StaticMeshes/Waystaff"),
				Staff.GetRelativeTransform(Bind), TEXT("spine_03"));
			if (Crook) CrownStaff(Crook);
			Prop(Driver, FString(Trade)+TEXT("TT_Waybook"), At(-15.,-15.,98.,1.,178.).GetRelativeTransform(Bind),
				TEXT("spine_03"));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Caravan built %d walkers and %d wheels"), Company.Num(), Wheels.Num());
}

// Run on the game thread after the merchant's current pose is available.
// Guide the next blended pose into a two-link pulling stance, then pivot the
// handles to this frame's palms. This keeps contact during idle cross-fades
// and on crests where the cart pitches independently of the merchant.
void ADBCaravan::FitDrawbars()
{
	using namespace CaravanArt;
	auto* Driver = Porter.Get();
	if (!Driver || IsHidden() || !bOnRoad) return;
	auto* Anim = Cast<UDBAnimInstance>(Driver->GetAnimInstance());
	if (!Anim) return;
	const auto& Pose = Driver->GetComponentSpaceTransforms();
	auto& Layer = Anim->Resident.Layer;
	static const bool Test = FParse::Param(FCommandLine::Get(), TEXT("PatrolTest"));
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Shaft = Drawbars[I].Get();
		auto& Upper = Layer.Joints[2+3*I];
		auto& Lower = Layer.Joints[3+3*I];
		const int32 Hand = Layer.Joints[4+3*I].Index;
		if (!Shaft || !Pose.IsValidIndex(Upper.Index) || !Pose.IsValidIndex(Lower.Index) ||
			!Pose.IsValidIndex(Hand)) return;

		const double Side = I ? 1. : -1.;
		const FVector Shoulder = Pose[Upper.Index].GetLocation();
		const FVector Elbow = Pose[Lower.Index].GetLocation();
		// Socket offsets mirror the hero grip in the two hands' local axes.
		const FVector Palm = Pose[Hand].TransformPosition(FVector(-1.83*Side,6.65,-6.68));
		const FVector Target(-30.*Side,4.,92.);
		// Remove the previous correction in reverse order. Preserve the
		// shoulder bob, torso lean and hand curl authored in the walk.
		const FVector Bicep = Upper.Turn.UnrotateVector(Elbow-Shoulder);
		const FVector Forearm = Upper.Turn.UnrotateVector(Lower.Turn.UnrotateVector(Palm-Elbow));
		const double A = Bicep.Size(), B = Forearm.Size();
		if (A < 1. || B < 1.) return;
		const FVector Aim = (Target-Shoulder).GetSafeNormal();
		const double Reach = FMath::Clamp((Target-Shoulder).Size(),FMath::Abs(A-B)+.25,A+B-.25);
		const double Along = (A*A-B*B+Reach*Reach)/(2.*Reach);
		const double Out = FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
		const FVector Pole = FVector::VectorPlaneProject(FVector(-Side*.21,-1.,0.),Aim).GetSafeNormal();
		const FVector Bend = Aim*Along+Pole*Out;
		Upper.Turn = FQuat::FindBetweenNormals(Bicep/A, Bend.GetSafeNormal());
		Lower.Turn = FQuat::FindBetweenNormals(Upper.Turn.RotateVector(Forearm/B),
			(Aim*Reach-Bend).GetSafeNormal());

		const FVector WorldPalm = Driver->GetComponentTransform().TransformPosition(Palm);
		const FVector LocalGrip = GetActorTransform().InverseTransformPosition(WorldPalm);
		const FVector Axis = LocalGrip-DrawPin(Side);
		Shaft->SetRelativeTransform(FTransform(Axis.Rotation(),LocalGrip,FVector(Axis.Size()/ShaftLength,1.,1.)));
		if (Test)
		{
			WorstContact = FMath::Max(WorstContact,FVector::Dist(WorldPalm,Shaft->GetComponentLocation()));
			WorstReach = FMath::Max(WorstReach,FVector::Dist(Palm,Target));
		}
	}
	if (Test && ++GripSamples % 60 == 0)
	{
		UE_LOG(LogTemp,Display,TEXT("Caravan grip frames=%d peak palm-to-handle %.2f cm peak reach deviation %.2f cm"),
			GripSamples,WorstContact,WorstReach);
		WorstContact = WorstReach = 0.;
	}
}

void ADBCaravan::SetActorHiddenInGame(bool bNewHidden)
{
	Super::SetActorHiddenInGame(bNewHidden);
	CameraOccluder->SetCollisionEnabled(bNewHidden ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	for (const auto& Walker : Company)
		if (auto* Driver = Walker.Driver.Get()) Driver->SetComponentTickEnabled(!bNewHidden);
	if (bNewHidden)
	{
		bOnRoad = false;
		if (Lamp.IsValid()) Lamp->SetIntensity(0.f);
	}
}

namespace CaravanArt
{
	bool StationClear(const ADBWorld& Land, const FVector& Centre, const FVector& Forward, const FVector& Offset)
	{
		const FVector Right(-Forward.Y,Forward.X,0.);
		FVector Feet = Centre+Forward*Offset.X+Right*Offset.Y;
		Feet.Z = Land.Elevation(Feet.X,Feet.Y);
		// The trunk grid is independent of the visible building geometry.
		// Check the entire path from the cleared road core to the shoulder.
		const FVector Chest(0.,0.,91.);
		if (Land.TrunkFraction(Centre+Chest,Feet+Chest) < .999 ||
			FVector::DistSquared2D(Feet,Land.MoveOnGround(Feet,Feet,34.f)) > 1.) return false;
		return !Land.GetWorld()->SweepTestByChannel(Centre+Chest,Feet+Chest,FQuat::Identity,
			ECC_Visibility,FCollisionShape::MakeSphere(34.f),FCollisionQueryParams(NAME_None,true));
	}
}

bool ADBCaravan::EscortStation(const ADBWorld& Land, const FVector& Centre, const FVector& Forward,
	int32 Slot, double Curvature, FVector& Offset, bool& bDiverted)
{
	// Keep the front rank staggered, with the right-hand sword ahead of
	// the merchant instead of behind his shoulder in diagonal approaches.
	// Each file retracts toward the lane as the turning radius decreases.
	struct FStation { FVector Open, Bend, Narrow; };
	static const FStation Stations[] = {
		{{387.,-87.,0.},{329.,-55.,0.},{318.,-18.,0.}},
		{{328.,142.,0.},{229.,108.,0.},{184.,87.,0.}},
		{{-206.,-85.,0.},{-181.,-47.,0.},{-166.,0.,0.}}
	};
	check(Slot>=1 && Slot<=3);
	const auto& Place = Stations[Slot-1];
	const double Turn = FMath::SmoothStep(.0012,.0054,FMath::Abs(Curvature));
	const FVector Preferred = FMath::Lerp(Place.Open,Place.Bend,Turn);
	bDiverted = false;
	for (double Fraction : {0.,.4,.72,1.})
	{
		Offset = FMath::Lerp(Preferred,Place.Narrow,Fraction);
		if (CaravanArt::StationClear(Land,Centre,Forward,Offset)) return true;
		bDiverted = true;
	}
	return false;
}

double ADBCaravan::SoleClearance(const ADBWorld& Land, const USkeletalMeshComponent& Driver,
	const FTransform& Placement) const
{
	// Read only the completed pose buffer. Project it at the new position
	// so the current hillside is sampled even while turning. Heightfield
	// interpolation avoids blocking the animation task or tracing the cart.
	const auto& Pose=Driver.GetComponentSpaceTransforms();
	double Gap=100.;
	for (const FSoleProbe& Probe:SoleProbes)
	{
		if (!Pose.IsValidIndex(Probe.Joint)) return 0.;
		const FVector Local=Pose[Probe.Joint].TransformPosition(Probe.Offset);
		const FVector World=Placement.TransformPosition(Local);
		Gap=FMath::Min(Gap,World.Z-double(Land.Elevation(World.X,World.Y)));
	}
	return SoleProbes.IsEmpty() ? 0. : Gap;
}

void ADBCaravan::UpdateConvoy(const ADBWorld& Land, const FVector& Centre, const FRotator& Facing,
	float Clock, float Speed, bool bNight)
{
	using namespace CaravanArt;
	if (IsHidden()) return;
	// Inspect the last completed pose before moving its parent. This keeps
	// the diagnostic honest about animation latency and abrupt foot lifts.
	static const bool CheckBoots=FParse::Param(FCommandLine::Get(),TEXT("PatrolTest"));
	if (CheckBoots && bOnRoad)
	{
		for (const auto& Walker : Company)
		{
			const auto* Driver=Walker.Driver.Get();
			if (!Driver) continue;
			const double Gap=SoleClearance(Land,*Driver,Driver->GetComponentTransform());
			PeakGapBefore=FMath::Max(PeakGapBefore,Gap-Walker.GroundOffset);
			PeakGapAfter=FMath::Max(PeakGapAfter,Gap);
			if (++BootSamples%240==0)
			{
				UE_LOG(LogTemp,Display,TEXT("Caravan boot probes=%d peak air before %.2f cm after %.2f cm"),
					BootSamples,PeakGapBefore,PeakGapAfter);
				PeakGapBefore=PeakGapAfter=0.;
			}
		}
	}
	// The two verges on Lanternwood Trail can differ by nearly 30 cm.
	// Seat the axle on both wheel tracks while the escort stays upright.
	const FVector Side=FRotator(0.,Facing.Yaw,0.).RotateVector(FVector(0.,WheelTrack,0.));
	const double LeftZ=Land.Elevation(Centre.X-Side.X,Centre.Y-Side.Y);
	const double RightZ=Land.Elevation(Centre.X+Side.X,Centre.Y+Side.Y);
	FVector Ground=Centre;
	Ground.Z=(LeftZ+RightZ)*.5;
	FRotator Chassis=Facing;
	Chassis.Roll=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(LeftZ-RightZ,2.*WheelTrack)),-13.,13.);
	SetActorLocationAndRotation(Ground,Chassis);
	if (!bReady)
	{
		BuildWain();
		AddCompany();
		bReady = true;
	}
	const float Dt = bOnRoad ? FMath::Clamp(Clock - PreviousClock, 0.f, .15f) : 0.f;
	const double Advance = bOnRoad ? FVector::Dist(Centre,PreviousCentre) : 0.;
	const bool Continuous = bOnRoad && Advance < 120.;
	const double Curve = Continuous && Advance > .025 ?
		FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(PreviousYaw,Facing.Yaw))/Advance : 0.;
	PreviousYaw = Facing.Yaw;
	if (Advance < 120.) Travel = FMath::Fmod(Travel + Advance, 2.*PI*WheelRadius);
	bOnRoad = true;
	PreviousCentre = Centre;
	PreviousClock = Clock;
	const double Pitch = -FMath::RadiansToDegrees(Travel / WheelRadius);
	for (auto& Weak : Wheels)
		if (auto* Wheel = Weak.Get()) Wheel->SetRelativeRotation(FRotator(Pitch,0.,0.));
	const FRotator Level(0.,Facing.Yaw,0.);
	const auto* Viewer=GetWorld()->GetFirstPlayerController();
	const APawn* Visitor=Viewer ? Viewer->GetPawn() : nullptr;
	const FVector Eye=Visitor ? Visitor->GetActorLocation()+FVector(0.,0.,165.) : FVector::ZeroVector;
	for (int32 I = 0; I < Company.Num(); ++I)
	{
		auto& Walker = Company[I];
		auto* Driver = Walker.Driver.Get();
		if (!Driver) continue;
		if (Walker.Slot && (!Continuous || Advance > .025))
		{
			FVector Wanted;
			bool Diverted = false;
			const bool Clear = EscortStation(Land,Centre,Level.Vector(),Walker.Slot,Curve,Wanted,Diverted);
			if (Continuous && Clear && !Walker.Offset.Equals(Wanted,.25))
			{
				const FVector Next = Walker.Offset+(Wanted-Walker.Offset).GetClampedToMaxSize(Advance*1.20);
				// Ease out of a narrow spot, but withdraw immediately if a
				// wall or stake would intersect the intermediate position.
				if (StationClear(Land,Centre,Level.Vector(),Next)) Wanted = Next;
			}
			Walker.Offset = Wanted;
		}
		FVector Feet = Centre + Level.RotateVector(Walker.Offset);
		Feet.Z = Land.Elevation(Feet.X, Feet.Y);
		const FVector Step = Feet-Walker.LastFeet;
		double WalkRate = Speed;
		if (!Continuous || !Walker.Slot) Walker.LookYaw = Facing.Yaw;
		else if (Dt > .001f && Step.SizeSquared2D() > .01)
		{
			const double Change = FMath::FindDeltaAngleDegrees(Walker.LookYaw,Step.Rotation().Yaw);
			Walker.LookYaw += FMath::Clamp(Change,-164.*Dt,164.*Dt);
			WalkRate = FMath::Clamp(Step.Size2D()/Dt,0.,CartSpeed*1.65);
		}
		Walker.LastFeet = Feet;
		const FRotator Bearing(0.,Walker.LookYaw-90.,0.);
		// Correct only visual height. Keep the path, pace, wheel tracks and
		// grip solve independent of the heel-to-toe transfer on uneven ground.
		if (Continuous)
		{
			const double Gap=SoleClearance(Land,*Driver,FTransform(Bearing,Feet,Driver->GetComponentScale()));
			// Limit uphill lift during the transfer between feet. Otherwise
			// a high trailing toe can lift the next foot clear of the ground.
			// Ignore a discontinuity for placement, but leave it visible
			// in the completed-pose diagnostics.
			const double Target=FMath::Abs(Gap)<22. ?
				FMath::Clamp(-.9-Gap,-9.,WalkRate>12. ? 2. : 9.) : 0.;
			Walker.GroundOffset=FMath::FInterpConstantTo(Walker.GroundOffset,Target,double(Dt),58.);
		}
		else Walker.GroundOffset=0.;
		Feet.Z+=Walker.GroundOffset;
		Driver->SetWorldLocationAndRotation(Feet,Bearing);
		auto* Anim = Cast<UDBAnimInstance>(Driver->GetAnimInstance());
		if (!Anim || Anim->ResidentClips.Num() != 2) continue;
		const bool Moving = WalkRate > 12.;
		auto* Clip = Anim->ResidentClips[Moving ? 1 : 0].Get();
		if (Anim->Playing() != Clip)
		{
			Anim->Play(Clip, .29f);
			Anim->CurrentTime = I*.303f;
		}
		// Guard the flanks in short glances. The merchant acknowledges a
		// nearby visitor while the watch keeps looking along the route.
		// Change the head only, leaving the pulling pose and grip untouched.
		auto& Pose=Anim->Resident;
		const bool Trader=Walker.Slot==0;
		const double Phase=(.62+.093*Walker.Slot)*Clock+2.3*Walker.Slot;
		const double Glance=FMath::Sin(Phase+.33*FMath::Sin(2.14*Phase));
		double Scan=(Walker.Slot==1 ? .36 : .19)*Glance*Glance*Glance;
		// Stroll and walk both dip the head 13 to 17 degrees. Compensate
		// for most of this and for the merchant's additional 6.5° lean.
		double Lift=(Trader ? .283 : .174)+.023*FMath::Sin(1.83*Phase);
		if (Visitor && (Trader || Walker.Slot==1) && FVector::DistSquared2D(Feet,Eye)<FMath::Square(580.))
		{
			const FVector ToEye=Driver->GetComponentTransform().InverseTransformPosition(Eye);
			const double Distance=ToEye.Size2D();
			const double Angle=FMath::Atan2(-ToEye.X,ToEye.Y);
			const double Focus=FMath::SmoothStep(26.,83.,Distance)*(1.-FMath::SmoothStep(322.,550.,Distance))
				*(1.-FMath::SmoothStep(1.35,2.45,FMath::Abs(Angle)));
			const double Interest=Focus*(Trader ? (Moving ? .78 : 1.) : .39);
			const double Elevation=FMath::Atan2(ToEye.Z-165.,FMath::Max(80.,Distance));
			Scan=FMath::Lerp(Scan,FMath::Clamp(Angle,-.94,.94),Interest);
			Lift+=Interest*(.054+FMath::Clamp(Elevation,-.145,.115));
		}
		Pose.Look=Continuous ? FMath::FInterpConstantTo(Pose.Look,float(Scan),Dt,2.1f) : float(Scan);
		Pose.Nod=Continuous ? FMath::FInterpTo(Pose.Nod,float(Lift),Dt,6.f) : float(Lift);
		Pose.Layer.Joints[0].Turn=FQuat(FVector::UpVector,Pose.Look)*FQuat(FVector::ForwardVector,Pose.Nod);
		Anim->Advance(Dt, Moving ? float(WalkRate / StrideSpeed)*Walker.Tempo : .91f, true);
	}
	if (Lantern.IsValid())
	{
		Lantern->SetRelativeRotation(FRotator(-Facing.Pitch + .034*Speed*FMath::Sin(4.7*Clock),0.,-Chassis.Roll));
		if (bNight != bWasLit && GlassSlot != INDEX_NONE && NightGlass)
		{
			Lantern->SetMaterial(GlassSlot,bNight ? NightGlass.Get() : nullptr);
			bWasLit = bNight;
		}
	}
	if (Lamp.IsValid())
		Lamp->SetIntensity(bNight ? 31.f+2.8f*FMath::Sin(8.4f*Clock)+1.1f*FMath::Sin(13.1f*Clock) : 0.f);
}
