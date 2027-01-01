#include "World/DBWorld.h"
#include "DBAssets.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

void ADBWorld::Homesteads()
{
	// Decorative framing shares a batch per material. Only the actual walls,
	// floors, steps and furniture participate in the movement/camera traces.
	const TCHAR* Oak=TEXT("Trial/Framing/lb_oak");
	const TCHAR* Fir=TEXT("Trial/Framing/lb_oak_grey");
	const TCHAR* Stone=TEXT("castle_wall");
	const TCHAR* Metal=TEXT("iron");
	const TCHAR* Lime=TEXT("Trial/Framing/lb_plaster");
	const TCHAR* Slate=TEXT("Trial/Framing/lb_slate");
	const TCHAR* Brick=TEXT("Trial/Framing/lb_brick");
	TMap<FString,TArray<FTransform>> Framing;
	auto Trim=[&](FVector A,FVector B,double Width,double Depth,const TCHAR* Mat)
	{
		const FVector Run=B-A;
		Framing.FindOrAdd(Mat).Emplace(Run.Rotation(),(A+B)*.5,FVector(Run.Size()*.01,Width,Depth));
	};
	auto Reserve=[&](FVector C,double X,double Y)
	{
		const FVector Half(X*100,Y*100,1.e6);
		FarmClearings.Emplace(C-Half,C+Half);
	};
	FRandomStream Orchard(44107);
	for(const FStop& Site:Stops)
	{
		const bool Farm=Site.Label==TEXT("Greenvale"),Snow=Site.Label==TEXT("Frostmere");
		const bool River=Site.Label==TEXT("Rivers Bend"),Fen=Site.Label==TEXT("Shadowfen");
		const bool Smith=Site.Label==TEXT("Ironridge"),Bay=Site.Label==TEXT("Baywatch");
		if(!Farm && !Snow && !River && !Fen && !Smith && !Bay) continue;
		auto Soil=[&](double X,double Y)
		{
			FVector P=Site.Position+FVector(X*100,Y*100,0);
			P.Z=Elevation(P.X,P.Y);
			return P;
		};
		const double Yaw=Farm ? 0. : Snow ? -90. : 90.;
		const FRotator Bearing(0,Yaw,0);
		FVector Centre=Farm ? Soil(-12,0) : Snow ? Soil(-31,11) : Soil(6,River ? -17 : -15);
		// Frostmere falls nearly half a metre from the approach to the
		// middle of the lodge. Set the sill from the uphill landing.
		if(Snow) Centre.Z=Soil(-31,4.6).Z;
		auto FinishFrame=[&]()
		{
			for(auto& Pair:Framing)
			{
				auto* KitPart=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
				KitPart->SetupAttachment(RootComponent);
				KitPart->SetRelativeLocation(Centre);
				KitPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				KitPart->SetStaticMesh(DBAssets::Shape(TEXT("Cube")));
				KitPart->SetMaterial(0,Pair.Key.StartsWith(TEXT("Trial/")) ?
					DBAssets::Find<UMaterialInterface>(Pair.Key) : DBAssets::Material(Pair.Key));
				KitPart->SetCullDistances(14000,19500);
				KitPart->RegisterComponent();
				KitPart->AddInstances(Pair.Value,false,true);
			}
			Framing.Reset();
		};
		Reserve(Centre,5.2,5.2);
		// The central door has
		// 2.53 m of collision clearance. Local +X points out through it.
		auto At=[&](double X,double Y,double Z=0.)
		{
			return Centre+Bearing.RotateVector(FVector(X,Y,Z+.24)*100.);
		};
		auto Box=[&](double X,double Y,double Z,FVector Size,const TCHAR* Surface,bool Solid=true)
		{
			return Landmark(TEXT("Cube"),At(X,Y,Z),Yaw,Size,Solid,Surface);
		};
		auto Furnish=[&](const TCHAR* Model,double X,double Y,double Z,double Turn,double Size,bool Solid=false)
		{
			return Landmark(Model,At(X,Y,Z),Yaw+Turn,FVector(Size),Solid);
		};
		auto Beam=[&](FVector A,FVector B,double Width,double Depth,const TCHAR* Finish)
		{
			Trim(At(A.X,A.Y,A.Z),At(B.X,B.Y,B.Z),Width,Depth,Finish);
		};
		const TCHAR* Wall=Smith ? Brick : Snow ? Stone : Fen ? Fir : Lime;
		const TCHAR* Roof=Smith || Snow || River ? Slate : Bay ? Oak : Fir;
		const TCHAR* Thread=TEXT("Trial/Wardrobe/M_Dawn_gold");
		const double Peak=Snow ? 7.18 : Farm ? 6.35 : 5.94;
		const double Foundation=Snow ? 1.68 : .63;
		Box(0,0,-Foundation,{8.29,8.94,Foundation},Stone);
		Box(4.57,0,-.38,{.94,3.24,.25},Farm ? Stone : TEXT("cobblestone"));
		Box(-4,0,0,{.26,8.94,3.7},Wall);
		Box(4,0,2.93,{.26,2.68,.77},Wall);
		for(int I=-12;I<=12;++I)
		{
			const double Y=I*.34;
			Beam({-3.89,Y,.004},{3.93,Y,.004},.329,.016,I%4 ? Oak : Fir);
		}
		for(double Side:{-1.,1.})
		{
			const double Y=4.34*Side;
			Box(0,Y,0,{7.76,.26,3.7},Wall);
			// Real window openings behind the shutters, with raised stone sills.
			Box(4,2.89*Side,0,{.26,3.16,1.09},Wall);
			Box(4,2.89*Side,2.49,{.26,3.16,1.21},Wall);
			for(double D:{-1.,1.})
			{
				Box(4,2.89*Side+D*1.13,1.09,{.26,.9,1.4},Wall);
				Beam({4.17,2.89*Side+.7*D,1.01},{4.17,2.89*Side+.7*D,2.58},.11,.11,Oak);
				Beam({4.17,2.89*Side+.3*D,1.04},{4.17,2.89*Side+.3*D,2.54},.039,.039,Fir);
				Box(4.19,2.89*Side+1.08*D,1.1,{.08,.61,1.36},Fir,false);
				for(double H:{1.31,2.28})
					Beam({4.25,2.89*Side+D*.8,H},{4.25,2.89*Side+D*1.36,H},.043,.066,Metal);
			}
			for(double H:{1.05,1.82,2.54})
				Beam({4.15,2.89*Side-.78,H},{4.15,2.89*Side+.78,H},.23,H==1.82 ? .05 : .115,Oak);
			for(double T:{1.32,4.32})
				Beam({4.06,T*Side,-.19},{4.06,T*Side,3.84},.23,.26,Oak);
			Beam({4.12,1.31*Side,2.45},{4.12,1.96*Side,3.08},.21,.18,Oak);
			Beam({-4.1,Y,3.64},{4.1,Y,3.64},.34,.26,Oak);
			Beam({-4.06,Y,0},{-4.06,Y,3.78},.32,.31,Oak);
			Beam({0,Y,0},{0,Y,Peak-.14},.3,.31,Oak);
			for(double X:{-2.,2.})
			{
				Beam({X,Y,.02},{X,Y,3.72},.32,.18,Oak);
				Beam({X,Y,1.55},{X*.12,Y,3.47},.31,.15,Oak);
			}
			// Gable cladding, projecting eaves and overlapping roof courses.
			for(int K=0;K<24;++K)
			{
				const double X=(K-11.5)*.34;
				Beam({X,Y,3.65},{X,Y,Peak-.14-(Peak-3.77)*FMath::Abs(X)/4.1},.15,.35,K%3 ? Fir : Oak);
			}
			auto Eave=[&](double T,double Across){return FVector(Side*4.86*T,Across,Peak-(Peak-3.77)*T*4.86/4.1);};
			Beam(Eave(0,0),Eave(1,0),10.06,.22,Roof);
			for(int Row=1;Row<=14;++Row)
			{
				const FVector Cap=Eave(Row/14.,0)+FVector(0,0,.126);
				Beam(Cap-FVector(0,5.06,0),Cap+FVector(0,5.06,0),.106,.106,Roof);
			}
			for(double T:{-4.98,-4.34,-1.47,1.47,4.34,4.98})
				Beam(Eave(0,T)-FVector(0,0,.13),Eave(1,T)-FVector(0,0,.13),.23,.28,Oak);
			Beam({4.16,Side*4.48,3.03},{4.16,0,3.03},.25,.21,Oak);
			Beam({-4.,Side*4.48,1.1},{-4.,0,1.1},.34,.18,Oak);
			// The movement and camera probes are rays. Overlap the wall's
			// inside face (3.87) by 2 cm without moving the free edge (2.62).
			constexpr double LeafStart=2.62,LeafEnd=3.89;
			Box((LeafStart+LeafEnd)*.5,1.32*Side,0,{LeafEnd-LeafStart,.11,2.83},Oak);
			for(double H:{.34,1.45,2.48})
			{
				Beam({2.65,1.25*Side,H},{3.87,1.25*Side,H},.046,.084,Metal);
				for(double X:{2.72,3.73})
					Beam({X,1.24*Side,H},{X,1.218*Side,H},.037,.037,Thread);
			}
			// A weathered stile and a brass pull delineate the free end against
			// the darker side wall when looking back out from the hearth.
			Beam({2.644,1.32*Side,.015},{2.644,1.32*Side,2.816},.127,.127,Fir);
			for(double H:{.94,1.2})
				Beam({2.82,1.27*Side,H},{2.82,1.168*Side,H},.039,.039,Thread);
			Beam({2.82,1.176*Side,.925},{2.82,1.176*Side,1.215},.034,.034,Thread);
			Furnish(TEXT("@wooden_lantern_01"),4.28,1.69*Side,2.09,0,.78);
		}
		Beam({0,-5.18,Peak+.095},{0,5.18,Peak+.095},.28,.22,Oak);
		// Woven runner and matching lintel trim identify the household.
		const TCHAR* Dye=Bay ? TEXT("Trial/Wardrobe/M_Tide_navy") :
			Fen ? TEXT("Trial/Wardrobe/M_Rowan_navy") : Farm ? TEXT("Trial/Framing/lb_canvas_red") :
			Snow ? TEXT("Trial/Wardrobe/M_Tide_white") : Smith ? TEXT("Trial/Wardrobe/M_Dawn_dark") :
			TEXT("Trial/Wardrobe/M_Dawn_navy");
		// A carved trade mark repeats on the sign and on the hanging over
		// the hearth. All strokes lie in the local YZ plane.
		auto Mark=[&](double X,double Y,double Z,double Scale)
		{
			auto Stroke=[&](double U,double V,double A,double B)
			{
				Beam({X,Y+Scale*U,Z+Scale*V},{X,Y+Scale*A,Z+Scale*B},.042*Scale,.048*Scale,Thread);
			};
			Stroke(0,-.33,0,.34);
			for(double S:{-1.,1.})
			{
				if(Farm || Fen)
				{
					for(int J=0;J<3;++J)
						Stroke(0,-.17+J*.15,S*(Fen?.26:.14),-.05+J*.15);
					if(Fen) Stroke(S*.26,-.05,S*.1,-.19);
				}
				else if(Smith)
				{
					for(int J=0;J<3;++J) Stroke(0,.11+J*.058,S*.24,.11+J*.058);
				}
				else if(Snow)
				{
					for(int J=0;J<3;++J) Stroke(0,.31-J*.16,S*(.13+J*.065),.11-J*.17);
				}
				else
				{
					Stroke(0,-.29,S*.26,-.1);
					Stroke(S*.26,-.1,S*.24,-.21);
					if(Bay) Stroke(0,.16,S*.2,.16);
					else Stroke(0,.29,S*.21,-.03);
				}
			}
		};
		Beam({4.15,-1.76,3.05},{4.97,-1.76,3.05},.11,.11,Oak);
		Beam({4.19,-1.76,2.69},{4.58,-1.76,3.05},.07,.07,Oak);
		Beam({4.88,-2.2,2.33},{4.88,-1.32,2.33},.088,.9,Dye);
		for(double S:{-1.,1.})
		{
			Beam({4.87,-1.76+S*.31,2.74},{4.87,-1.76+S*.31,3.09},.036,.036,Metal);
			Beam({4.88,-2.22,2.33+S*.45},{4.88,-1.3,2.33+S*.45},.14,.061,Oak);
			Beam({4.88,-1.76+S*.44,1.88},{4.88,-1.76+S*.44,2.78},.07,.14,Oak);
		}
		Mark(4.945,-1.76,2.33,1.);
		if(Farm)
		{
			// A vented grain loft straddles the roof ridge. Its cross-gable
			// faces the approach, with the same wheat sheaf as the shop sign.
			const double Sill=Peak+.37, Plate=Sill+1.13, Crown=Plate+1.39;
			Beam({-1.2,0,Sill},{1.2,0,Sill},2.38,.19,Oak);
			Beam({-1.2,0,Plate},{1.2,0,Plate},2.38,.16,Oak);
			Beam({-1.46,0,Crown},{1.46,0,Crown},.17,.17,Oak);
			for(double S:{-1.,1.})
			{
				// Skirt dies into the two existing roof slopes.
				Beam({S,0,Peak-.58},{S,0,Sill},2.05,.12,Fir);
				Beam({0,0,Crown},{0,1.35*S,Plate-.13},2.78,.14,Slate);
				for(double T:{-1.,1.})
				{
					Beam({S,T,Peak-.54},{S,T,Plate+.08},.17,.17,Oak);
					Beam({S*1.37,0,Crown},{S*1.37,T*1.36,Plate-.14},.135,.17,Oak);
					Beam({S*1.15,T,Plate},{S*1.15,0,Crown-.2},.12,.12,Oak);
				}
				for(int I=-5;I<=5;++I)
				{
					const double Y=I*.18;
					Beam({Y,S,Peak-.63*FMath::Abs(Y)},{Y,S,Sill},.179,.105,Fir);
					Beam({S,Y,Plate},{S,Y,Crown-.08-1.12*FMath::Abs(Y)},.175,.105,Fir);
				}
				for(int I=0;I<4;++I)
				{
					const double H=Sill+.2+I*.24;
					Beam({S,-.92,H},{S,.92,H},.22,.125,Fir);
					Beam({-.92,S,H},{.92,S,H},.22,.125,Fir);
				}
				Mark(1.075*S,0,Plate+.49,1.06);
			}
			// Iron spindle with a gilt arrow, legible above the slate ridge.
			Beam({0,0,Crown},{0,0,Crown+1.13},.062,.062,Metal);
			const double Vane=Crown+.76;
			Beam({0,-.76,Vane},{0,.84,Vane},.05,.055,Thread);
			for(double S:{-1.,1.})
			{
				Beam({0,.54,Vane+.17*S},{0,.84,Vane},.052,.066,Thread);
				Beam({0,-.82,Vane+.18*S},{0,-.51,Vane},.055,.105,Thread);
			}
		}
		Beam({-1.62,0,.023},{3.74,0,.023},1.76,.013,Dye);
		for(double S:{-1.,1.})
		{
			Beam({-1.62,.77*S,.033},{3.74,.77*S,.033},.05,.006,Thread);
			Beam({4.195,1.09*S,3.32},{4.195,0,3.32},.065,.38,Dye);
			Beam({4.24,.89*S,3.32},{4.24,.18*S,3.32},.019,.039,Thread);
			for(double T:{-1.,1.})
			{
				Beam({4.24,.18*S,3.32},{4.24,0,3.32+.15*T},.024,.04,Thread);
				Beam({1.07,.48*S,.033},{1.07+.7*T,0,.033},.042,.006,Thread);
			}
			for(int K=0;K<17;++K)
			{
				const double Edge=1.06+2.68*S;
				Beam({Edge,K*.1-.8,.028},{Edge+.105*S,K*.1-.8,.028},.041,.009,Thread);
			}
		}
		for(double Y:{-4.25,-1.5,1.5,4.25})
		{
			Beam({-4.1,Y,3.57},{4.1,Y,3.57},.26,.28,Oak);
			Beam({0,Y,3.6},{0,Y,Peak},.19,.2,Oak);
			if(Farm)
			{
				for(double S:{-1.,1.})
					Beam({0,Y,3.66},{2.29*S,Y,Peak-1.55},.15,.16,Fir);
				Beam({0,Y,3.41},{0,Y,3.79},.32,.27,Metal);
			}
		}
		// Open hearth, chimney, table and shelves on the opposite wall.
		const double Flue=Peak-.45;
		Box(-3.64,0,0,{1.24,1.74,Flue},Farm ? Brick : Stone);
		Box(-3.64,0,Flue,{1.42,1.9,.19},Stone,false);
		if(Farm)
		{
			// Greenvale's bake hearth. The dark fireback sits behind the returns
			// so the fire lights the brick reveals instead of a flat iron panel.
			Beam({-2.988,-.67,.632},{-2.988,.67,.632},.082,1.202,Slate);
			for(double S:{-1.,1.})
			{
				const double Y=.761*S;
				Beam({-2.836,Y,.105},{-2.836,Y,.832},.289,.41,Brick);
				Beam({-2.856,Y-.118*S,.87},{-2.856,Y-.118*S,1.24},.512,.31,Brick);
				for(double H:{.117,.824})
					Beam({-3.043,Y,H},{-2.592,Y,H},.344,.113,Stone);
				// A pair of corbels carries the projecting timber mantel.
				Beam({-2.686,Y,.886},{-2.542,Y,1.224},.156,.146,Oak);
				Beam({-2.712,Y,1.195},{-2.488,Y,1.195},.191,.084,Oak);
			}
			// A low segmental arch. Extend the outer corners of each course
			// into its neighbours so there is no daylight between the stones.
			constexpr double Spring=.848,Rise=.283,HalfSpan=.686;
			constexpr double R=(HalfSpan*HalfSpan+Rise*Rise)/(2.*Rise);
			const double Sweep=FMath::Asin(HalfSpan/R);
			auto Arch=[&](int K)
			{
				const double A=(K/9.-.5)*2.*Sweep;
				return FVector(-2.813,R*sin(A),Spring+Rise-R+R*cos(A));
			};
			for(int K=0;K<9;++K)
			{
				const FVector A=Arch(K),B=Arch(K+1),Lip=(B-A).GetSafeNormal()*.009;
				Beam(A-Lip,B+Lip,K==4?.502:.449,K==4?.233:.174,Stone);
			}
			// Keep the tiled apron behind the runner and entirely in the
			// non-colliding trim batch. The central strip stays clear.
			for(int K=-2;K<=2;++K)
				Beam({-3.03,K*.401,.045},{-1.70,K*.401,.045},.395,.073,Slate);
			Box(-2.78,0,1.23,{.72,2.03,.18},Oak,false);
		}
		else
		{
			Box(-2.98,0,.04,{.13,1.22,1.17},Metal,false);
			Box(-2.91,0,1.23,{.53,2.03,.18},Oak,false);
		}
		// Timber-framed alcoves, panelled wainscot and a patterned wall textile.
		Beam({-2.89,-.77,2.95},{-2.89,.77,2.95},.086,.089,Metal);
		Beam({-2.94,-.54,2.28},{-2.94,.54,2.28},.06,1.33,Dye);
		Mark(-2.89,0,2.3,1.44);
		for(double S:{-1.,1.})
		{
			Beam({-2.91,S*.49,1.61},{-2.91,S*.49,2.9},.04,.028,Thread);
			Beam({-2.92,S*.48,1.65},{-2.92,0,1.65},.041,.036,Thread);
			Beam({-3.76,S*4.14,3.06},{-3.76,S*.76,3.06},.22,.18,Oak);
			for(double D:{1.03,3.99})
			{
				Beam({-3.72,S*D,.01},{-3.72,S*D,3.63},.21,.28,Oak);
				Beam({-3.69,S*D,2.34},{-3.69,S*(D<2?1.69:3.33),3.04},.145,.15,Oak);
			}
			for(int K=0;K<11;++K)
			{
				const double Y=S*(1.24+K*.249);
				Beam({-3.8,Y,.03},{-3.8,Y,1.06},.238,.105,K%3?Fir:Oak);
			}
			Beam({-3.76,S*1.03,1.11},{-3.76,S*4.16,1.11},.32,.12,Oak);
			Beam({-3.66,S*1.27,2.34},{-3.66,S*3.66,2.34},.44,.087,Oak);
			for(int K=0;K<3;++K)
			{
				const double Y=S*(1.63+K*.76);
				if(Farm || Fen)
				{
					// Leave the first hook in the store alcove for drying peppers.
					if(!(Farm && S<0 && K==0))
					{
						const FRotator Hang(0,14+53*K,180);
						Place(Farm?TEXT("wheat"):TEXT("dandelion_01"),TEXT("Cone"),FVector(19,19,42),
							FTransform(Hang,At(-3.55,Y,2.29),FVector(.69)),5400);
						Beam({-3.55,Y,2.32},{-3.55,Y,2.13},.046,.058,Thread);
					}
				}
				else if(Bay && S>0)
				{
					// The pilot's wheel hangs by its hub between the shelf braces.
					if(K==1)
					{
						auto Wheel=[&](int I,double Radius)
						{
							const double A=I*UE_TWO_PI/24.;
							return FVector(-3.47,Y+Radius*cos(A),1.754+Radius*sin(A));
						};
						Beam({-3.84,Y,1.754},{-3.35,Y,1.754},.15,.15,Thread);
						for(int I=0;I<24;++I)
						{
							Beam(Wheel(I,.414),Wheel(I+1,.414),.076,.068,Oak);
							if(I%3==0)
							{
								Beam(Wheel(I,0.),Wheel(I,.542),.043,.043,Fir);
								Beam(Wheel(I,.443),Wheel(I,.477),.056,.056,Thread);
							}
						}
					}
				}
				else if(Snow && S>0)
				{
					// Bent ash snowshoes hung in pairs by their tails.
					if(K!=1) for(double Offset:{-.18,.18})
					{
						const double C=Y+Offset;
						auto Frame=[&](int I)
						{
							const double A=I*UE_TWO_PI/16.;
							return FVector(-3.52,C+.154*cos(A)*(1.-.3*sin(A)),1.73+.398*sin(A));
						};
						for(int I=0;I<16;++I) Beam(Frame(I),Frame(I+1),.027,.027,Fir);
						for(int I=-3;I<=3;++I) Beam(Frame(I),Frame(8-I),.012,.015,Thread);
						for(int I=2;I<=6;++I) Beam(Frame(I),Frame(-I),.012,.013,Thread);
						Beam(Frame(4),{-3.52,C,2.32},.034,.035,Fir);
						Beam({-3.49,C-.145,1.64},{-3.49,C+.145,1.64},.056,.069,Oak);
					}
				}
				else if(River || Bay)
				{
					Beam({-3.52,Y-.22,1.38},{-3.52,Y+.22,2.31},.045,.065,Oak);
					Beam({-3.51,Y-.24,1.34},{-3.51,Y-.09,1.65},.145,.058,Dye);
				}
				else
				{
					Beam({-3.51,Y,1.37},{-3.51,Y,2.29},.046,.054,Oak);
					Beam({-3.51,Y-.18,2.1},{-3.51,Y+.18,2.1},.105,.14,Metal);
				}
				Furnish(K==0?TEXT("sack"):TEXT("@wooden_bucket_01"),-3.66,Y,2.39,29*K,.49);
			}
		}
		// A slatted return divides the store alcove from the hearth.
		for(int K=0;K<6;++K)
		{
			const double X=-3.76+K*.226;
			Beam({X,-2.06,.01},{X,-2.06,1.89-.085*K},.085,.193,K%2?Fir:Oak);
		}
		Beam({-3.84,-2.06,1.94},{-2.48,-2.06,1.43},.15,.102,Oak);
		Beam({-2.49,-2.06,.02},{-2.49,-2.06,1.56},.16,.16,Oak);
		// Turn the granary spit parallel to the mantel so the rear fork
		// no longer passes through the chimney.
		if(auto* Spit=Furnish(TEXT("cook_fire"),Farm?-2.33:-2.41,0,Farm?.082:.02,Farm?90:33,.79))
			Spit->ComponentTags.Add(TEXT("DBIndoorSpit"));
		for(double S:{-1.,1.})
			Furnish(TEXT("@wooden_bucket_01"),-3.04,1.47*S,.03,28,.97);
		StreetLight(At(4.65,0,2.48));
		Box(-.41,2.92,.71,{3.28,1.09,.14},Oak);
		Beam({-1.72,1.97,.46},{.9,1.97,.46},.41,.108,Fir);
		for(double X:{-1.45,.63}) Beam({X,1.97,.02},{X,1.97,.44},.32,.12,Oak);
		for(double X:{-1.82,1.}) for(double Y:{2.52,3.32})
			Beam({X,Y,.02},{X,Y,.76},.14,.14,Oak);
		for(double H:{.38,1.32,2.26})
			Beam({-2.4,-3.82,H},{2.55,-3.82,H},.72,.11,Oak);
		for(double X:{-2.43,2.58}) Beam({X,-3.81,0},{X,-3.81,2.69},.58,.13,Oak);
		for(int J=0;J<5;++J)
		{
			Furnish(J%2 ? TEXT("@wicker_basket_01") : TEXT("sack"),-1.93+J*.94,-3.82,.45,24*J,.57);
			Furnish(J%2 ? TEXT("@wooden_bucket_01") : TEXT("crate"),-1.93+J*.94,-3.81,1.38,11*J,.54);
		}
		Furnish(TEXT("@wooden_lantern_01"),.75,2.92,.86,4,.89);
		Furnish(TEXT("@wicker_basket_01"),-.7,2.86,.86,28,1.1);
		Furnish(Smith ? TEXT("anvil") : Farm ? TEXT("sack") : TEXT("@wooden_barrels_01"),-2.93,-2.67,.02,10,1.,true);
		Furnish(Smith || Snow ? TEXT("weapon_rack") : TEXT("barrel"),-3.16,2.73,.02,-90,1.,true);
		Furnish(Fen ? TEXT("tub") : TEXT("crate"),1.76,-2.77,.02,11,.94,true);
		Furnish(Farm ? TEXT("sack") : TEXT("barrel"),4.8,-3.63,-.24,39,.92,true);
		Furnish(TEXT("@wicker_basket_01"),4.7,3.09,-.24,12,1.36);
		// Local trades use the existing tabletop. Small props share the framing
		// batches and never participate in camera or movement traces.
		if(River || Farm)
		{
			// Open fare book or grain ledger, ruled pages, ribbon and inkwell.
			const double X=Farm ? .02:-1.44;
			const TCHAR* Paper=TEXT("Trial/Wardrobe/M_Tide_white");
			Beam({X-.31,2.74,.873},{X+.31,2.74,.873},.443,.039,Dye);
			for(double S:{-1.,1.})
			{
				Beam({X+.009*S,2.74,.905},{X+.286*S,2.74,.905},.412,.036,Paper);
				for(int I=0;I<7;++I)
				{
					const double Y=2.61+I*.044;
					Beam({X+.039*S,Y,.925},{X+(.17+.023*(I%4))*S,Y,.925},.009,.003,Metal);
				}
			}
			Beam({X,2.86,.924},{X,2.43,.924},.017,.006,Dye);
			Beam({X+.31,3.12,.859},{X+.31,3.12,.96},.096,.096,Metal);
			Beam({X+.31,3.12,.954},{X+.39,3.14,1.17},.018,.018,Thread);
			Beam({X+.351,3.13,1.07},{X+.399,3.14,1.19},.022,.038,Paper);
			if(River)
			{
				// Counting frame with the beads grouped at different subtotals.
				for(double S:{-1.,1.})
				{
					Beam({-1.44+.36*S,3.27,.85},{-1.44+.36*S,3.27,1.39},.048,.048,Oak);
					Beam({-1.84,3.27,1.12+.24*S},{-1.04,3.27,1.12+.24*S},.072,.049,Fir);
				}
				for(int J=0;J<5;++J)
				{
					const double H=.95+.083*J;
					Beam({-1.8,3.27,H},{-1.08,3.27,H},.014,.014,Metal);
					for(int I=0;I<7;++I)
					{
						const double B=-1.75+I*.058+(I<(J*3)%7 ? 0.:.256);
						Beam({B,3.27,H},{B+.047,3.27,H},.065,.065,J%2?Thread:Dye);
					}
				}
			}
		}
		else if(Smith)
		{
			// Overlapping flat stock and a heavy set of open forge tongs.
			for(int J=0;J<3;++J) for(int I=0;I<3-J;++I)
			{
				const double Y=3.03+.137*I+.068*J,H=.895+.084*J;
				Beam({-1.93+.04*I,Y,H},{-1.26-.05*J,Y,H},.127,.081,Metal);
			}
			for(double S:{-1.,1.})
			{
				const double H=.87+.027*(S+1.)*.5;
				Beam({-1.12,2.63+.113*S,H},{-1.74,2.63-.061*S,H},.03,.028,Metal);
				Beam({-1.74,2.63-.061*S,H},{-1.84,2.63-.023*S,H},.045,.041,Metal);
			}
			Beam({-1.52,2.63,.854},{-1.52,2.63,.923},.059,.059,Thread);
		}
		else if(Fen)
		{
			// A stepped apothecary rack with labelled and stoppered jars.
			for(int J=0;J<2;++J)
			{
				const double Y=2.79+.32*J,H=.95+.148*J;
				Beam({-1.95,Y,(H+.85)*.5},{-1.02,Y,(H+.85)*.5},.285,H-.85,Oak);
				for(int I=0;I<4;++I)
				{
					const double X=-1.83+.223*I,T=H+.16+.036*((I+J)%3);
					const TCHAR* Glaze=(I+J)%2 ? Dye : TEXT("Trial/Wardrobe/M_Tide_navy");
					Beam({X,Y,H},{X,Y,T},.144,.144,Glaze);
					Beam({X,Y,T},{X,Y,T+.052},.073,.073,Glaze);
					Beam({X,Y,T+.052},{X,Y,T+.095},.082,.082,Fir);
					Beam({X-.046,Y-.074,H+.09},{X+.046,Y-.074,H+.09},.009,.058,Thread);
				}
			}
		}
		if(Farm)
		{
			// Narrow, uneven joints between flagstones. The underlying step
			// stays a single continuous surface for the movement probes.
			const double Joint[]={-1.62,-1.08,-.51,.18,.81,1.24,1.62};
			for(int K=0;K<6;++K)
			{
				const double Height=-.161+.003*(K%3);
				const double Width=.916+.014*(K%3);
				Beam({4.588,Joint[K]+.007,Height},{4.588,Joint[K+1]-.007,Height},Width,.079,Stone);
			}
			// Keep the threshold and both sides of the sheep gate open.
			// Two shutter boxes sit just below the sills, with iron end straps.
			FRandomStream Harvest(13297);
			for(double S:{-1.,1.})
			{
				const double Y=S*2.93;
				// Splash course and projecting drip ledge below the plaster.
				Beam({4.115,S*1.43,-.045},{4.115,S*4.2,-.045},.162,.42,Brick);
				Beam({4.14,S*1.43,.184},{4.14,S*4.2,.184},.195,.065,Stone);
				Beam({4.17,S*1.32,-.13},{4.17,S*1.32,.29},.29,.23,Stone);
				Beam({4.17,S*1.32,.29},{4.17,S*1.32,.355},.323,.267,Stone);
				Beam({4.31,Y-.81,.88},{4.31,Y+.81,.88},.36,.23,Oak);
				Beam({4.32,Y-.84,.99},{4.32,Y+.84,.99},.41,.05,Fir);
				for(double T:{-1.,1.})
				{
					Beam({4.51,Y+.61*T,.76},{4.51,Y+.61*T,1.03},.043,.024,Metal);
					Beam({4.14,Y+.61*T,.5},{4.46,Y+.61*T,.79},.072,.072,Fir);
				}
				for(int K=0;K<12;++K)
				{
					const FVector Root=At(4.395,Y-.72+.13*K,1.011);
					const float Size=Harvest.FRandRange(.56f,.93f);
					Place(K%3 ? TEXT("dandelion_01") : TEXT("fern_02"),TEXT("Cone"),FVector(26,26,29),
						FTransform(FRotator(0,137*K,0),Root,FVector(Size)),4200);
				}
			}
			// A rake and a three-tined pitchfork lean against the plaster.
			Beam({4.17,3.89,1.19},{4.47,3.89,1.19},.075,.076,Oak);
			for(double Y:{3.79,4.06})
			{
				const bool Fork=Y>4.;
				const double End=Fork ? 1.42 : 1.31;
				Beam({4.63,Y-.13,-.24},{4.32,Y,End},.038,.039,Oak);
				Beam({4.34,Y-.012,End-.16},{4.32,Y,End},.052,.052,Metal);
				const double Span=Fork ? .116 : .214;
				Beam({4.32,Y-Span,End},{4.32,Y+Span,End},.035,.035,Fork ? Metal : Fir);
				const int Teeth=Fork ? 1 : 4;
				for(int K=-Teeth;K<=Teeth;++K)
					Beam({4.32,Y+Span*K/Teeth,End},{Fork ? 4.28 : 4.46,Y+Span*K/Teeth,End+(Fork ? .33 : .03)},.016,.016,Metal);
			}
			Furnish(TEXT("@wooden_bucket_01"),5.07,3.95,-.24,19,1.19);
			Furnish(TEXT("barrel"),4.72,-4.31,-.24,12,.98);

			// Lobed winter squash, pale gourds and their curved stems share one
			// section across the orchard, the kitchen beds and the grain store.
			TArray<FVector> Points,LeafNormals;
			TArray<int32> Faces;
			TArray<FColor> Skin;
			// Marigolds and oxeye daisies rise above the box rims. Keep their
			// petals in the same short-range mesh as the squash and peppers.
			FRandomStream Blooms(9915);
			for(double S:{-1.,1.}) for(int J=0;J<15;++J)
			{
				const double Y=S*2.93-.72+J*.101+Blooms.FRandRange(-.028f,.028f);
				const FVector Root=At(4.39,Y,1.01)-Centre;
				const FVector Tip=Root+FVector(Blooms.FRandRange(4,25),Blooms.FRandRange(-8,8),Blooms.FRandRange(16,38));
				const FVector Facing=FVector(1.,Blooms.FRandRange(-.74f,.74f),Blooms.FRandRange(.25f,1.f)).GetSafeNormal();
				const FVector Right=(FVector::UpVector^Facing).GetSafeNormal();
				const FVector Up=Facing^Right;
				const double Size=Blooms.FRandRange(3.4f,5.3f);
				const bool White=(J+(S>0?1:0))%3==0;
				const FColor Petal=White?FColor(244,216,163):FColor(224,83,7);
				const int Base=Points.Num();
				Points.Append({Root-Right*.54,Root+Right*.54,Tip-Right*.42,Tip+Right*.42});
				Faces.Append({Base,Base+2,Base+1,Base+1,Base+2,Base+3});
				for(int K=0;K<4;++K)
				{
					LeafNormals.Add(Facing);
					Skin.Emplace(34,66,9);
				}
				const int Count=White?10:8;
				for(int K=0;K<Count;++K)
				{
					const double A=K*UE_TWO_PI/Count+J;
					const FVector Ray=Right*cos(A)+Up*sin(A),Wing=Up*cos(A)-Right*sin(A);
					const FVector Edge=Tip+Ray*Size+Facing*(Size*.18);
					const int I=Points.Num();
					Points.Append({Tip+Facing*.65,Tip+Ray*(Size*.25)-Wing*.69,Tip+Ray*(Size*.25)+Wing*.69,
						Edge-Wing*(Size*.23),Edge+Wing*(Size*.23)});
					Faces.Append({I,I+2,I+1,I+1,I+2,I+3,I+2,I+4,I+3});
					for(int L=0;L<5;++L)
					{
						LeafNormals.Add(L<3 ? Facing:(Facing-Ray*.24).GetSafeNormal());
						Skin.Add(L==0 ? FColor(211,125,9):Petal);
					}
				}
			}
			// The grain merchant's weighing station sits at the far end of the
			// existing table. The yoke tips towards the pan holding the weights.
			const FVector Pivot(-1.43,2.91,1.64);
			const FVector Arm(.164,.341,.036);
			Beam({-1.66,2.91,.889},{-1.2,2.91,.889},.245,.075,Fir);
			Beam({-1.43,2.91,.91},Pivot+FVector(0,0,.09),.052,.052,Thread);
			Beam(Pivot-Arm,Pivot+Arm,.038,.04,Thread);
			Beam(Pivot+FVector(.038,0,0),Pivot+FVector(.038,0,-.17),.015,.015,Metal);
			for(double S:{-1.,1.})
			{
				const FVector Hook=Pivot+S*Arm;
				const FVector Pan=Hook-FVector(0,0,.48);
				const int Start=Points.Num();
				for(int J=0;J<18;++J)
				{
					const double A=J*UE_TWO_PI/18.;
					const FVector Dir(cos(A),sin(A),0);
					const FVector Lip=Pan+.165*Dir;
					if(J%6==0) Beam(Hook,Lip,.009,.009,Thread);
					for(int K=0;K<3;++K)
					{
						const FVector P=K==0?Lip:Pan+(K==1?.102:0.)*Dir-FVector(0,0,.059);
						Points.Add(At(P.X,P.Y,P.Z)-Centre);
						LeafNormals.Add((FVector::UpVector-(K==0?.9:0.)*Dir).GetSafeNormal());
						Skin.Add(K==0?FColor(231,176,86):FColor(155,94,37));
					}
					const int I=Start+J*3,N=Start+((J+1)%18)*3;
					Faces.Append({I,I+1,N,N,I+1,N+1,I+1,I+2,N+1});
				}
				if(S<0) Beam(Pan-FVector(0,0,.054),Pan+FVector(0,0,.052),.115,.115,Metal);
			}
			// Shaded bunches of peppers dry along the outer shutter edges
			// and in the store alcove. Reuse the produce section for their skins.
			for(int J=0;J<5;++J)
			{
				const FVector Peg=J<2?FVector(4.44,J?3.54:-3.54,2.56):FVector(-3.38,-1.3-.26*(J-2),2.35);
				const double Length=.69+.14*(J%3);
				Beam(Peg-FVector(.34,0,0),Peg,.034,.034,Oak);
				Beam(Peg,Peg-FVector(0,0,Length),.016,.016,Thread);
				for(int K=0;K<11;++K)
				{
					const double A=J+K*2.4;
					const FVector Out(cos(A),sin(A),0),Across(-sin(A),cos(A),0);
					const FVector Base=Peg-FVector(0,0,.08+K*(Length-.08)/10.);
					const int Start=Points.Num();
					const FColor Red=K%3?FColor(177,29,12):FColor(224,72,14);
					for(int R=0;R<5;++R) for(int T=0;T<7;++T)
					{
						const double B=T*UE_TWO_PI/7.;
						const FVector Dir=cos(B)*Out+sin(B)*Across;
						const double Radius=R==0?.01:R==1?.046:R==2?.037:R==3?.019:.002;
						const FVector P=Base+Dir*Radius+Out*(.048*R-.005*R*R)-FVector(0,0,.047*R);
						Points.Add(At(P.X,P.Y,P.Z)-Centre);
						LeafNormals.Add((Dir+FVector(0,0,R==0?.8:-.19)).GetSafeNormal());
						Skin.Add(R==0?FColor(75,88,22):Red);
						if(R==4) continue;
						const int I=Start+7*R+T,N=Start+7*R+(T+1)%7;
						Faces.Append({I,N,I+7,N,N+7,I+7});
					}
				}
			}
			auto Squash=[&](FVector Bottom,double Radius,int Sort)
			{
				const double H=Radius*(Sort==1 ? 1.13 : .74);
				const FVector Heart=Bottom-Centre+FVector(0,0,H*.93);
				const FColor Rind=Sort==0 ? FColor(182,51,6) : Sort==1 ? FColor(178,130,48) : FColor(48,68,19);
				const int Start=Points.Num();
				for(int Ring=0;Ring<=10;++Ring) for(int K=0;K<32;++K)
				{
					const double A=K*UE_TWO_PI/32.,B=(Ring-5)*PI*.1;
					const double Furrow=.93+.072*cos(A*8.);
					const double Spread=Radius*Furrow*cos(B);
					const FVector Radial(cos(A),sin(A),0);
					Points.Add(Heart+Radial*Spread+FVector(0,0,H*sin(B)*(1.-.2*FMath::Pow(sin(B),8.))));
					LeafNormals.Add((Radial*cos(B)+FVector(0,0,sin(B))+
						FVector(-sin(A),cos(A),0)*(.48*sin(8.*A)*cos(B))).GetSafeNormal());
					const double Shade=Furrow*(.66+.034*Ring);
					Skin.Emplace(uint8(Rind.R*Shade),uint8(Rind.G*Shade),uint8(Rind.B*Shade),255);
					if(Ring==10) continue;
					const int A0=Start+32*Ring+K,A1=Start+32*Ring+(K+1)%32;
					Faces.Append({A0,A0+32,A1,A1,A0+32,A1+32});
				}
				const FVector Tip=Centre+Heart+FVector(0,0,H*.8);
				Trim(Tip,Tip+FVector(2,-2,Radius*.36),Radius*.0016,Radius*.0016,Fir);
			};
			for(int K=0;K<6;++K)
			{
				const double R=K==1 ? 22. : Harvest.FRandRange(11,17);
				Squash(At(4.76+.37*(K/3),-2.15-.399*(K%3),-.24),R,K%3);
			}
			for(int K=0;K<12;++K)
			{
				const FVector Stem=Soil(-30.27+K*.775,-12.+Harvest.FRandRange(-.18f,.18f));
				Squash(Stem+FVector(0,0,10),Harvest.FRandRange(16,26),K%3);
			}
			for(int K=0;K<5;++K)
				Squash(Soil(-23.9+.43*K,4.64+Harvest.FRandRange(-.19f,.09f)),Harvest.FRandRange(14,22),K%3);
			auto* Produce=NewObject<UProceduralMeshComponent>(this);
			Produce->SetupAttachment(RootComponent);
			Produce->SetRelativeLocation(Centre);
			Produce->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Produce->SetCullDistance(5700);
			Produce->CreateMeshSection(0,Points,Faces,LeafNormals,TArray<FVector2D>(),Skin,TArray<FProcMeshTangent>(),false);
			Produce->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Produce->RegisterComponent();
			// A short orchard windbreak on the far side of the paddock.
			for(int K=0;K<6;++K)
			{
				const double X=-42.+K*6.1;
				const FVector Root=Soil(X,27.3+Harvest.FRandRange(-.7f,1.6f));
				const float Size=Harvest.FRandRange(.32f,.55f);
				Place(K%2 ? TEXT("oak1") : TEXT("oak0"),TEXT("Cone"),FVector(460,460,780),
					FTransform(FRotator(0,127*K,0),Root-FVector(0,0,12),FVector(Size,Size,Size*.84)),13300);
				AddTree(Root,Size*62.f);
			}
		}

		// Pastures on the town side of the fields. Leave an opening facing
		// the road, wide enough for the shepherd and two animals abreast.
		if(Farm || Snow)
		{
			const double X=Farm ? -27. : -31., Y=Farm ? 14. : -13.;
			const double W=Farm ? 12. : 9., HalfDepth=Farm ? 9. : 7.5;
			FRandomStream Meadow(Farm ? 66231 : 89124);
			auto Fence=[&](double A,double B,double C,double D,int Count,bool Gate)
			{
				FVector Last=Soil(A,B);
				for(int K=0;K<=Count;++K)
				{
					const double T=double(K)/Count;
					const FVector P=Soil(A+(C-A)*T,B+(D-B)*T);
					if(K<Count)
					{
						const bool Jamb=Gate && (K==Count/2 || K==Count/2+1);
						const double Height=Jamb ? 144. : Meadow.FRandRange(107,128);
						const double Gauge=Jamb ? .22 : .158;
						const FVector Cap=P+FVector(0,0,Height);
						Trim(P-FVector(0,0,15),Cap,Gauge,Gauge,Oak);
						Trim(Cap-FVector(0,0,4),Cap,Gauge+.035,Gauge+.035,Snow ? Lime : Fir);
						for(double Level:{38.,82.})
							Trim(P+FVector(0,0,Level),P+FVector(0,0,Level+4.),Gauge+.013,Gauge+.013,Metal);
					}
					if(K>0 && !(Gate && K==Count/2+1))
					{
						const FVector L=P-Last;
						if(K==1 || K==Count || (Gate && (K==Count/2 || K==Count/2+2)))
						{
							const FVector Offset=FVector(-L.Y,L.X,0).GetSafeNormal()*9.;
							Trim(Last+Offset+FVector(0,0,K<=Count/2 ? 32. : 92.),
								P+Offset+FVector(0,0,K<=Count/2 ? 92. : 32.),.066,.123,Fir);
						}
						Trim(Last+FVector(0,0,39),P+FVector(0,0,39),.09,.15,Fir);
						Landmark(TEXT("Cube"),(P+Last)*.5+FVector(0,0,69),L.Rotation().Yaw,
							FVector(L.Size()*.01,.12,.24),true,Oak,L.Rotation().Pitch);
					}
					Last=P;
				}
			};
			Fence(X-W,Y-HalfDepth,X+W,Y-HalfDepth,9,Farm);
			Fence(X+W,Y-HalfDepth,X+W,Y+HalfDepth,7,false);
			Fence(X+W,Y+HalfDepth,X-W,Y+HalfDepth,9,Snow);
			Fence(X-W,Y+HalfDepth,X-W,Y-HalfDepth,7,false);
			const double Far=Y+(Farm ? 1. : -1.)*(HalfDepth-1.3);
			Landmark(TEXT("tub"),Soil(X+W-2.,Far),18,FVector(1.25),false);
			Landmark(TEXT("cart"),Soil(X-W+2.9,Far),13,FVector(.81),false);
			for(int J=0;J<3;++J) Landmark(TEXT("sack"),Soil(X-W+5.+J*.68,Far),41*J,FVector(.8),false);

			// A raised hay rack below a pitched rain shelter. Keep all posts on
			// the back rail, beyond the flock's roaming rectangle.
			const FVector Rack=Soil(X+1.,Far);
			for(double S:{-1.,1.})
			{
				for(double D:{-1.,1.})
				{
					const FVector Foot=Rack+FVector(S*210,D*59,0);
					Trim(Foot-FVector(0,0,29),Foot+FVector(0,0,221),.137,.137,Oak);
					Trim(Foot+FVector(0,0,156),Foot+FVector(-S*53,0,211),.10,.107,Fir);
					Trim(Rack+FVector(S*145,D*19,3),Rack+FVector(S*145,D*19,54),.116,.116,Oak);
				}
				Trim(Rack+FVector(-222,S*59,211),Rack+FVector(222,S*59,211),.18,.154,Oak);
				Trim(Rack+FVector(0,0,259),Rack+FVector(0,S*98,196),4.86,.124,Snow ? Slate : Fir);
				Trim(Rack+FVector(-161,S*42,88),Rack+FVector(161,S*42,88),.079,.104,Oak);
				for(int J=-8;J<=8;++J)
					Trim(Rack+FVector(19.*J,S*18,35),Rack+FVector(19.*J,S*43,91),.057,.063,Fir);
			}
			Trim(Rack+FVector(-248,0,265),Rack+FVector(248,0,265),.17,.14,Oak);
			Trim(Rack+FVector(-162,0,39),Rack+FVector(162,0,39),.48,.156,Oak);
			if(Farm)
			{
				// Lap the weatherboards over the roof skin and cap the exposed
				// gables. Leave a gap above the slatted windbreak for ventilation.
				for(double S:{-1.,1.})
				{
					for(int K=0;K<6;++K)
					{
						const double D=9.+K*16.5;
						Trim(Rack+FVector(-245,S*D,267.-.643*D),Rack+FVector(245,S*D,267.-.643*D),
							.181,.074,K%3?Fir:Oak);
					}
					for(double D:{-1.,1.})
					{
						Trim(Rack+FVector(245*S,0,265),Rack+FVector(245*S,103*D,198),.096,.16,Oak);
						const FVector Foot=Rack+FVector(S*210,D*59,0);
						for(double H:{23.,174.}) Trim(Foot+FVector(0,0,H),Foot+FVector(0,0,H+7),.157,.157,Metal);
					}
					Trim(Rack+FVector(210*S,-65,210),Rack+FVector(210*S,65,210),.13,.104,Oak);
					Trim(Rack+FVector(210*S,0,207),Rack+FVector(210*S,0,261),.094,.092,Oak);
					Trim(Rack+FVector(203*S,67,28),Rack+FVector(0,67,167),.09,.126,Oak);
				}
				for(int K=0;K<8;++K)
				{
					const double H=23.+19.*K;
					Trim(Rack+FVector(-211,76,H),Rack+FVector(211,76,H),.065,.178,K%3 ? Fir:Oak);
				}
				// A hooked shepherd's crook, a pail and a post-mounted lamp.
				const FVector Hook=Rack+FVector(-202,-75,163);
				Trim(Rack+FVector(-177,-91,-3),Hook,.039,.039,Oak);
				for(int K=0;K<9;++K)
				{
					auto Bend=[&](double T){return Hook+FVector(12.*(FMath::Cos(T)-1.),0,12.*FMath::Sin(T));};
					Trim(Bend(K*.41),Bend((K+1)*.41),.036,.036,Oak);
				}
				Landmark(TEXT("@wooden_bucket_01"),Soil(X-1.56,Far-.81),37,FVector(1.15),false);
				Trim(Rack+FVector(210,-57,152),Rack+FVector(210,-97,152),.073,.077,Oak);
				Trim(Rack+FVector(210,-63,125),Rack+FVector(210,-92,152),.052,.056,Oak);
				Landmark(TEXT("@wooden_lantern_01"),Rack+FVector(210,-82,156),15,FVector(.85),false);
				StreetLight(Rack+FVector(210,-105,174));
				StreetLights.Last()->SetAttenuationRadius(485.f);

				// A coiled lead hangs on the pasture side of a solid fence post,
				// well away from the unobstructed gate between posts 4 and 5.
				const FVector Peg=Soil(X-W+2.*W*6./9.,Y-HalfDepth)+FVector(0,-16,99);
				Trim(Peg+FVector(0,18,0),Peg-FVector(0,9,0),.053,.053,Oak);
				for(int K=0;K<3;++K)
				{
					auto Loop=[&](double A)
					{
						return Peg+FVector((13.+K)*FMath::Sin(A)+K*1.3,-K*2.4,(21.+K)*(FMath::Cos(A)-1.)+3.3);
					};
					for(int J=0;J<15;++J)
						Trim(Loop(J*UE_TWO_PI/15.),Loop((J+1)*UE_TWO_PI/15.),.023,.023,Thread);
				}
			}

			// One wind-driven section per pasture. Bind the straw by the roots
			// in small fans, with flattened litter beside the feeder and gate.
			const FVector Origin=Soil(X,Y);
			TArray<FVector> Straw,Normals;
			TArray<FColor> Colours;
			TArray<int32> Triangles;
			auto Stem=[&](FVector Base,FVector Bend,FVector Cross,double Rise,FColor Colour)
			{
				Base-=Origin;
				const int J=Straw.Num();
				const FVector Knee=Base+Bend*.23+FVector(0,0,Rise*.61);
				Straw.Append({Base-Cross,Base+Cross,Knee-Cross*.72,Knee+Cross*.72,Base+Bend+FVector(0,0,Rise)});
				Triangles.Append({J,J+2,J+1,J+1,J+2,J+3,J+2,J+4,J+3});
				const FVector Normal=(FVector::UpVector*2.-Bend.GetSafeNormal()).GetSafeNormal();
				for(int K=0;K<5;++K)
				{
					Normals.Add(Normal);
					const double Shade=K<2 ? .28 : K<4 ? .72 : 1.;
					Colours.Emplace(uint8(Shade*Colour.R),uint8(Shade*Colour.G),uint8(Shade*Colour.B),255);
				}
			};
			auto Hay=[&]()
			{
				const double K=Meadow.FRandRange(.56f,1.f);
				return FColor(uint8(195*K),uint8(135*K),uint8(49*K));
			};
			if(Farm)
			{
				// Tied sheaves along the back rail. Each bundle pinches at the
				// binding and fans back out above it, with uneven golden ears.
				FRandomStream Stooks(4429);
				for(int J=0;J<5;++J)
				{
					const FVector Foot=Soil(X+4.22+.77*J,Far+(J%2?.43:-.26));
					const double H=Stooks.FRandRange(83,115);
					const FVector Waist=Foot+FVector(-12+5*J,0,H);
					for(int K=0;K<120;++K)
					{
						const double A=K*2.4;
						const FVector Fan(cos(A),sin(A),0),Across(-sin(A),cos(A),0);
						const double R=Stooks.FRandRange(.3f,1.f);
						const FVector Root=Foot+Fan*(R*49.)-FVector(0,0,3);
						const FVector Neck=Waist+Fan*(R*12.);
						const FVector Tip=Neck+Fan*(R*21.)+FVector(4,0,Stooks.FRandRange(43,73));
						const FColor Tint=K%3?FColor(167,102,28):FColor(219,152,58);
						Stem(Root,FVector(Neck.X-Root.X,Neck.Y-Root.Y,0),Across*3.,H+11,Tint);
						Stem(Neck-FVector(0,0,9),Fan*(R*21.)+FVector(4,0,0),Across*1.95,Tip.Z-Neck.Z+9,Tint);
					}
					for(int K=0;K<9;++K)
					{
						auto Tie=[&](double A){return Waist+FVector(15.*cos(A),15.*sin(A),0);};
						Trim(Tie(K*UE_TWO_PI/9.),Tie((K+1)*UE_TWO_PI/9.),.027,.065,Oak);
					}
				}
			}
			for(int I=0;I<540;++I)
			{
				const double U=Meadow.FRandRange(-150,150),V=Meadow.FRandRange(-21,21);
				const FVector Root=Rack+FVector(U,V,46);
				const double Rise=Meadow.FRandRange(48,77)-.032*FMath::Abs(U)-.48*FMath::Abs(V);
				const FVector Fall(Meadow.FRandRange(-22,22),V*1.32,0);
				Stem(Root,Fall,FVector(2.2,.81,0),Rise,Hay());
				if(I%3==0)
				{
					FVector Loose=Rack+FVector(U,V*3.9,0);
					Loose.Z=Elevation(Loose.X,Loose.Y)+2;
					Stem(Loose,Fall,FVector(1.12,.74,0),Meadow.FRandRange(1,7),Hay());
				}
			}
			for(int I=0;I<460;++I)
			{
				const double U=Meadow.FRandRange(-1,1),V=Meadow.FRandRange(-1,1);
				const double Edge=FMath::Max(FMath::Abs(U),FMath::Abs(V));
				const FVector Root=Soil(X+U*W,Y+V*HalfDepth);
				const double Patch=.5+.5*FMath::PerlinNoise2D(FVector2D(Root)*.003);
				if(Edge<.86 && Patch<.43) continue;
				const double Size=(Edge>.86 ? 1.18 : .61)*(.56+Patch);
				for(int J=0;J<10;++J)
				{
					const double A=Meadow.FRand()*UE_TWO_PI;
					const FVector Fan(cos(A),sin(A),0);
					FVector Base=Root+Fan*Meadow.FRandRange(1,17);
					Base.Z=Elevation(Base.X,Base.Y)-2.4;
					const FVector Bend=(Fan*Meadow.FRandRange(8,25)+FVector(8,5,0))*Size;
					const FColor Tint=J%3 || Snow ? Hay() : FColor(74,92,28);
					Stem(Base,Bend,FVector(-Fan.Y,Fan.X,0)*1.18,Meadow.FRandRange(17,42)*Size,Tint);
				}
			}
			auto* Forage=NewObject<UProceduralMeshComponent>(this);
			Forage->SetupAttachment(RootComponent);
			Forage->SetRelativeLocation(Origin);
			Forage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Forage->SetCastShadow(false);
			Forage->SetCullDistance(6700);
			Forage->CreateMeshSection(0,Straw,Triangles,Normals,TArray<FVector2D>(),Colours,TArray<FProcMeshTangent>(),false);
			Forage->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("World/M_Windgrass")));
			Forage->RegisterComponent();
		}
		if(Snow || Smith || Bay) { FinishFrame(); continue; }
		// Raised kitchen gardens with two rows of grain, greens and flowering
		// herbs. Follow the field elevation independently for each plant.
		const double GX=Farm ? -26. : -18.,GY=Farm ? -12. : 12.;
		const FVector Plot=Soil(GX,GY);
		Reserve(Plot,5.2,5.35);
		for(int I=0;I<5;++I)
		{
			const double Y=GY+2.12*(I-2);
			const FVector Bed=Soil(GX,Y);
			Landmark(TEXT("Cube"),Bed-FVector(0,0,10),0,FVector(9.6,1.39,.2),false,TEXT("farm_soil"));
			for(double S:{-1.,1.})
			{
				Trim(Bed+FVector(-488,S*72,6),Bed+FVector(488,S*72,6),.1,.21,Oak);
				Trim(Bed+FVector(482*S,-72,6),Bed+FVector(482*S,72,6),.1,.21,Oak);
			}
			for(int K=0;K<22;++K) for(int J=-1;J<=1;++J)
			{
				if(Farm && I==2 && J==0) continue;
				const double X=GX-4.47+K*.425+Orchard.FRandRange(-.065f,.065f);
				const FVector P=Soil(X,Y+.39*J+Orchard.FRandRange(-.08f,.08f))+FVector(0,0,6);
				const float Size=Orchard.FRandRange(.73f,1.18f);
				const TCHAR* Crop=I<2 ? TEXT("wheat") : I==2 ? TEXT("weed_plant_02") :
					I==3 ? TEXT("dandelion_01") : TEXT("nettle_plant");
				Place(Crop,TEXT("Cone"),FVector(30,30,50),
					FTransform(FRotator(0,Orchard.FRandRange(0,360),0),P,FVector(Size*(I<2 ? 1.1 : .68))),7500);
			}
		}
		Landmark(TEXT("@wooden_crate_02"),Soil(GX+5.72,GY+2.),12,FVector(1.),false);
		Landmark(TEXT("@wooden_bucket_01"),Soil(GX+5.71,GY+1.),-9,FVector(1.08),false);
		FinishFrame();
	}
}
