#include "World/DBWorld.h"

#include "DBAssets.h"
#include "Settlement/DBHavenSquare.h"
#include "Components/PointLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

void ADBWorld::TownDetail()
{
	// Hearthhaven market. Coordinates follow the six counters in build_square.py.
	{
		const FVector Square(225474,23718,6866);
		struct FBooth { double X,Y,Yaw; FColor Dye; };
		const FBooth Booths[]={
			{-1350,-1700,12,FColor(39,92,95)}, {-660,-1650,5,FColor(149,63,39)},
			{-40,-1520,30,FColor(111,120,63)}, {-1260,1750,160,FColor(68,76,112)},
			{800,-1400,30,FColor(168,106,42)}, {1300,-1300,25,FColor(103,45,66)}};
		const bool Plain=DBHaven::Ready(); // undyed browns, as in the picture
		TArray<FVector> Points,Normals;
		TArray<FColor> Paint;
		TArray<int32> Faces;
		FRandomStream Market(8847);
		for (int32 B=0;B<6;++B)
		{
			const FBooth& Stall=Booths[B];
			const FRotator Facing(0,Stall.Yaw,0);
			auto At=[&](double U,double V,double H)
			{
				return Square+FVector(Stall.X,Stall.Y,0)+Facing.RotateVector(FVector(U,V,H));
			};
			const double Side=B%2?1.:-1.;
			// Short woven runners with a rippled fold and two contrasting hem stripes.
			const double Width=39.+9.*(B%3);
			const double Row[]={97.,45.,41.,36.,34.,27.};
			for (int32 R=0;R<5;++R)
			for (int32 J=0;J<24;++J)
			{
				const int32 I=Points.Num();
				for (int32 K=0;K<4;++K)
				{
					const int32 X=J+(K==1 || K==2), Z=R+(K>=2);
					const double Wave=FMath::Sin(1.13*X+B);
					Points.Add(At(Width*(X/12.-1.)-Side*26.,109.+Wave*(Z?2.:.6),
						Row[Z]+(Z?2.*Wave+.04*FMath::Square(X-12.):0.))-Square);
					Normals.Add(Facing.RotateVector(FVector(-.35*FMath::Cos(1.13*X+B),1,0).GetSafeNormal()));
					Paint.Add(R==1 || R==3 || J==1 || J==22 ? FColor(210,169,97) : Plain ? FColor(112+9*(B%3),84+5*(B%2),56) : Stall.Dye);
				}
				Faces.Append({I,I+2,I+1,I,I+3,I+2});
			}
			Landmark(TEXT("Cube"),At(0,64,215),Stall.Yaw,FVector(2.78,.055,.055),false,TEXT("Trial/Framing/lb_oak"));
			for (int32 J=0;J<3+B%3;++J)
			{
				const FVector Hook=At(Side*(106.-J*25.),64,218);
				for (int32 K=-1;K<=1;++K)
				{
					const FRotator Hang(Market.FRandRange(-9,9),Stall.Yaw+K*72.,180.+K*12.);
					Place(B%2?TEXT("wheat"):TEXT("nettle_plant"),TEXT("Cone"),FVector(20,20,55),
						FTransform(Hang,Hook,FVector(Market.FRandRange(.44,.68))),5100);
				}
			}
			Landmark(B%3==0?TEXT("barrel"):TEXT("@wooden_crate_02"),At(Side*187,55,6),Stall.Yaw+8,FVector(.85),false);
			Landmark(B%2?TEXT("@wicker_basket_01"):TEXT("sack"),At(Side*187,122,6),Stall.Yaw-22,FVector(.83),false);
			if (B==1 || B==3 || B==5)
			{
				Landmark(TEXT("@wooden_lantern_01"),At(-107,87,98),Stall.Yaw,FVector(.73),false);
				StreetLight(At(-106,126,145));
				if (StreetLights.Num()) StreetLights.Last()->SetAttenuationRadius(465.f);
			}
		}
		auto* Runners=NewObject<UProceduralMeshComponent>(this);
		Runners->SetupAttachment(RootComponent);
		Runners->SetRelativeLocation(Square);
		Runners->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Runners->SetCullDistance(6200);
		Runners->CreateMeshSection(0,Points,Faces,Normals,TArray<FVector2D>(),Paint,TArray<FProcMeshTangent>(),false);
		Runners->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
		Runners->RegisterComponent();
	}
	// Hearthhaven forge. Work in centimetres from the smithy's imported pivot.
	// The bench, forge sill and outer posts are all part of one static mesh.
	{
		const FVector Forge(225674,22568,6866);
		const FRotator Turn(0,97,0);
		const FColor Timber(74,33,13),Steel(65,72,84),Soot(20,22,27),Brass(191,111,35),Oxide(97,21,12);
		TArray<FVector> Corners,Normals;
		TArray<FColor> Tones;
		TArray<int32> Faces;
		auto Bar=[&](FVector A,FVector B,double W,double H,FColor Colour)
		{
			const FVector D=(B-A).GetSafeNormal();
			const FVector U=(FMath::Abs(D.Z)>.99 ? FVector::ForwardVector:FVector::CrossProduct(FVector::UpVector,D).GetSafeNormal())*W*.5;
			const FVector V=FVector::CrossProduct(D,U.GetSafeNormal())*H*.5;
			auto Face=[&](FVector P,FVector Q,FVector R,FVector S)
			{
				const int I=Corners.Num();
				const FVector N=FVector::CrossProduct(R-P,Q-P).GetSafeNormal();
				for(const FVector& C:{P,Q,R,S})
				{
					Corners.Add(C);
					Normals.Add(N);
					Tones.Add(Colour);
				}
				Faces.Append({I,I+1,I+2,I,I+2,I+3});
			};
			const FVector Ring[]={U+V,U-V,-U-V,V-U};
			for(int K=0;K<4;++K)
			{
				const FVector J=Ring[K],L=Ring[(K+1)%4];
				Face(A+J,A+L,B+L,B+J);
			}
			Face(A+V-U,A-U-V,A+U-V,A+U+V);
			Face(B+U+V,B+U-V,B-U-V,B+V-U);
		};
		// Stacked billets and a cross-peen hammer on the tool bench.
		for(int J=0;J<3;++J) for(int K=0;K<3-J;++K)
		{
			const double Y=31.+11*K+5.5*J,Z=94.+8*J;
			Bar({373.+K*2,Y,Z},{423.-J*2,Y,Z},10,8,(J+K)%2?Steel:Soot);
		}
		Bar({452,41,93},{512,65,93},5,5,Timber);
		Bar({508,53,97},{498,74,97},13,14,Steel);
		Bar({512,29,94},{568,29,94},12,7,Soot);
		Bar({526,33,101},{563,33,101},9,7,Steel);
		// Horseshoes hanging by their crowns on pegs beside the door.
		Bar({251,9,176},{340,9,176},26,8,Timber);
		for(int J=0;J<3;++J)
		{
			const double X=266.+J*29;
			Bar({X,9,177},{X,33,177},4,4,Brass);
			auto Shoe=[&](int K)
			{
				const double A=-.7+K*.38;
				return FVector(X+11.*cos(A),26.,165.+15.*sin(A));
			};
			for(int K=0;K<12;++K) Bar(Shoe(K),Shoe(K+1),3.4,4.2,Steel);
		}
		// A painted wooden hammer sign under the canopy, hung from the beam.
		for(double X:{392.,465.}) Bar({X,303,235},{X,303,273},3,3,Soot);
		for(int J=0;J<4;++J)
			Bar({374,303,200.+12*J},{483,303,200.+12*J},6,11.7,Oxide);
		for(double H:{194.,242.}) Bar({370,303,H},{487,303,H},9,5,Timber);
		for(double X:{375.,482.}) Bar({X,303,195},{X,303,241},6,10,Timber);
		Bar({416,308,200},{437,308,229},3,6,Brass);
		Bar({423,308,236},{450,308,217},4,12,Brass);
		for(double X:{387.,470.}) Bar({X,308,214},{X,308,222},7,3,Brass);
		// A short grate holds the coals behind the lip of the firebox.
		Bar({687,96,99},{831,96,99},5,5,Soot);
		// Set a low bed of flame behind the grate. TownLighting retires the
		// imported stationary bulb above it when it collects nearby fixtures.
		Fires.Add(FHearth{Forge+Turn.RotateVector(FVector(755,80,87)),.71f});
		for(int J=0;J<10;++J)
			Bar({692.+15*J,96,84},{692.+15*J,96,110},3,4,Soot);
		auto* Tools=NewObject<UProceduralMeshComponent>(this);
		Tools->SetupAttachment(RootComponent);
		Tools->SetRelativeLocationAndRotation(Forge,Turn);
		Tools->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tools->SetCullDistance(4900);
		Tools->CreateMeshSection(0,Corners,Faces,Normals,TArray<FVector2D>(),Tones,TArray<FProcMeshTangent>(),false);
		Tools->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
		Tools->RegisterComponent();
	}
	// The four trading streets face local +X. Reserve the whole central combat lane.
	for (const FStop& Site:Stops)
	{
		const bool River=Site.Label==TEXT("Rivers Bend");
		const bool Ridge=Site.Label==TEXT("Ironridge");
		const bool Bay=Site.Label==TEXT("Baywatch");
		const bool Fen=Site.Label==TEXT("Shadowfen");
		const bool Shrine=Site.Label==TEXT("Mountain Shrine");
		const bool Frost=Site.Label==TEXT("Frostmere");
		if (!River && !Ridge && !Bay && !Fen && !Shrine && !Frost) continue;
		const FRotator Bearing(0,Site.Yaw,0);
		auto At=[&](double X,double Y,double Lift=0.)
		{
			FVector P=Site.Position+Bearing.RotateVector(FVector(100*X,100*Y,0));
			P.Z=Elevation(P.X,P.Y)+100*Lift;
			return P;
		};
		if (Fen)
		{
			// Roots spilling out of the hedges and a pair of ancient, leaning trunks.
			FRandomStream Marsh(7401);
			for (int Side:{-1,1})
			{
				for (double X:{7.8,20.8,32.6})
				{
					const FVector Base=At(X,Side*5.9,-.12);
					Landmark(TEXT("@root_cluster_01"),Base,Site.Yaw+Side*71,FVector(.79),false);
					for (int K=0;K<8;++K)
					{
						const FVector P=At(X+Marsh.FRandRange(-1.6f,1.6f),Side*Marsh.FRandRange(4.75f,6.15f),-.04);
						Place(K==0 ? TEXT("shrub_03"):TEXT("fern_02"),TEXT("Sphere"),FVector(65,65,45),
							FTransform(FRotator(0,Marsh.FRandRange(0,360),0),P,FVector(Marsh.FRandRange(.75f,1.6f))),4800);
					}
				}
				const double X=Side>0 ? 19.8 : 31.7;
				Landmark(TEXT("@dead_tree_trunk"),At(X,Side*5.7,-.34),Site.Yaw+Side*90,FVector(1.31,1.31,1.78),true,FString(),-12);
				Landmark(TEXT("@rock_moss_set_02"),At(X-.85,Side*5.3,-.13),Site.Yaw+57,FVector(.76),false);
			}
			continue;
		}

		// All standards, hems and rope spans for one settlement share a single section.
		TArray<FVector> Points,Normals;
		TArray<FVector2D> UV;
		TArray<FColor> Paint;
		TArray<int32> Indices;
		auto Quad=[&](FVector A,FVector B,FVector C,FVector D,FColor Dye)
		{
			const int32 Start=Points.Num();
			const FVector N=FVector::CrossProduct(C-A,B-A).GetSafeNormal();
			for (const FVector& P:{A,B,C,D})
			{
				Points.Add(P-Site.Position);
				Normals.Add(N);
				Paint.Add(Dye);
			}
			UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
			Indices.Append({Start,Start+1,Start+2,Start,Start+2,Start+3});
		};
		const FVector Along=Bearing.Vector(),Across=Bearing.RotateVector(FVector::RightVector);
		const FVector Up=FVector::UpVector;
		if(Frost)
		{
			// Match Gate(46,5.5,1.35) in DBRegions. Use a single level datum
			// across the sloping street, leaving the tower footprints untouched.
			const FVector Spring=At(46,0,4.85);
			UMaterialInterface* Ashlar=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Town/tower/tower/Materials/lb_stone"));
			double Tile=Ashlar ? 181. : 920.;
			auto StoneFace=[&](FVector A,FVector B,FVector C,FVector D)
			{
				Quad(A,B,C,D,FColor::White);
				// Keep the bond continuous across the arch and spandrels.
				const FVector N=Normals.Last();
				const bool End=FMath::Abs(FVector::DotProduct(N,Along))>.9;
				const FVector U=End ? Across:Along;
				const FVector V=End ? Up:FVector::CrossProduct(N,U);
				for(int I=UV.Num()-4;I<UV.Num();++I)
				{
					const FVector Dp=Points[I]+Site.Position-Spring;
					UV[I]=FVector2D(FVector::DotProduct(Dp,U),-FVector::DotProduct(Dp,V))/Tile;
				}
			};
			// Extrude a counterclockwise profile in the local YZ plane.
			auto Course=[&](FVector A,FVector B,FVector C,FVector D,double HalfDepth)
			{
				const FVector X=Along*HalfDepth;
				StoneFace(A-X,B-X,C-X,D-X);
				StoneFace(D+X,C+X,B+X,A+X);
				const FVector Ring[]={A,B,C,D};
				for(int I=0;I<4;++I)
				{
					const FVector P=Ring[I],Q=Ring[(I+1)%4];
					StoneFace(P-X,P+X,Q+X,Q-X);
				}
			};
			auto Block=[&](double Y,double Z,double W,double H,double Depth)
			{
				const FVector L=Spring+Across*(Y-W*.5)+Up*Z,R=L+Across*W;
				Course(L,R,R+Up*H,L+Up*H,Depth);
			};
			// A projecting stone order over a continuous vaulted passage.
			// The recessed web closes the joints behind the individual wedges.
			auto Arc=[&](double T,double R)
			{
				const double Angle=T*PI/23.;
				return Spring+R*(Across*FMath::Cos(Angle)+Up*FMath::Sin(Angle));
			};
			for(int I=0;I<23;++I)
			{
				const FVector A=Arc(I,556),B=Arc(I+1,556);
				const double Top=Spring.Z+720.;
				Course(A,A+Up*(Top-A.Z),B+Up*(Top-B.Z),B,177);
				const bool Key=I==11;
				const double Inner=Key ? 533. : 546.;
				Course(Arc(I+.02,Inner),Arc(I+.02,618),Arc(I+.98,618),Arc(I+.98,Inner),Key ? 250:216);
				// A second stepped archivolt casts a narrow shadow over the wedges.
				Course(Arc(I,616),Arc(I,640),Arc(I+1,640),Arc(I+1,616),234);
			}
			Block(0,720,1180,31,224);
			Block(0,751,1170,52,211);
			for(int I=-5;I<=5;++I)
			{
				Block(103*I,651,38,37,203);
				Block(103*I,688,52,32,221);
			}
			for(int I=-3;I<=3;++I)
			{
				Block(162*I,803,94,84,207);
				Block(162*I,887,108,14,216);
			}
			// tower() in build_hearthhaven.py has 5.2 m walls, a projecting
			// parapet and four merlons per face. Match the 1.35 scale of Gate().
			constexpr double Unit=135., Radius=2.6*Unit;
			auto Foot=[&](int Side){return At(46,Side*(5.5+Radius*.01),-.24);};
			for(int Side:{-1,1})
			{
				const double Base=Foot(Side).Z-Spring.Z,Y=Side*(550.+Radius);
				for(double H:{4.95,8.48})
				{
					Block(Y,Base+H*Unit-22,2*Radius+26,22,Radius+13);
					Block(Y,Base+H*Unit,2*Radius+56,17,Radius+28);
				}
				// Springing stones carry the thrust into the two gate towers.
				Block(Side*597,-39,126,39,298);
				Block(Side*597,0,146,23,318);
			}
			auto* Walk=NewObject<UProceduralMeshComponent>(this);
			Walk->SetupAttachment(RootComponent);
			Walk->SetRelativeLocation(Site.Position);
			Walk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Walk->SetCullDistance(24500);
			Walk->CreateMeshSection(0,Points,Indices,Normals,UV,Paint,TArray<FProcMeshTangent>(),false);
			Walk->SetMaterial(0,Ashlar ? Ashlar : DBAssets::Material(TEXT("castle_wall")));
			// One extra section for the wind-scoured snow. Sink the underside
			// into the bevels and vary the top edge without affecting collision.
			Points.Reset(); Indices.Reset(); UV.Reset(); Paint.Reset(); Normals.Reset();
			FRandomStream Drift(812);
			auto Cap=[&](FVector Centre,double X,double Y,double Thickness)
			{
				FVector Low[4],High[4];
				for(int I=0;I<4;++I)
				{
					const FVector A=Along*(I<2 ? -1.:1.),B=Across*(I==0 || I==3 ? -1.:1.);
					Low[I]=Centre+A*X+B*Y-Up*3.;
					High[I]=Centre+A*(X-6.)+B*(Y-6.)+Up*(Thickness*Drift.FRandRange(.63f,1.18f));
				}
				Quad(High[0],High[1],High[2],High[3],FColor(198,218,240));
				for(int I=0;I<4;++I)
				{
					const int J=(I+1)%4;
					Quad(Low[I],Low[J],High[J],High[I],FColor(144,169,203));
				}
			};
			for(int I=-3;I<=3;++I)
				Cap(Spring+Across*(162*I)+Up*901,217,55,17);
			Cap(Spring+Up*803,211,582,8);
			for(int Side:{-1,1})
			{
				const FVector Tower=Foot(Side);
				for(double H:{4.95,8.48})
					Cap(Tower+Up*(H*Unit+17),Radius+29,Radius+29,11);
				for(int Face:{-1,1})
				{
					const FVector Top=Tower+Up*(12.775*Unit);
					const double Edge=Face*2.92*Unit;
					for(int I=0;I<4;++I)
					{
						const double Shift=(I-1.5)*1.6*Unit;
						Cap(Top+Along*Edge+Across*Shift,35,59,19);
						Cap(Top+Across*Edge+Along*Shift,59,35,19);
					}
				}
			}
			Walk->CreateMeshSection(1,Points,Indices,Normals,UV,Paint,TArray<FProcMeshTangent>(),false);
			Walk->SetMaterial(1,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Walk->RegisterComponent();

			// Looking back through the gate, three open spans frame the pass
			// above the sheepfold. The higher court climbs the southern spur,
			// offset from the street so the skyline steps up beside the HUD.
			Points.Reset(); Indices.Reset(); UV.Reset(); Paint.Reset(); Normals.Reset();
			Tile=1140.;
			auto RidgePoint=[&](double X,double Y,double Z)
			{
				return Site.Position+100.*(Along*X+Across*Y+Up*Z);
			};
			auto Masonry=[&](double X,double Y,double Base,double Top,double Width,double Depth)
			{
				const FVector L=RidgePoint(X,Y-Width*.5,Base),R=L+Across*(100.*Width);
				const FVector Rise=Up*(100.*(Top-Base));
				Course(L,R,R+Rise,L+Rise,Depth*50.);
			};
			auto Parapet=[&](double X,double Y,double Z,double Width,double Depth,int Count)
			{
				Masonry(X,Y,Z-.38,Z,Width,Depth+.7);
				Masonry(X,Y,Z,Z+.69,Width,Depth);
				const double Step=Width/Count;
				for(int I=0;I<Count;++I)
					Masonry(X,Y+(I+.5)*Step-Width*.5,Z+.69,Z+1.59,Step*.57,Depth);
			};
			// Keep a 9 m opening on axis. Piers are bedded into the sampled
			// saddle rather than scaling the whole arcade with the slope.
			constexpr double SpanX=-104., Sill=22.5, Deck=28.3;
			for(int I=-1;I<=1;++I)
			{
				const FVector Centre=RidgePoint(SpanX,11.*I,Sill);
				auto RadiusPoint=[&](int J,double R)
				{
					const double T=J*PI/12.;
					return Centre+R*(Across*FMath::Cos(T)+Up*FMath::Sin(T));
				};
				for(int J=0;J<12;++J)
				{
					const FVector A=RadiusPoint(J,450),B=RadiusPoint(J+1,450);
					const double Z=Site.Position.Z+100.*Deck;
					Course(A,A+Up*(Z-A.Z),B+Up*(Z-B.Z),B,195);
					Course(A,RadiusPoint(J,500),RadiusPoint(J+1,500),B,217);
				}
			}
			for(double Y:{-16.5,-5.5,5.5,16.5})
			{
				Masonry(SpanX,Y,8.,Deck,2.,3.9);
				Masonry(SpanX,Y,Sill-.53,Sill,2.56,4.78);
			}
			Parapet(SpanX,0.,Deck,34.,4.,17);
			// Width, depth and crown height vary independently. Use the
			// existing dressed stone towers only at skyline focal points.
			auto Watch=[&](double X,double Y,double Z,double Width,double Height)
			{
				if(auto* Turret=Landmark(TEXT("tower"),RidgePoint(X,Y,Z),Site.Yaw,
					FVector(Width/5.2,Width/5.2,Height/12.775),false))
					Turret->SetCullDistance(32000);
			};
			Watch(SpanX,-19.,16.,7.6,18.);
			Watch(SpanX,19.,11.,7.3,21.);
			Masonry(-119.,20.,11.,28.1,3.6,29.);
			Masonry(-119.,20.,28.1,29.,4.1,29.);
			for(int I=0;I<12;++I)
				Masonry(-107.-2.*I,20.,29.,29.92,3.9,1.16);
			Masonry(-134.,33.,18.,36.,35.,8.);
			Parapet(-134.,33.,36.,35.,8.,16);
			for(double Y:{18.,25.,32.,39.,46.})
				Masonry(-130.,Y,19.,35.7,1.4,2.);
			Watch(-134.,16.,21.,7.8,20.);
			Watch(-134.,50.,25.,8.2,16.);
			Watch(-144.,36.,24.,13.,24.);
			auto* Keep=NewObject<UProceduralMeshComponent>(this);
			Keep->SetupAttachment(RootComponent);
			Keep->SetRelativeLocation(Site.Position);
			Keep->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Keep->SetCanEverAffectNavigation(false);
			Keep->SetCullDistance(32000);
			Keep->CreateMeshSection(0,Points,Indices,Normals,UV,Paint,TArray<FProcMeshTangent>(),false);
			Keep->SetMaterial(0,DBAssets::Material(TEXT("castle_wall")));
			Points.Reset(); Indices.Reset(); UV.Reset(); Paint.Reset(); Normals.Reset();
			Cap(RidgePoint(SpanX,0.,Deck+.69),201,1696,13);
			Cap(RidgePoint(-134.,33.,36.69),401,1745,16);
			const FColor Rust(114,25,12),Ochre(168,96,38),PostColour(48,36,28);
			auto Pennant=[&](double X,double Y,double Top,double Height)
			{
				const FVector Tip=RidgePoint(X,Y,Top+Height);
				const FVector Base=RidgePoint(X,Y,Top-4.);
				Quad(Base-Across*7,Base+Across*7,Tip+Across*7,Tip-Across*7,PostColour);
				Quad(Base-Along*7,Base+Along*7,Tip+Along*7,Tip-Along*7,PostColour);
				const FVector Fold=Tip+Across*158-Along*55-Up*44;
				Quad(Tip,Tip-Up*135,Fold-Up*90,Fold,Rust);
				Quad(Fold,Fold-Up*90,Fold+Across*140+Along*30-Up*73,Fold+Across*215+Along*58-Up*70,Ochre);
			};
			Pennant(-144.,36.,48.,5.6);
			Pennant(-134.,16.,41.,4.1);
			Pennant(-134.,50.,41.,4.1);
			for(double Y:{-19.,19.})
			{
				const FVector Top=RidgePoint(SpanX+4.05,Y,Y<0 ? 30.9:28.5);
				const FVector Edge=Across*97;
				Quad(Top-Edge,Top+Edge,Top+Edge-Up*682,Top-Edge-Up*682,Rust);
				Quad(Top-Edge-Up*682,Top+Edge-Up*682,Top+Across*3-Up*788,Top-Across*3-Up*788,Ochre);
			}
			Keep->CreateMeshSection(1,Points,Indices,Normals,UV,Paint,TArray<FProcMeshTangent>(),false);
			Keep->SetMaterial(1,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Keep->RegisterComponent();
			continue;
		}
		const FColor Flax(183,148,88),Wine(107,7,9),Teal(4,54,74),Gold(184,89,13),Cord(42,25,14);
		auto Banner=[&](FVector Peak,double Width,double Length,FColor Dye,bool Fork)
		{
			// Drape with a stitched contrast border, a forked or tapered lower edge.
			auto Cloth=[&](double U,double V)
			{
				const double Ripple=FMath::Sin(U*14.+V*2.2)*Width*(.026+.06*V);
				const double Edge=Fork ? .78+.22*FMath::Abs(2.*U-1.) : 1.-.32*FMath::Abs(2.*U-1.);
				return Peak+Along*Ripple+Across*((U-.5)*Width)-Up*(Length*V*Edge);
			};
			for (int A=0;A<10;++A) for (int B=0;B<10;++B)
			{
				const FColor Col=(A==0 || A==9 || B==9 || B==2) ? Flax : Dye;
				Quad(Cloth(A*.1,B*.1),Cloth((A+1)*.1,B*.1),Cloth((A+1)*.1,(B+1)*.1),Cloth(A*.1,(B+1)*.1),Col);
			}
		};
		if (Shrine)
		{
			// The high stair's final tread is 2.24 m above the approach.
			// Carry that level to the tower, with a sealed sun door on its face.
			const FVector Threshold=At(37.15,0);
			const double Landing=At(32,0,2.24).Z;
			const FVector Portal(Threshold.X,Threshold.Y,Landing);
			Landmark(TEXT("Cube"),Portal-Along*142-Up*275,Site.Yaw,FVector(3.46,5.97,2.75),true,TEXT("castle_wall"));
			auto P=[&](double X,double Y,double H){return Portal+100.*(Along*X+Across*Y+Up*H);};
			const TCHAR* Rock=TEXT("castle_wall");
			const TCHAR* Oak=TEXT("Trial/Framing/lb_oak");
			const TCHAR* Iron=TEXT("iron");
			const TCHAR* Brass=TEXT("Trial/Wardrobe/M_Dawn_gold");
			TMap<FString,TArray<FTransform>> Pieces;
			auto Beam=[&](FVector A,FVector B,double W,double H,const TCHAR* Material)
			{
				const FVector D=B-A;
				const FQuat Frame=Bearing.Quaternion()*Bearing.UnrotateVector(D).Rotation().Quaternion();
				Pieces.FindOrAdd(Material).Emplace(Frame,(A+B)*.5,FVector(D.Size()*.01,W,H));
			};
			// Iron-bound planks cut to a semicircle. The arch and hinge straps
			// overlap the ends of the boards, leaving a narrow centre seam.
			for(int S:{-1,1})
			{
				for(int J=0;J<7;++J)
				{
					const double Y=S*(J+.5)*.22;
					const double H=3.17+FMath::Sqrt(2.5-Y*Y);
					Beam(P(-.065,Y,-.03),P(-.065,Y,H),.214,.18,Oak);
				}
				for(double H:{.39,1.12,2.89,3.3})
				{
					Beam(P(-.19,.14*S,H),P(-.19,1.54*S,H),.09,.124,Iron);
					for(double Y:{.22,1.26}) Beam(P(-.249,Y*S,H),P(-.3,Y*S,H),.065,.065,Brass);
				}
				const double Y=1.76*S;
				Beam(P(-.16,Y,0),P(-.16,Y,3.15),.51,.58,Rock);
				for(double H:{.24,3.13})
					Beam(P(-.2,Y,H-.15),P(-.2,Y,H+.15),.75,.78,Rock);
				Beam(P(-.08,S*3.42,-2.51),P(-.08,S*3.42,11.6),.62,.69,Rock);
				for(double H:{.12,5.36,10.12})
					Beam(P(-.14,S*3.42,H),P(-.14,S*3.42,H+.38),.83,.82,Rock);
				Beam(P(-.39,S*1.97,6.14),P(-.39,S*3.54,6.14),.113,.12,Brass);
				Banner(P(-.4,S*2.67,6.12),121,558,Wine,true);
			}
			for(int J=0;J<17;++J)
			{
				auto Arch=[&](double T){return P(-.18,1.76*FMath::Cos(T),3.15+1.76*FMath::Sin(T));};
				Beam(Arch(J*PI/17.),Arch((J+1)*PI/17.),.62,J==8?.75:.51,Rock);
			}
			// Raised sixteen-ray sun in the middle of the doors.
			for(int J=0;J<16;++J)
			{
				auto SunRay=[&](double K,double R){return P(-.237,R*FMath::Cos(K*PI/8.),2.+R*FMath::Sin(K*PI/8.));};
				Beam(SunRay(J,.38),SunRay(J+1,.38),.085,.073,Brass);
				Beam(SunRay(J,.39),SunRay(J,J%2?.57:.78),.068,.065,Brass);
			}
			Beam(P(-.19,-3.89,6.62),P(-.19,3.89,6.62),.67,.43,Rock);
			Beam(P(-.19,-3.95,6.87),P(-.19,3.95,6.87),.79,.11,Iron);
			// Ring pillars have metal collars and projecting stone capitals.
			for(int J=0;J<12;++J)
			{
				const double A=J*PI/6.;
				if(FMath::Abs(FMath::Sin(A))<.2) continue;
				const FVector Foot=At(15+15*FMath::Cos(A),15*FMath::Sin(A));
				for(double H:{.66,4.72,5.74})
				{
					Beam(Foot+Up*(100*H),Foot+Up*(100*H+17),1.16,1.16,Iron);
					Beam(Foot+Up*(100*H+6),Foot+Up*(100*H+11),1.19,1.19,Brass);
				}
				Beam(Foot+Up*610,Foot+Up*648,1.56,1.56,Rock);
				Beam(Foot+Up*648,Foot+Up*659,1.68,1.68,Iron);
				if(J==1 || J==11) Banner(Foot-Along*65+Up*561,91,293,Teal,false);
			}
			for(auto& Pair:Pieces)
			{
				auto* Batch=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
				Batch->SetupAttachment(RootComponent);
				Batch->SetRelativeLocation(Portal);
				Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Batch->SetStaticMesh(DBAssets::Shape(TEXT("Cube")));
				Batch->SetMaterial(0,Pair.Key.StartsWith(TEXT("Trial/"))?
					DBAssets::Find<UMaterialInterface>(Pair.Key):DBAssets::Material(Pair.Key));
				Batch->SetCullDistances(14000,18500);
				Batch->RegisterComponent();
				Batch->AddInstances(Pair.Value,false,true);
			}
		}
		else if (River)
		{
			// River merchants use the projecting upper storeys for window gardens
			// and drying linen. Read the built lots rather than replaying the RNG.
			const UStaticMesh* WideModel=Kit.FindRef(TEXT("house_b")).Get();
			const UStaticMesh* NarrowModel=Kit.FindRef(TEXT("house_a")).Get();
			TInlineComponentArray<UStaticMeshComponent*> Buildings(this);
			for (const UStaticMeshComponent* House:Buildings)
			{
				const UStaticMesh* Mesh=House->GetStaticMesh();
				if (!Mesh) continue;
				const bool Wide=Mesh==WideModel;
				if (!Wide && Mesh!=NarrowModel) continue;
				const FTransform Lot=House->GetRelativeTransform();
				const FBox Bounds=Mesh->GetBoundingBox();
				const FVector Origin=Lot.TransformPosition(FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z));
				const FVector Street=Bearing.UnrotateVector(Origin-Site.Position);
				if (Street.X < -700 || Street.X > 5500 || FMath::Abs(FMath::Abs(Street.Y)-1700.)>80.) continue;
				const int32 Row=FMath::RoundToInt((Street.X+600.)/1200.);
				const int32 Style=(Row+(Street.Y>0 ? 1:0))%3;
				const FVector Inward=Street.Y>0 ? -Across : Across;
				const double Unit=Lot.GetScale3D().X*100.;
				const double Face=Wide ? 3.96:4.71;
				const double Sill=Wide ? 3.96:4.23;
				const double Offset=Wide ? 2.07:1.42;
				const FColor Dye=Style==0 ? Teal:Style==1 ? Wine:FColor(42,71,46);
				auto Front=[&](double X,double D,double H)
				{
					return Origin+Unit*(Along*X+Inward*(Face+D)+Up*H);
				};
				// Timbers, shutter planks and hinges share the street's cloth section.
				auto Board=[&](FVector A,FVector B,double Width,double Depth,FColor Tone)
				{
					const FVector Axis=(B-A).GetSafeNormal();
					const FVector U=(FMath::Abs(Axis.Z)>.95 ? Along:FVector::CrossProduct(Up,Axis).GetSafeNormal())*Width*Unit*.5;
					const FVector V=FVector::CrossProduct(Axis,U.GetSafeNormal())*Depth*Unit*.5;
					const FVector Edge[]={U+V,U-V,-U-V,V-U};
					for(int K=0;K<4;++K)
					{
						const FVector P=Edge[K],Q=Edge[(K+1)%4];
						Quad(A+P,A+Q,B+Q,B+P,Tone);
					}
					Quad(A+Edge[3],A+Edge[2],A+Edge[1],A+Edge[0],Tone);
					Quad(B+Edge[0],B+Edge[1],B+Edge[2],B+Edge[3],Tone);
				};
				for (int S:{-1,1})
				{
					const double X=S*Offset;
					for (int Leaf:{-1,1})
					{
						const double Mid=X+.73*Leaf;
						for(int P=-1;P<=1;++P)
						{
							const double L=Mid+P*.137;
							Board(Front(L,.113,Sill),Front(L,.113,Sill+1.16),.129,.067,Dye);
						}
						for(double H:{.16,.98})
							Board(Front(Mid-.213,.158,Sill+H),Front(Mid+.213,.158,Sill+H),.028,.067,Cord);
					}
					const bool Garden=Style==1 || S==(Style==0 ? 1:-1);
					const double Depth=Garden?.44:.23;
					Board(Front(X-.7,Depth*.5,Sill-.08),Front(X+.7,Depth*.5,Sill-.08),Depth,.12,Cord);
					if (!Garden) continue;
					Board(Front(X-.64,.24,Sill+.015),Front(X+.64,.24,Sill+.015),.37,.2,FColor(83,43,22));
					for(double T:{-.49,.49})
					{
						Board(Front(X+T,-.05,Sill-.55),Front(X+T,.35,Sill-.14),.09,.089,Cord);
						Board(Front(X+T,.437,Sill-.13),Front(X+T,.437,Sill+.125),.047,.022,Cord);
					}
					for(int K=0;K<8;++K)
						Place(K%3?TEXT("fern_02"):TEXT("dandelion_01"),TEXT("Cone"),FVector(25,25,34),
							FTransform(FRotator(0,K*136.+Row*43.,0),Front(X-.54+K*.153,.24,Sill+.063),FVector((.49+.07*(K%3))*Unit*.01)),6500);
				}
				if(Style==1) continue;
				// A rail in the blank bay between windows, supported by two knees.
				for(double T:{-.74,.74})
				{
					Board(Front(T,-.2,Sill-.24),Front(T,.75,Sill-.24),.075,.09,Cord);
					Board(Front(T,-.2,Sill-.85),Front(T,.6,Sill-.24),.068,.075,Cord);
				}
				Board(Front(-.91,.69,Sill-.24),Front(.91,.69,Sill-.24),.075,.07,Cord);
				for(int K=0;K<2;++K)
				{
					const double Length=K==Style/2 ? .88:.61;
					auto Linen=[&](double U,double V)
					{
						return Front(-.635+.673*K+.59*U,.737+.042*FMath::Sin(U*12.+K)+.093*V*V,
							Sill-.206-Length*V+.027*V*FMath::Sin(U*9.+Row));
					};
					for(int I=0;I<10;++I) for(int J=0;J<5;++J)
					{
						const double A=I*.1,B=J*.2;
						Quad(Linen(A,B),Linen(A+.1,B),Linen(A+.1,B+.2),Linen(A,B+.2),J==3?Gold:K?Dye:Flax);
					}
				}
			}
			for (int Row=0;Row<3;++Row)
			{
				const double X=8.25+12*Row;
				for (int Side:{-1,1})
					Landmark(TEXT("Cube"),At(X,Side*5.7,-.1),Site.Yaw,FVector(.14,.14,5.52),false,TEXT("bark_oak"));
				const FVector A=At(X,-5.7,5.25),B=At(X,5.7,5.25);
				auto Rope=[&](double T){return FMath::Lerp(A,B,T)-Up*(410*T*(1.-T));};
				for (int K=0;K<18;++K)
				{
					const FVector P=Rope(K/18.),Q=Rope((K+1)/18.);
					Quad(P,Q,Q-Up*3,P-Up*3,Cord);
					const FVector Tip=(P+Q)*.5-Up*(K%3==0?69:52)+Along*(5+Row*3);
					const FColor Col=(K+Row)%3==0 ? Wine : (K+Row)%3==1 ? Gold : Teal;
					Quad(P+Across*7,Q-Across*7,Tip+Across*.6,Tip-Across*.6,Col);
				}
			}
		}
		else if (Ridge)
		{
			// Spring a voussoir arch from the inner faces of the existing gate towers.
			const FVector Spring=At(36,0,4.1);
			for (int K=0;K<15;++K)
			{
				const double Angle=(K+.5)*PI/15.;
				const FVector Foot=Spring+Across*(473*FMath::Cos(Angle))+Up*(473*FMath::Sin(Angle));
				Landmark(TEXT("Cube"),Foot,Site.Yaw+90,FVector(1.13,2.4,K==7?1.45:1.12),false,TEXT("castle_wall"),90-Angle*180./PI);
			}
			for (int Side:{-1,1})
			{
				Banner(At(31.9,Side*8.5,11.8),245,790,Wine,true);
				Landmark(TEXT("weapon_rack"),At(20.8,Side*5.95),Site.Yaw+(Side>0 ? 180:0),FVector(.91),true);
				Landmark(TEXT("anvil"),At(19.1,Side*5.6),Site.Yaw+Side*26,FVector(.94),true);
			}
		}
		else if (Bay)
		{
			for (int Side:{-1,1}) for (int Row=0;Row<3;++Row)
			{
				const double X=8.25+12*Row;
				const double H=6.35+.35*Row;
				const FVector Foot=At(X,Side*5.93);
				Landmark(TEXT("Cube"),Foot-Up*7,Site.Yaw,FVector(.16,.16,H+.44),false,TEXT("bark_oak"));
				const FVector Peak=Foot+Up*(H*100)-Across*(69*Side);
				Landmark(TEXT("Cube"),Peak-Up*3,Site.Yaw,FVector(.1,1.8,.095),false,TEXT("bark_oak"));
				Banner(Peak,116,315,Row==1?Gold:Teal,false);
				Landmark(TEXT("tub"),At(X-.65,Side*5.67),Site.Yaw+Side*37,FVector(.84),false);
			}
		}
		auto* ClothMesh=NewObject<UProceduralMeshComponent>(this);
		ClothMesh->SetupAttachment(RootComponent);
		ClothMesh->SetRelativeLocation(Site.Position);
		ClothMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ClothMesh->SetCullDistance(11400);
		ClothMesh->CreateMeshSection(0,Points,Indices,Normals,UV,Paint,TArray<FProcMeshTangent>(),false);
		ClothMesh->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
		ClothMesh->RegisterComponent();
	}
}
