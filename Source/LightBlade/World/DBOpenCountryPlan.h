#pragma once

// Where the rocks, heather, field walls, standing stones and the hill watchtower
// of the open country go, and the shapes that are built from code. Plain C++
// without Unreal types, so the same code can be drawn and checked outside the
// game. Centimetres and degrees, Unreal's axes. DBOpenCountry.cpp turns the
// result into components.

#include <cmath>
#include <cstdint>
#include <vector>

namespace DBOpenCountry
{
	struct FPoint
	{
		double X=0.,Y=0.,Z=0.;
		FPoint operator+(const FPoint& B) const { return {X+B.X,Y+B.Y,Z+B.Z}; }
		FPoint operator-(const FPoint& B) const { return {X-B.X,Y-B.Y,Z-B.Z}; }
		FPoint operator*(double S) const { return {X*S,Y*S,Z*S}; }
		double Dot(const FPoint& B) const { return X*B.X+Y*B.Y+Z*B.Z; }
		FPoint Cross(const FPoint& B) const { return {Y*B.Z-Z*B.Y,Z*B.X-X*B.Z,X*B.Y-Y*B.X}; }
		double Size() const { return std::sqrt(Dot(*this)); }
		FPoint Unit() const { const double L=Size(); return L>1.e-9 ? *this*(1./L) : FPoint{0.,0.,1.}; }
	};

	// A fixed stream, so the land looks the same on every run and every machine.
	struct FDice
	{
		uint64_t State;
		explicit FDice(uint64_t Seed) : State(Seed*0x9E3779B97F4A7C15ull+0x632BE59BD9B4E019ull) {}
		double Roll()
		{
			uint64_t Z=(State+=0x9E3779B97F4A7C15ull);
			Z=(Z^(Z>>30))*0xBF58476D1CE4E5B9ull;
			Z=(Z^(Z>>27))*0x94D049BB133111EBull;
			return double((Z^(Z>>31))>>11)/9007199254740992.;
		}
		double Range(double A,double B) { return A+(B-A)*Roll(); }
		int Pick(int A,int B) { return A+int(Roll()*(B-A+1)*.999999); }
	};

	inline double Smooth(double A,double B,double X)
	{
		const double T=std::fmin(1.,std::fmax(0.,(X-A)/(B-A)));
		return T*T*(3.-2.*T);
	}

	// Soft value noise from 0 to 1 with one bump per unit.
	inline double Drift(double X,double Y,int Salt)
	{
		const double FX=std::floor(X),FY=std::floor(Y);
		auto Knot=[&](int A,int B)
		{
			const uint64_t Key=uint64_t(uint32_t(int(FX)+A))*73856093ull^uint64_t(uint32_t(int(FY)+B))*19349663ull^uint64_t(Salt)*83492791ull;
			return FDice(Key).Roll();
		};
		const double U=Smooth(0.,1.,X-FX),V=Smooth(0.,1.,Y-FY);
		return (Knot(0,0)*(1.-U)+Knot(1,0)*U)*(1.-V)+(Knot(0,1)*(1.-U)+Knot(1,1)*U)*V;
	}

	enum class EPiece : int { Erratic, SplitStone, Boulder, Menhir, Heather, RoseHeather, Yarrow, Bilberry, Blackthorn, Wheat, Count };

	// Rocks: Half is the half size to stretch the model to, before it is turned.
	// Plants: Half.X is the plain scale of the model.
	struct FPiece
	{
		EPiece Kind=EPiece::Boulder;
		FPoint Foot;                 // on the ground
		double Yaw=0.,Pitch=0.,Roll=0.;
		FPoint Half;
		double Sunk=0.;              // cm of it below the ground
		double Block=0.,Height=0.;   // radius and height that stop a walker, 0 for none
	};

	enum class ESurface : int { FieldStone, OldTimber, Timber, Masonry, Shingle, Count };

	// One mesh section per surface, positions relative to Origin.
	struct FShape
	{
		std::vector<FPoint> Points,Normals,Along;
		std::vector<double> U,V;
		std::vector<int> Faces;
	};
	struct FBuilt
	{
		FPoint Origin;
		double See=12000.;           // cull distance
		bool Shadow=true;
		FShape Shape[int(ESurface::Count)];
	};
	struct FStopper { FPoint At; double Radius,Height; };
	struct FLampPost { FPoint At; double Yaw; };

	struct FPlan
	{
		std::vector<FPiece> Pieces;
		std::vector<FBuilt> Built;
		std::vector<FStopper> Stoppers;
		std::vector<FLampPost> Lamps;
		FPoint Tower;
		bool bTower=false;
	};

	// ---- shapes ------------------------------------------------------------

	// Corners in order around the face, seen from outside. Same winding as the
	// carved timber in DBSanctuaries.cpp.
	inline void Face(FShape& S,const FPoint& A,const FPoint& B,const FPoint& C,const FPoint& D,double Grain,double SU=0.,double SV=0.)
	{
		const FPoint U=(B-A).Unit(),N=U.Cross(D-A).Unit(),W=N.Cross(U);
		const int I=int(S.Points.size());
		for(const FPoint& P:{A,B,C,D})
		{
			S.Points.push_back(P); S.Normals.push_back(N); S.Along.push_back(U);
			S.U.push_back(SU+(P-A).Dot(U)*Grain); S.V.push_back(SV+(P-A).Dot(W)*Grain);
		}
		for(int K:{0,2,1,0,3,2}) S.Faces.push_back(I+K);
	}

