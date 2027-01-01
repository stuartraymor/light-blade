#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// One draw section per material. Positions are in metres relative to the site.
	struct FSanctuaryCarving
	{
		TArray<FVector> Vertices,Normals;
		TArray<FVector2D> UV;
		TArray<int32> Faces;
		TArray<FProcMeshTangent> Tangents;

		// Metre-based UVs keep grain consistent across long rails and short cuts.
		void Panel(FVector A,FVector B,FVector C,FVector D)
		{
			const FVector U=(B-A).GetSafeNormal();
			const FVector N=(U^(D-A)).GetSafeNormal();
			const FVector V=N^U;
			const int I=Vertices.Num();
			for(const FVector& P:{A,B,C,D})
			{
				Vertices.Add(P*100.);
				Normals.Add(N);
				Tangents.Add(FProcMeshTangent(U,false));
				UV.Emplace(((P-A)|U)*.32,((P-A)|V)*.32);
			}
			Faces.Append({I,I+2,I+1,I,I+3,I+2});
		}

		void Beam(FVector A,FVector B,double Width,double Depth)
		{
			const FVector Axis=(B-A).GetSafeNormal();
			const FVector Cross=((FMath::Abs(Axis.Z)>.98?FVector::ForwardVector:FVector::UpVector)^Axis).GetSafeNormal();
			const FVector U=Cross*(.5*Width),V=(Axis^Cross)*(.5*Depth);
			const FVector Cuts[]={-U-V,U-V,U+V,V-U};
			for(int K=0;K<4;++K)
			{
				const FVector P=Cuts[K],Q=Cuts[(K+1)%4];
				Panel(A+P,A+Q,B+Q,B+P);
			}
			Panel(A+Cuts[3],A+Cuts[2],A+Cuts[1],A+Cuts[0]);
			Panel(B+Cuts[0],B+Cuts[1],B+Cuts[2],B+Cuts[3]);
		}

		void Taper(FVector A,FVector B,double R0,double R1,int Facets=8)
		{
			const FVector Axis=(B-A).GetSafeNormal();
			if (Axis.IsNearlyZero()) return;
			const FVector U=FVector::CrossProduct(Axis,FMath::Abs(Axis.Z)>.96 ? FVector::ForwardVector:FVector::UpVector).GetSafeNormal();
			const FVector V=FVector::CrossProduct(Axis,U);
			const double Length=(B-A).Size();
			const double Width=PI*(R0+R1)/Facets;
			for (int K=0;K<Facets;++K)
			{
				const double T=2.*PI*K/Facets,Next=2.*PI*(K+1)/Facets;
				const FVector P=U*FMath::Cos(T)+V*FMath::Sin(T);
				const FVector Q=U*FMath::Cos(Next)+V*FMath::Sin(Next);
				const FVector N=((P+Q)*.5+Axis*((R0-R1)/Length)).GetSafeNormal();
				const int I=Vertices.Num();
				for (const auto& Corner:{A+P*R0,B+P*R1,B+Q*R1,A+Q*R0})
				{
					Vertices.Add(Corner*100.);
					Normals.Add(N);
					Tangents.Add(FProcMeshTangent((Q-P).GetSafeNormal(),false));
				}
				UV.Append({FVector2D(K*Width,0),FVector2D(K*Width,Length),
					FVector2D((K+1)*Width,Length),FVector2D((K+1)*Width,0)});
				Faces.Append({I,I+1,I+2,I,I+2,I+3});
			}
		}

		void Finish(ADBWorld& Land,const FVector& Origin,UMaterialInterface* Surface,bool Shadows,bool bLanternFrame=false)
		{
			if (Faces.IsEmpty() || !Surface) return;
			auto* Part=NewObject<UProceduralMeshComponent>(&Land);
			Part->SetupAttachment(Land.GetRootComponent());
			Part->SetRelativeLocation(Origin);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCastShadow(Shadows);
			if(bLanternFrame) Part->SetLightingChannels(false,true,false);
			Part->SetCullDistance(15500);
			Part->CreateMeshSection(0,Vertices,Faces,Normals,UV,TArray<FColor>(),Tangents,false);
			Part->SetMaterial(0,Surface);
			Part->RegisterComponent();
		}
	};
}