	// A squared or hand-split length of wood. Grain runs along it.
	inline void Beam(FShape& S,const FPoint& A,const FPoint& B,double Width,double Depth,FDice& Dice,double Taper=1.)
	{
		const FPoint Axis=(B-A).Unit();
		const FPoint Ref=std::fabs(Axis.Z)>.97 ? FPoint{1.,0.,0.} : FPoint{0.,0.,1.};
		const FPoint Side=Ref.Cross(Axis).Unit(),Up=Axis.Cross(Side);
		const FPoint P=Side*(Width*.5),Q=Up*(Depth*.5);
		const FPoint Ring[]={P*-1.-Q,P-Q,P+Q,Q-P};
		const double Shift=Dice.Roll();
		for(int K=0;K<4;++K)
		{
			const FPoint& M=Ring[K]; const FPoint& N=Ring[(K+1)%4];
			// Along the beam first, so the wood's grain follows it.
			const FPoint A0=A+M,A1=A+N,B0=B+M*Taper,B1=B+N*Taper;
			Face(S,B0,A0,A1,B1,.0032,Shift,K*.21+Shift);
		}
		Face(S,A+Ring[3],A+Ring[2],A+Ring[1],A+Ring[0],.0032,Shift);
		Face(S,B+Ring[0]*Taper,B+Ring[1]*Taper,B+Ring[2]*Taper,B+Ring[3]*Taper,.0032,Shift);
	}

	// A worn field stone: a box with its edges drawn in and its faces swollen,
	// so that a row of them reads as rounded stones with dark gaps between.
	inline void FieldStone(FShape& S,const FPoint& Centre,const FPoint& Ahead,const FPoint& Side,const FPoint& Up,
		double HX,double HY,double HZ,FDice& Dice)
	{
		constexpr int N=2;           // steps per edge
		const double Lump[6]={Dice.Range(-.13,.13),Dice.Range(-.13,.13),Dice.Range(-.13,.13),Dice.Range(-.1,.1),Dice.Range(-.1,.1),Dice.Range(-.1,.1)};
		const double SU=Dice.Roll(),SV=Dice.Roll();
		auto Skin=[&](double X,double Y,double Z)
		{
			// Between a box and an egg, then pushed about by three slow waves.
			const double R=std::pow(std::pow(std::fabs(X),3.4)+std::pow(std::fabs(Y),3.4)+std::pow(std::fabs(Z),3.4),-1./3.4);
			const double Wave=1.+Lump[0]*std::sin(2.3*Y+9.*Lump[3])+Lump[1]*std::sin(2.6*Z+9.*Lump[4])+Lump[2]*std::sin(2.1*X+9.*Lump[5]);
			return Ahead*(X*R*HX*Wave)+Side*(Y*R*HY*Wave)+Up*(Z*R*HZ*Wave);
		};
		for(int Axis=0;Axis<3;++Axis) for(int Sign=-1;Sign<=1;Sign+=2)
		{
			const int Base=int(S.Points.size());
			auto Spot=[&](double A,double B)
			{
				double C[3];
				C[Axis]=Sign; C[(Axis+1)%3]=A; C[(Axis+2)%3]=B*Sign;
				return Skin(C[0],C[1],C[2]);
			};
			for(int J=0;J<=N;++J) for(int I=0;I<=N;++I)
			{
				const double A=-1.+2.*I/N,B=-1.+2.*J/N,E=.04;
				const FPoint P=Spot(A,B);
				const FPoint DU=Spot(A+E,B)-Spot(A-E,B),DV=Spot(A,B+E)-Spot(A,B-E);
				S.Points.push_back(Centre+P);
				S.Normals.push_back(DU.Cross(DV).Unit());
				S.Along.push_back(DU.Unit());
				S.U.push_back(SU+(A+1.)*.09); S.V.push_back(SV+(B+1.)*.09);
			}
			for(int J=0;J<N;++J) for(int I=0;I<N;++I)
			{
				const int K=Base+J*(N+1)+I;
				for(int F:{K,K+N+2,K+1,K,K+N+1,K+N+2}) S.Faces.push_back(F);
			}
		}
	}

	// ---- layout ------------------------------------------------------------