void ADBWorld::Sanctuaries()
{
	// Build the checkpoint as joined timbers. Each rail follows the bank, while
	// the guard deck stays horizontal and leaves four metres of headroom.
	for (const FStop& Site:Stops)
	{
		const bool Fort=Site.Label==TEXT("Alder Hollow");
		const bool East=Site.Label==TEXT("East Lantern");
		if (!Fort && !East && Site.Label!=TEXT("Lanternwood Trail")) continue;
		const FRotator Facing(0,Site.Yaw,0);
		auto WorldAt=[&](double X,double Y,double Lift=0.)
		{
			FVector P=Site.Position+Facing.RotateVector(FVector(100*X,100*Y,0));
			P.Z=Elevation(P.X,P.Y)+Lift*100;
			return P;
		};
		FSanctuaryCarving Timber,Iron,Roof;
		const double GateX=Fort?-17.:29.;
		const FVector Origin=WorldAt(GateX,0);
		const FVector Ahead=Facing.Vector(),Side=Facing.RotateVector(FVector::RightVector),Z=FVector::UpVector;
		auto Base=[&](double X,double Y){return (WorldAt(GateX+X,Y)-Origin)*.01;};
		FRandomStream Grain(Fort?266:343);
		auto Stake=[&](FVector Foot,double H,double R)
		{
			const FVector Top=Foot+Z*H;
			Timber.Taper(Foot-Z*.48,Top,R,R*.92,8);
			Timber.Taper(Top,Top+Z*(R*2.3),R*.92,.009,8);
			AddTree(Origin+Foot*100,R*97,(H+2.3*R)*100);
		};
		const bool Trail=Site.Label==TEXT("Lanternwood Trail");
		for (int Sign:{-1,1})
		{
			const FVector Out=Side*Sign;
			const int Count=Fort?51:11;
			if (!Trail)
			{
				for (int K=0;K<Count;++K)
				{
					const double Y=3.2+K*.367, X=FMath::Max(0.,Y-11.)*.47;
					const FVector P=Base(X,Sign*Y);
					const double H=(Fort?3.75:2.26)+Grain.FRandRange(-.18f,.15f);
					Stake(P,H,.202);
					if(K%6==0)
					{
						Iron.Taper(P+Z*(H-.33),P+Z*(H-.21),.203,.203);
						if (K>0)
						{
							const FVector Brace=P-Ahead*.38;
							Timber.Taper(Brace-Ahead*1.18-Z*.24,Brace+Z*(H*.74),.128,.12);
							AddTree(Origin+(Brace-Ahead*1.18)*100,15,38.f);
						}
					}
					if (K>0)
					{
						const FVector Prev=Base(FMath::Max(0.,Y-.367-11.)*.47,Sign*(Y-.367));
						for(double Height:{.57,Fort?3.10:1.88})
						{
							const FVector D=Z*Height-Ahead*.214;
							Timber.Taper(Prev+D-Out*.013,P+D+Out*.013,.105,.105,6);
						}
					}
				}
				const FVector Jamb=Base(0,Sign*2.85);
				Stake(Jamb,Fort?5.66:5.18,.291);
				for(double H:{.45,1.85,2.64})
					Iron.Taper(Jamb+Z*H,Jamb+Z*(H+.145),.312,.312);
				if(!Fort)
				{
					Landmark(TEXT("brazier"),WorldAt(GateX-1.8,Sign*3.56),Site.Yaw,FVector(.92),false);
					StreetLight(WorldAt(GateX-1.8,Sign*3.56,1.25));
					Landmark(TEXT("weapon_rack"),WorldAt(GateX+1.5,Sign*4.6),Site.Yaw+Sign*90,FVector(.86),true);
				}
			}
			if (Fort)
			{
				// Elevated watch hut. Tapered thatch, angled knee braces and crossed rails.
				const FVector Centre=Side*(5.15*Sign)+Ahead*1.83;
				const FVector Deck=Centre+Z*5.72;
				const FVector Eaves=Deck+Z*2.42;
				for (int A:{-1,1}) for (int B:{-1,1})
				{
					const FVector Corner=Ahead*(1.42*A)+Side*(1.42*B);
					const FVector Low=Base(1.83+1.42*A,5.15*Sign+1.42*B);
					Timber.Taper(Low-Z*.52,Eaves+Corner,.153,.109);
					AddTree(Origin+Low*100,15);
					Timber.Taper(Deck+Corner-Z*.96,Deck+Corner-Side*(B*.97),.093,.094);
					Timber.Taper(Eaves+Corner,Eaves+Z*1.65,.087,.076);
					for(double H:{0.,.42,.84,2.38})
						Timber.Taper(Deck+Corner+Z*H,Deck+Corner-Side*(B*1.42)+Z*H,.092,.092);
				}
				for(int K=-7;K<=7;++K)
				{
					const FVector Plank=Deck+Side*(K*.218);
					Timber.Taper(Plank-Ahead*1.72,Plank+Ahead*1.72,.127,.127);
				}
				Roof.Taper(Eaves-Z*.16,Eaves+Z*1.53,2.58,.21,8);
				Timber.Taper(Eaves+Z*1.21,Eaves+Z*2.06,.17,.014);
				const FVector TorchBase=Origin+Deck*100+Z*11;
				Landmark(TEXT("brazier"),TorchBase,Site.Yaw,FVector(.75),false);
				StreetLight(TorchBase+Z*102);
				for (int K=0;K<3;++K)
					Waylamp(WorldAt(GateX-3.7-7.1*K,Sign*(3.65+.55*K)),Site.Yaw-Sign*90);
				for(int K=0;K<8;++K)
				{
					const FVector Spot=WorldAt(GateX-7-K*4,Sign*Grain.FRandRange(8.8f,13.4f),-.28);
					const float Size=Grain.FRandRange(.99f,1.39f);
					Place(K%3?TEXT("oak2"):TEXT("fir1"),TEXT("Cone"),FVector(500,500,1800),
						FTransform(FRotator(0,K*53,0),Spot,FVector(Size)),18000);
					AddTree(Spot,Size*54);
				}
			}
			// Ferns and moss on both verges, clear of all entry spawns.
			for(int K=0;K<36;++K)
			{
				const double X=Fort?GateX-5.-K*.91:-8.+K*1.65;
				const double Y=Sign*Grain.FRandRange(Fort?5.8f:4.15f,7.2f);
				const FVector Foot=WorldAt(X,Y,-.09);
				if(K%7==0) Landmark(TEXT("@rock_moss_set_02"),Foot,Site.Yaw+37*K,FVector(.81),false);
				else Place(TEXT("fern_02"),TEXT("Cone"),FVector(65,65,55),
					FTransform(FRotator(0,K*53,0),Foot,FVector(Grain.FRandRange(.86f,1.65f))),5200);
			}
		}
		if(East)
		{
			// East Lantern. The two guard rooms cantilever from the existing
			// stockade, leaving the braziers in front and weapon stands behind.
			FSanctuaryCarving Oak,Cloth,Trim;
			auto P=[&](double X,double Y,double H){return Ahead*X+Side*Y+Z*H;};
			// Movement uses the existing stake grid. Keep the camera outside
			// the raised gate and galleries without narrowing the walkable lane.
			auto GuardBox=[&](FVector CentreM,FVector ExtentM,bool Cover=false)
			{
				auto* Box=NewObject<UBoxComponent>(this);
				Box->SetupAttachment(GetRootComponent());
				Box->SetWorldLocationAndRotation(Origin+100.*CentreM,Facing);
				Box->InitBoxExtent(100.*ExtentM);
				Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Box->SetCollisionResponseToAllChannels(ECR_Ignore);
				Box->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
				if(Cover) Box->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
				Box->SetGenerateOverlapEvents(false);
				Box->SetCanEverAffectNavigation(false);
				Box->RegisterComponent();
			};
			GuardBox(P(0,0,4.88),FVector(.31,2.86,.79));
			for(int S:{-1,1})
			{
				auto At=[&](double X,double Y,double H){return P(X,S*Y,H);};
				GuardBox(At(0,4.81,1.35),FVector(.38,2.25,1.4));
				GuardBox(At(0,4.17,3.27),FVector(.34,1.61,.63));
				GuardBox(At(0,4.85,6.05),FVector(1.29,1.53,1.51));
				// The leaves fold flat behind the wall. Their hinge barrels
				// stay outside the inner edges of the round jambs.
				for(int K=0;K<11;++K)
				{
					const double Y=2.96+.234*K;
					Oak.Beam(At(.19,Y,.115),At(.19,Y,3.84),.228,.155);
				}
				for(double H:{.46,1.92,3.47})
				{
					Oak.Beam(At(.284,2.87,H),At(.284,5.39,H),.093,.175);
					Iron.Beam(At(.347,2.815,H),At(.347,4.05,H),.043,.10);
					Iron.Taper(At(.211,2.82,H-.134),At(.211,2.82,H+.134),.088,.088);
					for(double Y:{3.04,3.47,3.91})
						Trim.Taper(At(.36,Y,H),At(.39,Y,H),.036,.023,6);
				}
				Oak.Beam(At(.291,2.94,.54),At(.291,5.23,1.83),.084,.127);
				Oak.Beam(At(.291,5.23,2.01),At(.291,2.94,3.38),.084,.127);
				// Hook the hanging light to the gatepost. The two original
				// braziers supply the pools and the glass follows dusk.
				Iron.Beam(At(-.19,2.85,2.83),At(-.85,2.85,2.83),.072,.076);
				Iron.Taper(At(-.21,2.85,2.47),At(-.65,2.85,2.83),.029,.024,6);
				Iron.Taper(At(-.77,2.85,2.71),At(-.77,2.85,2.84),.024,.024,6);
				Landmark(TEXT("@wooden_lantern_01"),Origin+At(-.77,2.85,2.10)*100.,Site.Yaw+S*14.,FVector(1.19),false);

				constexpr double Centre=4.85;
				for(double Y:{3.567,6.136})
				{
					GuardBox(At(0,Y,3.40),FVector(.123,.123,1.34),true);
					Oak.Beam(At(0,Y,2.06),At(0,Y,4.74),.245,.246);
					Oak.Beam(At(-1.26,Y,4.69),At(1.26,Y,4.69),.236,.228);
					for(double D:{-1.,1.})
					{
						Oak.Beam(At(.045*D,Y,2.49),At(1.05*D,Y,4.69),.172,.178);
						Oak.Beam(At(1.035*D,Y,4.65),At(1.035*D,Y,7.39),.176,.194);
						Oak.Beam(At(1.035*D,Y,6.79),At(.43*D,Y,7.38),.129,.116);
						Iron.Beam(At(1.035*D,Y,5.83),At(1.035*D,Y,5.94),.20,.22);
					}
					Oak.Beam(At(-1.33,Y,7.38),At(1.33,Y,7.38),.21,.185);
				}
				for(double D:{-1.,1.})
				{
					Oak.Beam(At(D*.23,3.56,2.83),At(D*.23,6.14,4.64),.132,.145);
					Oak.Beam(At(D*.23,6.14,2.83),At(D*.23,3.56,4.64),.132,.145);
					for(double H:{4.83,5.88,7.4})
						Oak.Beam(At(D*1.035,3.29,H),At(D*1.035,6.41,H),.197,.17);
					// Short upright parapet boards leave the upper watch slots open.
					for(int K=0;K<12;++K)
					{
						const double Y=3.744+.201*K;
						Oak.Beam(At(D*1.035,Y,4.89),At(D*1.035,Y,5.82),.194,.089);
					}
					Oak.Beam(At(D*.49,3.567,5.88),At(D*.49,3.567,7.35),.11,.11);
				}
				for(int K=-5;K<=5;++K)
				{
					const double X=K*.215;
					Oak.Beam(At(X,3.31,4.835),At(X,6.36,4.835),.211,.115);
					Oak.Beam(At(X,6.136,4.90),At(X,6.136,5.82),.111,.205);
				}
				Oak.Beam(At(-1.19,6.136,5.88),At(1.19,6.136,5.88),.182,.16);
				Oak.Beam(At(-1.34,Centre,7.27),At(1.34,Centre,7.27),.14,.18);
				Iron.Taper(At(-.51,Centre,6.7),At(-.51,Centre,7.28),.016,.016,5);
				Landmark(TEXT("@wooden_lantern_01"),Origin+At(-.51,Centre,6.005)*100.,Site.Yaw+S*24.,FVector(1.34),false);

				// Slated hips with overlapping courses and forged ridge caps.
				const FVector Crown=At(0,Centre,7.47);
				const FVector Corners[]={-Ahead-Side,Ahead-Side,Ahead+Side,Side-Ahead};
				auto Hip=[&](int K,double T)
				{
					const FVector D=Corners[K%4];
					return Crown+D*(1.-T)*1.52+Z*T*1.82;
				};
				for(int K=0;K<4;++K)
				{
					Oak.Beam(Hip(K,0.),Hip(K+1,0.),.14,.142);
					Iron.Taper(Hip(K,0.)+Z*.019,Hip(K,1.),.057,.033,6);
					for(int J=0;J<8;++J)
					{
						const double T=J/8.,U=FMath::Min(.998,(J+1)/8.+.004);
						const FVector Lip=Z*.036;
						Roof.Panel(Hip(K,T)+Lip,Hip(K+1,T)+Lip,Hip(K+1,U),Hip(K,U));
						Roof.Panel(Hip(K,T),Hip(K+1,T),Hip(K+1,T)+Lip,Hip(K,T)+Lip);
					}
				}
				Iron.Taper(Crown+Z*1.68,Crown+Z*2.22,.131,.012,8);

				// A narrow swallowtail standard hangs in front of the gallery.
				// The folded edges and brass outline share the same cloth profile.
				Oak.Beam(At(-1.211,Centre-.64,5.78),At(-1.211,Centre+.64,5.78),.09,.083);
				for(double D:{-1.,1.})
					Iron.Beam(At(-1.25,Centre+D*.54,5.78),At(-1.035,Centre+D*.54,5.78),.074,.076);
				auto Fold=[&](double U,double V)
				{
					return At(-1.247-.085*V-.042*V*cos(U*8.6+V*1.8),Centre+S*U*.46,
						5.79-V*(2.45+.32*FMath::Abs(U)));
				};
				for(int K=0;K<12;++K)
				{
					const double U=K/6.-1.,W=(K+1)/6.-1.;
					for(int J=0;J<6;++J)
					{
						const double T=J/6.,V=(J+1)/6.;
						Cloth.Panel(Fold(U,T),Fold(W,T),Fold(W,V),Fold(U,V));
						if(K==0 || K==11)
						{
							const double Edge=K==0?-.91:.91;
							Trim.Taper(Fold(Edge,T)-Ahead*.012,Fold(Edge,V)-Ahead*.012,.016,.016,4);
						}
					}
				}
				for(double D:{-1.,1.})
				{
					const FVector Tip=Fold(D*.58,.46)-Ahead*.025;
					Trim.Taper(Fold(0,.24)-Ahead*.025,Tip,.037,.037,5);
					Trim.Taper(Tip,Fold(0,.68)-Ahead*.025,.037,.037,5);
				}
			}
			// Keep the full 5.12 m lane clear up to the lowest iron tip (4.09 m).
			for(double D:{-1.,1.})
			{
				Oak.Beam(P(D*.34,-3.67,4.68),P(D*.34,3.67,4.68),.27,.335);
				Oak.Beam(P(D*.61,-3.67,5.83),P(D*.61,3.67,5.83),.162,.183);
				for(double S:{-1.,1.})
					Oak.Beam(P(D*.30,S*2.89,4.15),P(D*.30,S*2.18,4.75),.196,.158);
			}
			for(int K=-14;K<=14;++K)
			{
				const double Y=K*.23;
				Oak.Beam(P(-.75,Y,4.886),P(.75,Y,4.886),.225,.113);
				for(double D:{-1.,1.})
					Oak.Beam(P(D*.61,Y,4.91),P(D*.61,Y,5.82),.219,.117);
			}
			Iron.Beam(P(0,-2.76,4.426),P(0,2.76,4.426),.102,.099);
			for(int K=-6;K<=6;++K)
			{
				const FVector Point=P(0,K*.374,4.29);
				Iron.Beam(Point,Point+Z*.58,.10,.102);
				Iron.Taper(Point+Z*.042,Point-Z*.20,.101,.008,5);
			}
			Oak.Finish(*this,Origin,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak_grey")),true);
			Cloth.Finish(*this,Origin,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_canvas_red")),false);
			Trim.Finish(*this,Origin,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Dawn_gold")),false);
		}
		if (Fort)
		{
			for (int K=-4;K<=4;++K)
				Timber.Taper(-Side*3.8+Z*4.42+Ahead*(K*.23),Side*3.8+Z*4.42+Ahead*(K*.23),.145,.145);
			for (int K=-9;K<=9;++K)
			{
				const FVector P=Side*(K*.31)-Ahead*.94+Z*4.4;
				Timber.Taper(P,P+Z, .153,.137);
				Timber.Taper(P+Z,P+Z*1.32,.137,.008);
			}
			for (int Sign:{-1,1})
			{
				Timber.Taper(Side*(Sign*2.86)+Z*3.13,Side*(Sign*1.53)+Z*4.45,.155,.15);
				Timber.Taper(Side*(Sign*3.73)+Z*4.48,Side*(Sign*3.73)+Z*5.85,.16,.15);
			}
		}
		if (!Fort)
		{
			// Forked direction post by the hunting route, offset from the path.
			const FVector SignFoot=Base(-21,-3.5);
			Stake(SignFoot,1.78,.082);
			for (int N=0;N<2;++N)
			{
				const FVector P=SignFoot+Z*(1.05+.35*N)-Ahead*.10;
				const FVector Dir=Side*(N?1:-1);
				for (int J=0;J<2;++J)
				{
					const FVector Q=P+Z*(J*.112);
					Timber.Taper(Q-Dir*.47,Q+Dir*.54,.078,.074,6);
				}
				Timber.Taper(P+Dir*.49+Z*.056,P+Dir*.85+Z*.056,.161,.001,4);
			}
		}
		if(Trail)
		{
			// The old outpost faces the approach, leaving the centre of the
			// cartway completely open. All of this detail is visual only.
			FRandomStream Patina(52981);
			FSanctuaryCarving Cairns,Lichen;
			auto LocalFoot=[&](double X,double Y){return Base(X-GateX,Y);};
			auto Cairn=[&](double X,double Y,int Tiers)
			{
				FVector P=LocalFoot(X,Y)-Z*.08;
				for(int K=0;K<Tiers;++K)
				{
					const double R=(.53-.31*K/Tiers)*Patina.FRandRange(.89f,1.07f);
					const double H=Patina.FRandRange(.164f,.239f);
					const double Twist=Patina.FRandRange(-.23f,.23f);
					const FVector Tilt=Side*Twist*.21+Ahead*Patina.FRandRange(-.04f,.04f);
					const FVector Rim=P+Z*(H*.39)+Tilt;
					const FVector Top=P+Z*H+Tilt;
					Cairns.Taper(P-Z*.01,Rim,R*.72,R,7);
					Cairns.Taper(Rim,Top,R,R*.79,7);
					Cairns.Taper(Top,Top+Z*.036,R*.79,.002,7);
					if(K%2==0)
					{
						const FVector Moss=Rim-Ahead*(R*.79)+Side*(R*Twist);
						Lichen.Taper(Moss-Z*.08,Moss+Z*.047,.041,.105);
						Lichen.Taper(Moss+Z*.047,Moss+Z*.088,.105,.002);
					}
					P=Top+Side*Patina.FRandRange(-.065f,.065f);
				}
				for(int K=0;K<5;++K)
				{
					const FVector Q=LocalFoot(X+Patina.FRandRange(-.68f,.69f),Y+Patina.FRandRange(-.41f,.38f));
					const double Radius=Patina.FRandRange(.11f,.26f);
					Cairns.Taper(Q-Z*.07,Q+Z*.094,Radius*.81,Radius,6);
					Cairns.Taper(Q+Z*.094,Q+Z*(Radius*.87),Radius,.009,6);
				}
			};
			Cairn(5.36,-3.27,7);
			Cairn(13.37,3.52,6);
			Cairn(32.5,-3.9,5);

			// Split and sharpened palings with a short return, black iron
			// collars, sagging lashings and a low crossed stake brace.
			const bool Kit3=HasLanternKit();                 // the full fence, totem and fire basket take their place
			for(int Run=0;Run<(Kit3 ? 0 : 2);++Run)
			{
				const int Length=Run ? 9 : 12;
				FVector Last=FVector::ZeroVector;
				for(int K=0;K<Length;++K)
				{
					const double X=Run ? 11.67+.086*K : 6.59+.325*K;
					const double Y=Run ? 4.63+.331*K : 4.64-.046*K;
					const FVector P=LocalFoot(X,Y);
					const bool End=K==0 || K==Length-1;
					const double H=End ? 2.64 : Patina.FRandRange(1.84f,2.37f);
					const double R=End ? .195 : Patina.FRandRange(.142f,.171f);
					const FVector Tip=P+Z*H+Side*Patina.FRandRange(-.064f,.074f);
					Timber.Taper(P-Z*.27,Tip,R,R*.91,9);
					Roof.Taper(Tip,Tip+Z*(R*2.39)+Ahead*.038,R*.91,.008,9);
					if(End)
					{
						for(double Level:{.52,1.62,2.17})
							Iron.Taper(P+Z*Level,P+Z*(Level+.092),R+.012,R+.012);
						for(int N=0;N<5;++N)
						{
							const FVector Q=P+Z*(1.27+N*.044);
							Roof.Taper(Q,Q+Z*.039,R+.024,R+.021,12);
						}
					}
					if(K)
					{
						const FVector Front=(Run ? -Ahead : -Side)*.17;
						for(double L:{.43,1.57})
							Timber.Taper(Last+Front+Z*L,P+Front+Z*L,.078,.082,7);
						const FVector Slack=Front*1.51;
						auto Knot=[&](int N){return Z*(1.39-.29*sin(PI*N/(Length-1.)));};
						Roof.Taper(Last+Slack+Knot(K-1),P+Slack+Knot(K),.021,.023,6);
					}
					Last=P;
				}
			}
			for(int K=0;K<(Kit3 ? 0 : 4);++K)
			{
				const FVector P=LocalFoot(7.03+K*.59,3.96);
				Timber.Taper(P+Ahead*.3-Z*.08,P-Ahead*.28+Z*.88,.067,.054);
				Timber.Taper(P-Ahead*.3-Z*.08,P+Ahead*.28+Z*.88,.067,.054);
			}
			// Thin roots fan out from the bank and disappear into the gravel.
			for(int K=0;K<17;++K)
			{
				const int S=K%3 ? -1 : 1;
				const double Start=1.57+K*1.84;
				const double Sweep=Patina.FRandRange(-1.32f,1.58f);
				FVector Last=LocalFoot(Start,S*4.59)-Z*.19;
				for(int Segment=1;Segment<=7;++Segment)
				{
					const double T=Segment/7.;
					const FVector P=LocalFoot(Start+T*Sweep+.16*sin(T*12.),S*(4.59-2.83*T))
						+Z*(Segment==7 ? -.13 : .059*sin(T*16.));
					Timber.Taper(Last,P,.173-.021*Segment,.154-.021*Segment,7);
					if(Segment==3 || Segment==5)
						Timber.Taper(P,P+Ahead*.39-Side*S*.73-Z*.094,.071,.008,6);
					Last=P;
				}
			}
			Cairns.Finish(*this,Origin,DBAssets::Material(TEXT("castle_wall")),true);
			Lichen.Finish(*this,Origin,DBAssets::Material(TEXT("moss")),false);
		}
		Timber.Finish(*this,Origin,DBAssets::Material(TEXT("bark_oak")),true);
		Iron.Finish(*this,Origin,DBAssets::Material(TEXT("iron")),false);
		Roof.Finish(*this,Origin,East ? DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_slate")) :
			DBAssets::Material(TEXT("bark_fir")),true);
	}
	for (const auto& Site:Stops)
	{
		const bool Court=Site.Label==TEXT("Blighted Court");
		if (!Court && Site.Label!=TEXT("Whisperfang")) continue;
		FRandomStream Rand(Court?8143:2958);
		const FVector Up=FVector::UpVector;
		auto At=[&](double X,double Y,double Offset=0.)
		{
			FVector P=Site.Position+FVector(X*100,Y*100,0);
			P.Z=Elevation(P.X,P.Y)+Offset*100;
			return P;
		};
		auto Local=[&](double X,double Y){return (At(X,Y)-Site.Position)*.01;};
		FSanctuaryCarving Form,Light;
		auto Shard=[&](FVector P,double H)
		{
			Light.Taper(P-Up*H,P,H*.014,H*.23,5);
			Light.Taper(P,P+Up*H,H*.23,H*.008,5);
		};
		auto Glow=[&](FVector P)
		{
			auto* Pool=NewObject<UPointLightComponent>(this);
			Pool->SetupAttachment(RootComponent);
			Pool->SetRelativeLocation(Site.Position+P*100);
			Pool->SetMobility(EComponentMobility::Movable);
			Pool->SetCastShadows(false);
			Pool->SetIntensityUnits(ELightUnits::Lumens);
			Pool->SetLightColor(Court?FLinearColor(1,.17f,.036f):FLinearColor(.42f,.21f,1));
			Pool->SetIntensity(Court?122.f:88.f);
			Pool->SetAttenuationRadius(515);
			Pool->SetSourceRadius(11);
			Pool->MaxDrawDistance=5500;
			Pool->MaxDistanceFadeRange=1500;
			Pool->RegisterComponent();
		};
		if (Court)
		{
			// Broken cloisters with clustered shafts and pointed lancets. The far
			// portal frames the knight while the side arcades open into the trees.
			auto Spire=[&](FVector P,double Height,double R)
			{
				const FVector Capital=P+Up*Height;
				Form.Taper(P-Up*.62,P+Up*.64,R*1.62,R*1.23);
				Form.Taper(P+Up*.62,Capital,R,R*.87);
				for (int K=0;K<4;++K)
				{
					const FVector Rib=FVector(FMath::Cos(K*PI*.5),FMath::Sin(K*PI*.5),0)*R*.94;
					Form.Taper(P+Rib+Up*.46,Capital+Rib*.87,R*.3,R*.23,6);
				}
				Form.Taper(Capital-Up*.51,Capital,R*.89,R*1.32);
				Form.Taper(Capital,Capital+Up*.19,R*1.36,R*1.36);
				Form.Taper(Capital+Up*.19,Capital+Up*(5.*R+.2),R*1.36,.018);
				AddTree(Site.Position+P*100,R*145);
			};
			auto Lancet=[&](FVector Base,FVector Side,double Half,double Rise,double R)
			{
				for (int Sign:{-1,1})
				{
					FVector Last=Base+Side*(Sign*Half);
					for (int K=1;K<=10;++K)
					{
						const double T=K*.1;
						const FVector Next=Base+Side*(Sign*Half*(1.-T*T))+Up*(Rise*T);
						Form.Taper(Last,Next,R,R);
						Last=Next;
					}
				}
			};
			for (int Sign:{-1,1})
			{
				for (int K=0;K<6;++K)
				{
					const double X=K*7.-1;
					const FVector P=Local(X,Sign*8.8);
					const bool Fallen=(Sign<0?K==2:K==4);
					Spire(P,Fallen?2.4:6.5,.53);
					if (K<5 && !Fallen && !(Sign<0?K==1:K==3))
						Lancet(P+FVector(3.5,0,6.2),FVector::ForwardVector,3.5,4.8,.36);
					if (K%2)
					{
						Landmark(TEXT("brazier"),At(X,Sign*6.1),0,FVector(1.),false);
						Glow(Local(X,Sign*6.1)+Up*1.32);
					}
					if (K!=2) Landmark(TEXT("rampart_10m"),At(X,Sign*16,-2.),0,FVector(.73),true);
					if (Fallen) Landmark(TEXT("@dead_tree_trunk"),At(X,Sign*11,-.4),Sign*30,FVector(1.65),true);
				}
				Landmark(TEXT("tower"),At(43,Sign*12,-.5),0,FVector(Sign>0?1.65:1.28),true);
				Spire(Local(36,Sign*5.4),12.,.96);
				Shard(Local(35,Sign*5.4)+Up*3.6,.74);
			}
			const FVector Gate=Local(36,0)+Up*9.5;
			Lancet(Gate,FVector::RightVector,5.4,7.8,.69);
			Lancet(Gate,FVector::RightVector,4.7,6.7,.18);
			// Brace the rose against both shafts and the central keystone.
			for (int Sign:{-1,1})
			{
				Form.Taper(Gate+FVector(0,Sign*2.95,2.05),Gate+FVector(0,Sign*5.35,2.05),.17,.24);
				Form.Taper(Gate+FVector(0,Sign*2.55,.58),Gate+FVector(0,Sign*5.4,-3.2),.16,.28);
			}
			Form.Taper(Gate+Up*5.,Gate+Up*7.8,.18,.32);
			for(int K=0;K<12;++K)
			{
				const FVector Centre=Gate+Up*2.05;
				const FVector A(0,FMath::Cos(K*PI/6.),FMath::Sin(K*PI/6.));
				const FVector B(0,FMath::Cos((K+1)*PI/6.),FMath::Sin((K+1)*PI/6.));
				Form.Taper(Centre+A*2.95,Centre+B*2.95,.18,.18);
				Form.Taper(Centre,Centre+A*2.95,.082,.082,5);
			}
			Shard(Gate+Up*2.05,.95);
		}
		else
		{
			const bool Grown=HasDeepwood();
			// Sweeping boughs, low buttress roots, and small cold lights among
			// the forks. Preserve the full central aisle for combat and cameras.
			for (int Sign:{-1,1}) for (int K=0;K<7;++K)
			{
				const double X=-6+K*7+Rand.FRandRange(-1.1f,1.1f);
				const double Y=Sign*Rand.FRandRange(8.8f,11.8f);
				const FVector Foot=Local(X,Y);
				const FVector In(0,-Sign,0);
				const FVector Knee=Foot+In*1.1+Up*3.7;
				const FVector Fork=Foot-In*.51+Up*7.6;
				if(Grown) continue; // GrowDeepwood plants real oaks down both sides
				Form.Taper(Foot-Up*.5,Knee,1.42,.86,10);
				Form.Taper(Knee,Fork,.91,.65,10);
				AddTree(At(X,Y),138);
				for(int T=0;T<6;++T)
				{
					const FVector Dir(FMath::Cos(T*PI/3.),FMath::Sin(T*PI/3.),0);
					const FVector Root=Foot+Dir*1.65+Up*.31;
					Form.Taper(Foot+Up*2.45,Root,.58,.36,6);
					Form.Taper(Root,Foot+Dir*3.84-Up*.24,.37,.04,6);
				}
				for (int T=0;T<4;++T)
				{
					const FVector Limb=Fork+In*(T==3?-3.:3.9)+FVector(T*2.-3.,0,Rand.FRandRange(1.3f,3.8f));
					Form.Taper(Fork,Limb,.48,.25);
					for (int Branch:{-1,1})
					{
						const FVector Tip=Limb+In*3.1+FVector(Branch*1.8,0,Branch*1.6);
						Form.Taper(Limb,Tip,.26,.06,6);
						Form.Taper(Tip,Tip+In*1.3+Up*1.6,.067,.008,5);
					}
				}
				if (K%2==1)
				{
					const FVector Rune=Foot+In*2.9+Up*1.9;
					Shard(Rune,.38);
					Glow(Rune);
					Landmark(TEXT("@root_cluster_01"),At(X,Y-2*Sign,-.18),80*Sign,FVector(1.5),false);
				}
			}
			for (int I=0;I<37;++I)
			{
				const double X=Rand.FRandRange(-13,54);
				const double Y=(I%2?1:-1)*Rand.FRandRange(14,28);
				const float S=Rand.FRandRange(.86f,1.55f);
				if(Grown) continue;
				Place(I%3?TEXT("oak1"):TEXT("fir2"),TEXT("Cone"),FVector(500,500,1800),
					FTransform(FRotator(0,I*127,0),At(X,Y,-.33),FVector(S)),14500);
				AddTree(At(X,Y),55*S);
			}
			for (int K=-4;K<=4;++K) if(!Grown || FMath::Abs(K)>1)
				Landmark(TEXT("@dead_tree_trunk_02"),At(42+Rand.FRandRange(-4,4),K*3.6,-.65),K*76,FVector(2.25),true);
		}
		for (int K=0;K<48;++K)
		{
			const double X=Rand.FRandRange(-7,38),Y=(K%2?1:-1)*Rand.FRandRange(6.4f,14.f);
			if (K%4==0) Landmark(TEXT("@rock_moss_set_01"),At(X,Y,-.14),K*57,FVector(.88),false);
			Place(K%3?TEXT("fern_02"):TEXT("shrub_03"),TEXT("Cone"),FVector(60,60,40),
				FTransform(FRotator(0,K*61,0),At(X,Y,-.04),FVector(Rand.FRandRange(.7f,1.61f))),4200);
		}
		Form.Finish(*this,Site.Position,DBAssets::Material(Court?TEXT("castle_wall"):TEXT("bark_oak")),true);
		Light.Finish(*this,Site.Position,DBAssets::Find<UMaterialInterface>(Court?TEXT("Trial/Wardrobe/M_Ember"):TEXT("Trial/Wardrobe/M_Star")),false);
	}
	// The imported lamp carries the glass material. Keep that mesh switchable
	// at dusk and build the ornamental metal in a shared section per local cluster.
	struct FLanternCluster
	{
		FVector Anchor=FVector::ZeroVector;
		FSanctuaryCarving Frame;
	};
	TMap<FIntPoint,FLanternCluster> Groups;
	if (auto* Lantern=Kit.Find(TEXT("lamp_post")))
	{
		TInlineComponentArray<UStaticMeshComponent*> Posts(this);
		for (auto* Item:Posts)
		{
			if (Item->GetStaticMesh()!=Lantern->Get()) continue;
			const FTransform Pose=Item->GetComponentTransform();
			const FVector W=Pose.GetLocation();
			const FIntPoint CellKey(FMath::FloorToInt(W.X/7500.),FMath::FloorToInt(W.Y/7500.));
			auto& Group=Groups.FindOrAdd(CellKey);
			auto& Frame=Group.Frame;
			if (Frame.Vertices.IsEmpty()) Group.Anchor=W;
			auto P=[&](double X,double Y,double H)
			{
				return (Pose.TransformPosition(FVector(X,Y,H)*100.)-Group.Anchor)*.01;
			};
			// The hanging cage is centred on the 85 cm oak bracket's hook.
			const FVector Up=FVector::UpVector;
			const FVector Neck=P(.85,0,2.66);
			// Cover the original square rims (226.5–231.5 and 260.5–265.5 cm).
			// Keep the roof wide until it clears the upper rim's corners.
			const FVector Foot=P(.85,0,2.260);
			Frame.Taper(Neck-Up*.018,Neck+Up*.092,.232,.038,8);
			Frame.Taper(Neck-Up*.061,Neck-Up*.018,.215,.232,8);
			Frame.Taper(Foot-Up*.115,Foot,.028,.200,8);
			Frame.Taper(Foot,Foot+Up*.060,.200,.195,8);
			Frame.Taper(Foot-Up*.195,Foot-Up*.107,.005,.037,7);
			// Wrap the 2 cm square stiles. Run the two diagonal straps on
			// opposite sides of each crossing, anchored inside the iron rims.
			for(int S:{-1,1})
			{
				for (int K:{-1,1})
				{
					Frame.Taper(P(.85+S*.101,K*.101,2.279),P(.85+S*.101,K*.101,2.627),.021,.022,5);
					const double Depth=.1125+K*.0095;
					Frame.Taper(P(.85+S*Depth,K*.100,2.303),P(.85+S*Depth,-K*.100,2.614),.009,.009,4);
					Frame.Taper(P(.85+K*.100,S*Depth,2.303),P(.85-K*.100,S*Depth,2.614),.009,.009,4);
				}
			}
			// Two forged links around the original hanger, from cap to oak beam.
			// Turn both slightly so neither disappears edge-on along the road.
			const FVector Arm=Pose.GetUnitAxis(EAxis::X),Side=Pose.GetUnitAxis(EAxis::Y);
			for (int Link=0;Link<2;++Link)
			{
				const FVector Hook=P(.85,0,2.783+.073*Link);
				const FVector Axis=(Link ? Side*.866-Arm*.5 : Arm*.866+Side*.5);
				FVector Last=Hook+Axis*.039;
				for(int J=1;J<=8;++J)
				{
					const double Angle=J*PI*.25;
					const FVector Next=Hook+Axis*(.039*FMath::Cos(Angle))+Up*(.047*FMath::Sin(Angle));
					const FVector Join=(Next-Last).GetSafeNormal()*.004;
					Frame.Taper(Last-Join,Next+Join,.009,.009,4);
					Last=Next;
				}
			}
			// A curved knee under the timber tenon and a collar at its foot.
			for (double H:{.23,2.14,2.84,3.041}) Frame.Taper(P(0,0,H),P(0,0,H+.052),.128,.128,8);
			Frame.Taper(P(0,0,3.08),P(0,0,3.32),.113,.005,8);
			FVector Last=P(.095,0,2.168);
			for(int J=1;J<=9;++J)
			{
				const double T=J/9.,U=1.-T;
				const FVector Next=P(.095*U*U+.46*U*T+.674*T*T,0,2.168*U*U+5.0*U*T+2.913*T*T);
				Frame.Taper(Last,Next,J==1?.034:.017,J==9?.034:.017,5);
				Last=Next;
			}
		}
	}
	for (auto& Pair:Groups)
		Pair.Value.Frame.Finish(*this,Pair.Value.Anchor,DBAssets::Material(TEXT("iron")),false,true);
}