	// Land must offer:
	//   double Elevation(double X,double Y) const
	//   bool   Open(double X,double Y,double Room) const    meadow or moor with nothing on it for Room cm around
	//   double Road(double X,double Y) const                 0 to 255
	//   double Dry(double X,double Y) const                  0 lush to 1 dry
	template<class TLand> struct TPlanner
	{
		const TLand& Land;
		FPlan Plan;
		explicit TPlanner(const TLand& InLand) : Land(InLand) {}

		FPoint Ground(double X,double Y) const { return {X,Y,Land.Elevation(X,Y)}; }
		double Steep(double X,double Y,double Reach) const
		{
			const double Z=Land.Elevation(X,Y);
			double Most=0.;
			for(int K=0;K<8;++K)
			{
				const double A=K*.785398;
				Most=std::fmax(Most,std::fabs(Land.Elevation(X+Reach*std::cos(A),Y+Reach*std::sin(A))-Z));
			}
			return Most/Reach;
		}

		void Rock(EPiece Kind,double X,double Y,double Radius,FDice& Dice,double Strike,double Flat,double Tilt)
		{
			FPiece R; R.Kind=Kind; R.Foot=Ground(X,Y);
			R.Yaw=Strike+Dice.Range(-24.,24.);
			R.Pitch=Dice.Range(-Tilt,Tilt);
			R.Roll=Dice.Range(-Tilt,Tilt);
			R.Half={Radius,Radius*Dice.Range(.58,.84),Radius*Flat};
			// Rocks lie in the ground, not on it.
			R.Sunk=R.Half.Z*Dice.Range(.62,.9)+Steep(X,Y,Radius)*Radius*.5;
			const double Shows=2.*R.Half.Z-R.Sunk;
			if(Shows>55. && Radius>60.) { R.Block=Radius*.72; R.Height=Shows; }
			Plan.Pieces.push_back(R);
		}

		void Plant(EPiece Kind,double X,double Y,double Scale,FDice& Dice)
		{
			FPiece P; P.Kind=Kind; P.Foot=Ground(X,Y);
			P.Yaw=Dice.Range(0.,360.);
			P.Half={Scale,Scale,Scale};
			P.Sunk=3.*Scale;
			Plan.Pieces.push_back(P);
		}

		// A stone set on end by people long ago, with packing stones at its foot.
		bool Stand(double X,double Y,double Tall,FDice& Dice,bool Ringed=true)
		{
			if(!Land.Open(X,Y,Tall*.3)) return false;
			FPiece M; M.Kind=EPiece::Menhir; M.Foot=Ground(X,Y);
			M.Yaw=Dice.Range(0.,360.);
			M.Pitch=Dice.Range(-7.,7.); M.Roll=Dice.Range(-6.,6.);
			const double Girth=Tall*Dice.Range(.19,.25);
			M.Half={Girth*1.15,Girth*.8,Tall*.5*1.16};
			M.Sunk=Tall*.16;
			M.Block=Girth*.98; M.Height=Tall;
			Plan.Pieces.push_back(M);
			if(!Ringed) return true;
			const int Packing=Dice.Pick(3,5);
			const double Turn=Dice.Range(0.,6.28);
			for(int K=0;K<Packing;++K)
			{
				const double A=Turn+K*6.2832/Packing+Dice.Range(-.5,.5),R=Girth*Dice.Range(1.15,2.);
				Rock(EPiece::Boulder,X+R*std::cos(A),Y+R*std::sin(A),Girth*Dice.Range(.35,.78),Dice,A*57.3,Dice.Range(.5,.85),20.);
			}
			for(int K=0;K<5;++K)
			{
				const double A=Dice.Range(0.,6.28),R=Girth*Dice.Range(1.5,3.6);
				Plant(K<3 ? EPiece::Heather : K<4 ? EPiece::Yarrow : EPiece::Bilberry,X+R*std::cos(A),Y+R*std::sin(A),Dice.Range(.9,1.5),Dice);
			}
			return true;
		}

		// One long seam of broken rock with smaller stone around it, heather in
		// its lee and a bush or two at the ends.
		void Outcrop(double X,double Y,double Size,FDice& Dice,bool Blooms)
		{
			const double Strike=Dice.Range(-32.,32.)+18.;
			const double C=std::cos(Strike*.0174533),S=std::sin(Strike*.0174533);
			auto Put=[&](EPiece Kind,double Along,double Across,double Radius,double Flat,double Tilt)
			{
				const double PX=X+C*Along-S*Across,PY=Y+S*Along+C*Across;
				if(Land.Open(PX,PY,Radius*.8)) Rock(Kind,PX,PY,Radius,Dice,Strike,Flat,Tilt);
			};
			Put(Dice.Roll()<.5 ? EPiece::Erratic : EPiece::SplitStone,0.,0.,Size,Dice.Range(.46,.66),9.);
			if(Size>120.) Put(EPiece::SplitStone,Size*Dice.Range(1.05,1.4),Size*Dice.Range(-.35,.35),Size*Dice.Range(.5,.72),Dice.Range(.42,.6),12.);
			const int Scree=Dice.Pick(4,7);
			for(int K=0;K<Scree;++K)
			{
				const double Way=K%2 ? 1. : -1.;
				Put(EPiece::Boulder,Way*Size*Dice.Range(.9,2.4),Size*Dice.Range(-1.1,1.1),Size*Dice.Range(.13,.36),Dice.Range(.45,.8),22.);
			}
			auto Grow=[&](EPiece Kind,double Along,double Across,double Scale)
			{
				const double PX=X+C*Along-S*Across,PY=Y+S*Along+C*Across;
				if(Land.Open(PX,PY,45.)) Plant(Kind,PX,PY,Scale,Dice);
			};
			const double Lee=Dice.Roll()<.5 ? -1. : 1.;
			const int Bushes=Dice.Pick(1,3);
			for(int K=0;K<Bushes;++K)
				Grow(Dice.Roll()<.55 ? EPiece::Blackthorn : EPiece::Bilberry,(K%2?-1.:1.)*Size*Dice.Range(.8,1.35),Lee*Size*Dice.Range(.35,.8),Dice.Range(.9,1.75));
			if(!Blooms) return;
			const int Patches=Dice.Pick(2,3);
			for(int P=0;P<Patches;++P)
			{
				const double PA=Size*Dice.Range(-1.6,1.6),PC=Lee*(Size*.75+Dice.Range(20.,170.));
				const EPiece Flower=Dice.Roll()<.62 ? EPiece::Heather : EPiece::RoseHeather;
				const int Count=Dice.Pick(3,5);
				for(int K=0;K<Count;++K)
				{
					const double A=Dice.Range(0.,6.28),R=95.*std::sqrt(Dice.Roll());
					Grow(Flower,PA+R*1.5*std::cos(A),PC+R*std::sin(A),Dice.Range(1.1,1.95));
				}
				if(Dice.Roll()<.45) Grow(EPiece::Yarrow,PA+Dice.Range(-160.,160.),PC+Lee*120.,Dice.Range(.8,1.2));
			}
		}

		// The whole open country. The step is wide; most of it stays plain grass.
		void Scatter()
		{
			constexpr double Step=4600.;
			constexpr int Reach=84;
			for(int J=-Reach;J<=Reach;++J) for(int I=-Reach;I<=Reach;++I)
			{
				FDice Dice(uint64_t(uint32_t(I+4096))<<20^uint64_t(uint32_t(J+4096)));
				const double X=(I+Dice.Range(-.42,.42))*Step,Y=(J+Dice.Range(-.42,.42))*Step;
				// Stony ridges and plain hollows, about 400 m from one to the next.
				const double Stony=.65*Drift(X/39000.,Y/39000.,11)+.35*Drift(X/12500.,Y/12500.,12);
				if(Dice.Roll()>Smooth(.3,.72,Stony)*.8) continue;
				if(!Land.Open(X,Y,260.) || Steep(X,Y,300.)>.62) continue;
				const double Dry=Land.Dry(X,Y);
				const double Size=Dice.Roll()<.17 ? Dice.Range(150.,235.) : Dice.Range(62.,140.);
				// Heather likes the drier ground.
				Outcrop(X,Y,Size,Dice,Dice.Roll()<.35+.5*Dry);
				if(Dice.Roll()<.035) Stand(X+Size*2.6,Y-Size*1.7,Dice.Range(230.,360.),Dice);
			}
		}

		// ---- fields ----------------------------------------------------------

		struct FFrame
		{
			FPoint Site; double C=1.,S=0.;
			FFrame(const FPoint& InSite,double Yaw) : Site(InSite),C(std::cos(Yaw*.01745329252)),S(std::sin(Yaw*.01745329252)) {}
			double X(double D,double W) const { return Site.X+C*D-S*W; }
			double Y(double D,double W) const { return Site.Y+S*D+C*W; }
		};

		bool Buildable(const FFrame& F,double D0,double W0,double D1,double W1) const
		{
			for(double T:{0.,.5,1.})
			{
				const double D=D0+(D1-D0)*T,W=W0+(W1-W0)*T;
				if(!Land.Open(F.X(D,W),F.Y(D,W),40.)) return false;
			}
			return true;
		}

		// Dry-stone wall, three to four courses and a row of cope stones on edge.
		void Wall(const FFrame& F,double D0,double W0,double D1,double W1,FDice& Dice)
		{
			if(!Buildable(F,D0,W0,D1,W1)) return;
			const double Length=std::hypot(D1-D0,W1-W0);
			FBuilt B;
			B.Origin=Ground(F.X((D0+D1)*.5,(W0+W1)*.5),F.Y((D0+D1)*.5,(W0+W1)*.5));
			B.See=12500.;
			FShape& S=B.Shape[int(ESurface::FieldStone)];
			const FPoint A=Ground(F.X(D0,W0),F.Y(D0,W0)),E=Ground(F.X(D1,W1),F.Y(D1,W1));
			const FPoint Way=FPoint{E.X-A.X,E.Y-A.Y,0.}.Unit(),Side{-Way.Y,Way.X,0.},Up{0.,0.,1.};
			const double Crest=Dice.Range(82.,96.);
			auto Foot=[&](double L)
			{
				return Ground(A.X+Way.X*L,A.Y+Way.Y*L)-B.Origin;
			};
			double Top=-16.;
			for(int Row=0;Top<Crest-22.;++Row)
			{
				const double Course=Dice.Range(21.,29.);
				const double Thick=52.-Row*6.;
				for(int Leaf=-1;Leaf<=1;Leaf+=2)
				{
					double L=Dice.Range(-14.,6.);
					while(L<Length)
					{
						const double Long=Dice.Range(24.,52.)*(Row==0 ? 1.2 : 1.);
						const double Mid=std::fmin(Length,std::fmax(0.,L+Long*.5));
						const double High=Course*Dice.Range(.9,1.16);
						const double Lean=Dice.Range(-.09,.09);
						const FPoint Along=(Way+Up*Lean).Unit();
						const FPoint Over=(Up-Way*Lean).Unit();
						const FPoint C=Foot(Mid)+Side*(Leaf*(Thick*.27+Dice.Range(-3.,3.)))+Up*(Top+Course*.5+Dice.Range(-2.,2.))
							+Way*(L+Long*.5-Mid);
						FieldStone(S,C,Along,Side,Over,Long*.53,Thick*.31,High*.55,Dice);
						L+=Long;
					}
				}
				Top+=Course;
			}
			// Cope stones stand a little unevenly; now and then one has fallen.
			for(double L=6.;L<Length;)
			{
				const double Long=Dice.Range(15.,29.);
				if(Dice.Roll()>.07)
				{
					const FPoint Along=(Way+Up*Dice.Range(-.22,.22)).Unit();
					FieldStone(S,Foot(std::fmin(Length,L+Long*.5))+Up*(Top+9.+Dice.Range(-2.,4.)),Along,Side,Along.Cross(Side)*-1.,Long*.52,Dice.Range(19.,26.),Dice.Range(12.,18.),Dice);
				}
				else Rock(EPiece::Boulder,A.X+Way.X*L+Side.X*62.,A.Y+Way.Y*L+Side.Y*62.,Dice.Range(17.,26.),Dice,0.,.7,30.);
				L+=Long;
			}
			for(double L=0.;L<=Length+1.;L+=58.)
			{
				const FPoint P=Foot(std::fmin(L,Length))+B.Origin;
				Plan.Stoppers.push_back({P,34.,Crest+12.});
			}
			Plan.Built.push_back(B);
		}

		// Split rails between paired posts, as along the wheat in Sunfield Meadow Road.
		void Rails(const FFrame& F,double D0,double W0,double D1,double W1,FDice& Dice)
		{
			if(!Buildable(F,D0,W0,D1,W1)) return;
			const double Length=std::hypot(D1-D0,W1-W0);
			const int Bays=int(std::fmax(1.,std::floor(Length/255.+.5)));
			FBuilt B;
			B.Origin=Ground(F.X((D0+D1)*.5,(W0+W1)*.5),F.Y((D0+D1)*.5,(W0+W1)*.5));
			B.See=11000.;
			FShape& S=B.Shape[int(ESurface::OldTimber)];
			auto Foot=[&](double T){ return Ground(F.X(D0+(D1-D0)*T,W0+(W1-W0)*T),F.Y(D0+(D1-D0)*T,W0+(W1-W0)*T))-B.Origin; };
			const FPoint A=Foot(0.),E=Foot(1.);
			const FPoint Way=FPoint{E.X-A.X,E.Y-A.Y,0.}.Unit(),Side{-Way.Y,Way.X,0.},Up{0.,0.,1.};
			for(int K=0;K<=Bays;++K)
			{
				const FPoint P=Foot(double(K)/Bays);
				for(int Pair=-1;Pair<=1;Pair+=2)
				{
					const FPoint Lean=Way*Dice.Range(-5.,5.)+Side*Dice.Range(-4.,4.);
					const FPoint Q=P+Side*(Pair*9.5)+Way*(Pair*3.);
					Beam(S,Q-Up*18.,Q+Lean+Up*Dice.Range(116.,132.),11.5,12.5,Dice,.9);
				}
				if(K==Bays) break;
				const FPoint N=Foot(double(K+1)/Bays);
				for(double H:{31.,64.,98.})
				{
					const double Sag=Dice.Range(-5.,3.);
					Beam(S,P-Way*17.+Up*(H+Dice.Range(-4.,4.)),N+Way*17.+Up*(H+Sag),7.5,Dice.Range(10.5,14.),Dice,Dice.Range(.78,.96));
				}
				for(double T=0.;T<1.;T+=.25)
				{
					const FPoint Q=Foot((K+T)/Bays)+B.Origin;
					Plan.Stoppers.push_back({Q,24.,112.});
				}
			}
			const FPoint Last=Foot(1.)+B.Origin;
			Plan.Stoppers.push_back({Last,24.,112.});
			Plan.Built.push_back(B);
		}

		void Crop(const FFrame& F,double D0,double W0,double D1,double W1,double Spacing,FDice& Dice)
		{
			for(double D=D0;D<D1;D+=Spacing) for(double W=W0;W<W1;W+=Spacing)
			{
				const double PD=D+Dice.Range(-.45,.45)*Spacing,PW=W+Dice.Range(-.45,.45)*Spacing;
				if(!Land.Open(F.X(PD,PW),F.Y(PD,PW),20.)) continue;
				Plant(EPiece::Wheat,F.X(PD,PW),F.Y(PD,PW),Dice.Range(.88,1.3),Dice);
			}
		}

		// Sunfield Meadow Road: rails and stone walls by turns on both sides.
		void Fields(const FPoint& Site,double Yaw)
		{
			FDice Dice(4401);
			const FFrame F(Site,Yaw);
			// Left of the road, in front of the old wheat.
			Rails(F,-420.,-880.,640.,-880.,Dice);
			Wall(F,665.,-880.,1290.,-872.,Dice);
			Rails(F,1315.,-872.,2080.,-868.,Dice);
			Wall(F,2100.,-868.,2720.,-905.,Dice);
			Rails(F,2745.,-905.,3000.,-1010.,Dice);
			// Right: a second field between the road and the farmhouse.
			Wall(F,-260.,760.,560.,735.,Dice);
			Rails(F,585.,735.,1350.,735.,Dice);
			Wall(F,1375.,735.,2060.,745.,Dice);
			Rails(F,2085.,745.,2595.,760.,Dice);
			Wall(F,-260.,790.,-300.,1640.,Dice);
			Rails(F,2600.,785.,2600.,1300.,Dice);
			Crop(F,-190.,860.,2540.,1760.,62.,Dice);
			// Beyond the yard the walls run on, broken by a gate's width.
			Wall(F,3420.,-830.,4220.,-800.,Dice);
			Rails(F,4245.,-800.,5010.,-790.,Dice);
			Wall(F,5400.,-800.,6300.,-840.,Dice);
			Crop(F,3440.,-1900.,4980.,-900.,66.,Dice);
			for(int K=0;K<16;++K)
			{
				const double D=Dice.Range(-350.,6200.),W=(K%2 ? 1. : -1.)*Dice.Range(560.,690.);
				if(!Land.Open(F.X(D,W),F.Y(D,W),45.)) continue;
				if(K%3==0) Plant(EPiece::Blackthorn,F.X(D,W),F.Y(D,W),Dice.Range(.7,1.1),Dice);
				else if(K%3==1) Plant(EPiece::Yarrow,F.X(D,W),F.Y(D,W),Dice.Range(.8,1.2),Dice);
				else Rock(EPiece::Boulder,F.X(D,W),F.Y(D,W),Dice.Range(14.,30.),Dice,0.,.6,25.);
			}
		}

		// ---- the stones and the tower ----------------------------------------

		// Meadow Watchtower: the great stone on the rise to the left with four
		// lesser ones, a lone stone near the road on the right, low split rock and
		// heather in front.
		void Stones(const FPoint& Site,double Yaw)
		{
			FDice Dice(7213);
			const FFrame F(Site,Yaw);
			auto At=[&](double D,double W,double Tall)
			{
				// Step aside when a tree already stands there.
				for(int Try=0;Try<9;++Try)
				{
					const double A=Try*2.4,R=Try*85.;
					if(Stand(F.X(D+R*std::cos(A),W+R*std::sin(A)),F.Y(D+R*std::cos(A),W+R*std::sin(A)),Tall,Dice)) return;
				}
			};
			At(2650.,-1330.,640.);
			At(2300.,-1840.,350.);
			At(3260.,-1010.,330.);
			At(3080.,-620.,390.);
			At(2220.,-960.,170.);
			At(3900.,-1650.,300.);
			At(1980.,1180.,460.);
			for(const auto& Spot:{FPoint{1120.,-760.,190.},FPoint{1840.,-690.,95.},FPoint{2500.,900.,110.},FPoint{900.,1040.,130.},FPoint{3500.,-240.,70.}})
				if(Land.Open(F.X(Spot.X,Spot.Y),F.Y(Spot.X,Spot.Y),Spot.Z)) Outcrop(F.X(Spot.X,Spot.Y),F.Y(Spot.X,Spot.Y),Spot.Z,Dice,true);
			Rails(F,1500.,560.,1760.,575.,Dice);
			Rails(F,3650.,430.,4160.,420.,Dice);
			for(int K=0;K<54;++K)
			{
				const double D=Dice.Range(300.,5200.),W=(K%2 ? 1. : -1.)*Dice.Range(420.,2100.);
				if(!Land.Open(F.X(D,W),F.Y(D,W),60.)) continue;
				const EPiece Kind=K%7==0 ? EPiece::Blackthorn : K%5==0 ? EPiece::Yarrow : K%3==0 ? EPiece::RoseHeather : EPiece::Heather;
				const int Clump=Kind==EPiece::Blackthorn ? 1 : 2;
				for(int N=0;N<Clump;++N) Plant(Kind,F.X(D+Dice.Range(-95.,95.),W),F.Y(D,W+Dice.Range(-95.,95.)),Dice.Range(1.15,2.),Dice);
			}
		}

		// Standing Stones: a true ring of tall slabs instead of stretched boulders.
		void Ring(const FPoint& Site,double Yaw)
		{
			FDice Dice(9127);
			const FFrame F(Site,Yaw);
			for(int K=0;K<12;++K)
			{
				const double A=K*.5235988,D=1500.+std::cos(A)*1500.,W=std::sin(A)*1500.;
				if(std::fabs(W)<300.) continue;
				Stand(F.X(D,W),F.Y(D,W),K%3==0 ? Dice.Range(470.,590.) : Dice.Range(300.,430.),Dice);
			}
			Stand(F.X(4300.,900.),F.Y(4300.,900.),380.,Dice);
			Stand(F.X(-1500.,-1300.),F.Y(-1500.,-1300.),300.,Dice);
		}

		// The best rise ahead of the traveller for the tower, 85 to 190 m away.
		bool FindRise(const FFrame& F,FPoint& Out) const
		{
			double Best=-1.e18;
			for(int A=-34;A<=38;A+=4) for(double R=8500.;R<=19000.;R+=700.)
			{
				const double D=R*std::cos(A*.0174533),W=R*std::sin(A*.0174533);
				const double X=F.X(D,W),Y=F.Y(D,W);
				if(!Land.Open(X,Y,520.) || Steep(X,Y,420.)>.2) continue;
				double Low=0.;
				for(int K=0;K<12;++K) Low+=Land.Elevation(X+2600.*std::cos(K*.5236),Y+2600.*std::sin(K*.5236))/12.;
				const double Z=Land.Elevation(X,Y);
				// Seen from the road: nothing may stand between.
				double Hidden=0.;
				const double Eye=Land.Elevation(F.Site.X,F.Site.Y)+330.;
				for(double T=.15;T<.93;T+=.06)
					Hidden=std::fmax(Hidden,Land.Elevation(F.X(D*T,W*T),F.Y(D*T,W*T))-(Eye+(Z+150.-Eye)*T));
				const double Score=(Z-Low)*1.7+(Z-Land.Elevation(F.Site.X,F.Site.Y))*.8-std::fmax(0.,Hidden)*4.-std::fabs(A-9)*7.-std::fabs(R-11500.)*.05;
				if(Score>Best) { Best=Score; Out={X,Y,Z}; }
			}
			return Best>-1.e17;
		}

		void Watchtower(const FPoint& Site,double Yaw)
		{
			const FFrame F(Site,Yaw);
			FPoint Hill;
			if(!FindRise(F,Hill)) return;
			FDice Dice(3307);
			Plan.Tower=Hill; Plan.bTower=true;
			FBuilt B;
			B.Origin=Hill; B.See=48000.;
			FShape& Stone=B.Shape[int(ESurface::Masonry)];
			FShape& Wood=B.Shape[int(ESurface::Timber)];
			FShape& Old=B.Shape[int(ESurface::OldTimber)];
			FShape& Roof=B.Shape[int(ESurface::Shingle)];
			const double T=(Yaw+8.)*.0174533;
			const FPoint Fwd{std::cos(T),std::sin(T),0.},Side{-std::sin(T),std::cos(T),0.},Up{0.,0.,1.};
			auto P=[&](double X,double Y,double Z){ return Fwd*X+Side*Y+Up*Z; };
			double Low=0.;
			for(int A=-1;A<=1;++A) for(int C=-1;C<=1;++C)
				Low=std::fmin(Low,Land.Elevation(Hill.X+(P(A*300.,C*300.,0.)).X,Hill.Y+(P(A*300.,C*300.,0.)).Y)-Hill.Z);
			auto Frustum=[&](FShape& S,double H0,double H1,double Z0,double Z1,double Grain)
			{
				const double X[]={-1.,1.,1.,-1.},Y[]={-1.,-1.,1.,1.};
				for(int K=0;K<4;++K)
				{
					const int N=(K+1)%4;
					Face(S,P(X[K]*H0,Y[K]*H0,Z0),P(X[N]*H0,Y[N]*H0,Z0),P(X[N]*H1,Y[N]*H1,Z1),P(X[K]*H1,Y[K]*H1,Z1),Grain,K*.31,0.);
				}
			};
			// Battered stone foot, then squared logs that narrow to the gallery.
			Frustum(Stone,318.,286.,Low-80.,330.,.0042);
			Frustum(Stone,300.,300.,330.,352.,.0042);
			Face(Stone,P(-300.,-300.,352.),P(300.,-300.,352.),P(300.,300.,352.),P(-300.,300.,352.),.0042);
			double Z=352.;
			for(int Row=0;Z<985.;++Row)
			{
				const double High=30.,Half=272.-(Z-352.)*.058;
				for(int K=0;K<4;++K)
				{
					const bool AlongX=K<2;
					const double S=K%2 ? 1. : -1.;
					const double Out=Half+((Row+(AlongX?0:1))%2 ? 26. : 5.);
					const FPoint A=AlongX ? P(-Out,S*Half,Z+High*.5) : P(S*Half,-Out,Z+High*.5);
					const FPoint C=AlongX ? P(Out,S*Half,Z+High*.5) : P(S*Half,Out,Z+High*.5);
					Beam(Row%4==1 ? Old : Wood,A,C,Dice.Range(27.,32.),High*.96,Dice);
				}
				Z+=High;
			}
			// Diagonal braces and a door, as on the picture's near faces.
			for(double S:{-1.,1.})
			{
				Beam(Old,P(S*278.,-215.,372.),P(S*254.,208.,700.),13.,17.,Dice);
				Beam(Old,P(-215.,S*278.,372.),P(208.,S*254.,700.),13.,17.,Dice);
			}
			Beam(Old,P(-312.,-62.,Low),P(-296.,-62.,235.),20.,20.,Dice);
			Beam(Old,P(-312.,62.,Low),P(-296.,62.,235.),20.,20.,Dice);
			Beam(Old,P(-306.,-84.,243.),P(-306.,84.,243.),24.,22.,Dice);
			for(int K=-2;K<=2;++K) Beam(Wood,P(-309.,K*22.,Low),P(-296.,K*22.,232.),21.,7.,Dice);
			// Gallery: joists, floor, rail and open posts.
			const double Deck=Z+16.,Wide=352.;
			for(int K=-4;K<=4;++K)
			{
				Beam(Old,P(-Wide-14.,K*84.,Deck-14.),P(Wide+14.,K*84.,Deck-14.),16.,22.,Dice);
				if(K%2==0) for(double S:{-1.,1.})
				{
					Beam(Old,P(S*236.,K*56.,Deck-150.),P(S*(Wide-8.),K*56.,Deck-22.),13.,15.,Dice);
					Beam(Old,P(K*56.,S*236.,Deck-150.),P(K*56.,S*(Wide-8.),Deck-22.),13.,15.,Dice);
				}
			}
			for(int K=-12;K<=12;++K) Beam(Wood,P(K*29.,-Wide,Deck+4.),P(K*29.,Wide,Deck+4.),27.5,8.,Dice);
			for(int K=0;K<4;++K)
			{
				const bool AlongX=K<2;
				const double S=K%2 ? 1. : -1.;
				auto Q=[&](double L,double H,double Out=0.){ return AlongX ? P(L,S*(Wide-10.+Out),H) : P(S*(Wide-10.+Out),L,H); };
				for(double H:{52.,104.}) Beam(Old,Q(-Wide,Deck+H),Q(Wide,Deck+H),11.,14.,Dice);
				for(int N=-7;N<=7;++N) Beam(Wood,Q(N*46.,Deck),Q(N*46.+Dice.Range(-3.,3.),Deck+100.+Dice.Range(-4.,4.),3.),24.,5.,Dice);
				for(double L:{-1.,-.34,.34,1.})
				{
					Beam(Old,Q(L*(Wide-10.),Deck),Q(L*(Wide-10.),Deck+292.),20.,20.,Dice);
					// Curved in the picture, two short braces here.
					for(double Way:{-1.,1.}) if(std::fabs(L+Way*.2)<1.)
					{
						Beam(Old,Q(L*(Wide-10.),Deck+212.),Q(L*(Wide-10.)+Way*36.,Deck+262.),10.,12.,Dice);
						Beam(Old,Q(L*(Wide-10.)+Way*36.,Deck+262.),Q(L*(Wide-10.)+Way*92.,Deck+289.),10.,12.,Dice);
					}
				}
				Beam(Old,Q(-Wide-22.,Deck+302.),Q(Wide+22.,Deck+302.),22.,24.,Dice);
			}
			// Shingled roof in overlapping rows, a little uneven, with a finial.
			const double Eave=Deck+286.,Peak=Eave+372.,Span=Wide+74.;
			constexpr int Rows=11;
			for(int Row=0;Row<Rows;++Row)
			{
				const double A=double(Row)/Rows,C=double(Row+1.28)/Rows;
				const double H0=Span*(1.-A),H1=std::fmax(3.,Span*(1.-std::fmin(1.,C)));
				const double Z0=Eave+(Peak-Eave)*A+7.,Z1=Eave+(Peak-Eave)*std::fmin(1.,C);
				for(int K=0;K<4;++K)
				{
					const bool AlongX=K<2;
					const double S=K%2 ? 1. : -1.;
					const int Count=int(std::fmax(1.,std::floor(H0/19.)));
					for(int N=0;N<Count;++N)
					{
						const double L0=-1.+2.*N/Count,L1=-1.+2.*(N+1)/Count;
						const double Drop=Dice.Range(-7.,5.),Lift=Dice.Range(0.,4.);
						auto V=[&](double L,double H,double ZZ){ return AlongX ? P(L*H,S*H,ZZ) : P(S*H,L*H,ZZ); };
						const FPoint A0=V(L0*.998,H0-Drop,Z0+Drop*.9+Lift),A1=V(L1*.998-.012,H0-Drop,Z0+Drop*.9+Lift),C1=V(L1-.004,H1,Z1),C0=V(L0,H1,Z1);
						// Keep the outside outside on all four slopes.
						const bool Turn=AlongX==(S>0.);
						const double SU=Dice.Roll(),SV=Dice.Roll();
						if(Turn) { Face(Roof,A1,A0,C0,C1,.0045,SU,SV); Face(Old,A0,A1,A1-Up*5.,A0-Up*5.,.0045,SU,SV); }
						else     { Face(Roof,A0,A1,C1,C0,.0045,SU,SV); Face(Old,A1,A0,A0-Up*5.,A1-Up*5.,.0045,SU,SV); }
					}
				}
			}
			// The underside, so the roof is not hollow from below.
			for(int K=0;K<4;++K)
			{
				const double X[]={-1.,1.,1.,-1.},Y[]={-1.,-1.,1.,1.};
				const int N=(K+1)%4;
				Face(Old,P(X[N]*Span*.97,Y[N]*Span*.97,Eave-1.),P(X[K]*Span*.97,Y[K]*Span*.97,Eave-1.),P(0.,0.,Peak-34.),P(0.,0.,Peak-34.),.0035);
			}
			Beam(Old,P(0.,0.,Peak-30.),P(0.,0.,Peak+66.),11.,11.,Dice,.4);
			// Lean-to at the foot of the right-hand wall.
			auto Soil=[&](double X,double Y){ const FPoint Q=P(X,Y,0.); return Land.Elevation(Hill.X+Q.X,Hill.Y+Q.Y)-Hill.Z; };
			for(double X:{-190.,0.,190.}) Beam(Old,P(X,640.,Soil(X,640.)-20.),P(X,640.,206.),17.,17.,Dice);
			Beam(Old,P(-236.,640.,214.),P(236.,640.,214.),17.,19.,Dice);
			for(int K=0;K<15;++K)
			{
				const double X=-238.+K*32.;
				Beam(K%3 ? Wood : Old,P(X,276.,322.+Dice.Range(-2.,2.)),P(X,694.+Dice.Range(-12.,12.),212.+Dice.Range(-2.,2.)),30.,6.,Dice);
			}
			// A low palisade around the yard, open towards the road.
			for(int K=0;K<74;++K)
			{
				const double A=.42+K*(6.2832-.84)/73.+3.14159;
				const double R=880.+34.*std::sin(A*3.);
				const double X=R*std::cos(A),Y=R*std::sin(A)+90.;
				const double Zed=Soil(X,Y);
				const FPoint Foot=P(X,Y,Zed-25.),Lean=P(Dice.Range(-9.,9.),Dice.Range(-9.,9.),0.);
				if(Dice.Roll()<.06) continue;
				Beam(Old,Foot,Foot+Lean+Up*Dice.Range(135.,186.),15.,15.,Dice,.32);
				if(K%7==0 && K<70)
				{
					const double A2=.42+(K+7)*(6.2832-.84)/73.+3.14159,R2=880.+34.*std::sin(A2*3.);
					const double X2=R2*std::cos(A2),Y2=R2*std::sin(A2)+90.;
					Beam(Old,P(X*.985,Y*.985,Zed+88.),P(X2*.985,Y2*.985,Soil(X2,Y2)+88.),9.,12.,Dice);
				}
				const FPoint W=P(X,Y,Zed);
				Plan.Stoppers.push_back({Hill+W,38.,150.});
			}
			Plan.Built.push_back(B);
			Plan.Stoppers.push_back({Hill,345.,Peak});
			for(double X:{-190.,0.,190.}) { const FPoint W=P(X,640.,Soil(X,640.)); Plan.Stoppers.push_back({Hill+W,18.,210.}); }
			// Broken crag under the knoll on the side that faces the road.
			for(int K=0;K<7;++K)
			{
				const double A=3.14159+(-.95+K*.24)+.35,R=Dice.Range(1080.,1420.);
				const FPoint Q=Hill+P(R*std::cos(A),R*std::sin(A),0.);
				if(std::fabs(std::sin(A))<.2 || !Land.Open(Q.X,Q.Y,120.)) continue;
				Rock(K%2 ? EPiece::Erratic : EPiece::SplitStone,Q.X,Q.Y,Dice.Range(130.,215.),Dice,A*57.3+90.,Dice.Range(.55,.8),12.);
			}
			// Lamps lead the eye from the road to the gate.
			for(double Part:{.24,.44,.64,.83})
			{
				const double D=(Hill.X-Site.X)*F.C+(Hill.Y-Site.Y)*F.S,W=-(Hill.X-Site.X)*F.S+(Hill.Y-Site.Y)*F.C;
				const double L=D*Part,A=W*Smooth(.12,1.,Part)*Part+(Part<.5 ? 330. : 250.);
				const double X=F.X(L,A),Y=F.Y(L,A);
				if(Land.Open(X,Y,60.)) Plan.Lamps.push_back({Ground(X,Y),Yaw-90.});
			}
		}
	};
}
