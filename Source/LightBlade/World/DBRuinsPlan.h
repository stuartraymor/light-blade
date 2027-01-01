#pragma once

// The graveyard at Bonewood, the fallen cloister at Veiled Ruins, the mossy arch
// beside the Alder Water and the broken gateway on the moor: what is built, where
// it stands and what grows on it. Plain C++ without Unreal types, like
// DBOpenCountryPlan.h, so the same code can be drawn outside the game.
// Centimetres and degrees, Unreal's axes. DBRuins.cpp turns it into components.

#include "World/DBOpenCountryPlan.h"

namespace DBRuins
{
	using DBOpenCountry::FPoint;
	using DBOpenCountry::FDice;
	using DBOpenCountry::Smooth;
	using DBOpenCountry::Drift;

	constexpr double Pi=3.14159265358979;

	// The forest site is fixed, because the wood is planted before it is built.
	// The traveller looks upstream along -Y with the water on the right.
	constexpr double ArchX=307500.,ArchY=124600.,ArchYaw=-90.;

	// Trees keep off the path, the ruin, the water's edge and the view between them.
	inline bool NoTree(double X,double Y)
	{
		const double D=ArchY-Y,W=X-ArchX;
		if(D<-900. || D>5400. || W<-1350. || W>2300.) return false;
		if(D<2600.) return W>-620.;
		return W>-1000. && W<2150.;
	}

	// Ground the graveyard covers, as distances ahead and to the right of its stop.
	inline bool InGraveyard(double D,double W) { return D>-900. && D<5300. && std::fabs(W)<2150.; }
	// The stretch of the Alder Water that falls in steps.
	inline bool OnRapids(double X,double Y) { return X>306500. && X<310500. && Y>116500. && Y<126200.; }

	enum class ECover : int { Stone, Wood, Iron, Count };
	enum class EGrowth : int { DeadTree, Haunted0, Haunted2, Ancient0, Ancient2, Canopy0, Canopy2, Redwood,
		FernBig, FernLow, IvyBed, Creeper, MossTuft, Tangle, TangleLow, RootsA, RootsB, Log, Debris, Litter, Shrub, Count };

	struct FTint { double R=.17,G=.168,B=.15; FTint operator*(double S) const { return {R*S,G*S,B*S}; } };
	inline FTint Mix(const FTint& A,const FTint& B,double T) { return {A.R+(B.R-A.R)*T,A.G+(B.G-A.G)*T,A.B+(B.B-A.B)*T}; }

	constexpr FTint Pale{.205,.200,.175},Grey{.150,.150,.136},Mossy{.050,.068,.020},Earth{.034,.025,.017},Pit{.004,.0035,.003},
		Vine{.050,.036,.024},Plank{.095,.074,.052},Rust{.050,.034,.026};

	// Texture channel 0 lays the scan in metres. Channel 1 points into the town
	// kit's table of colours (T_TownTint), as lut() in tools/townkit.py does, so
	// all corners of one piece must share one colour.
	struct FSkin
	{
		std::vector<FPoint> Points,Normals,Along;
		std::vector<double> U,V,TU,TV;
		std::vector<int> Faces;
	};
	struct FPart
	{
		FPoint Origin;
		double See=14000.;
		bool Shadow=true;
		FSkin Skin[int(ECover::Count)];
	};
	struct FGrowth { EGrowth Kind; FPoint Foot; double Yaw,Pitch,Roll,Scale,Block,Height; };
	struct FStopper { FPoint At; double Radius,Height; };
	struct FLampPost { FPoint At; double Yaw; };
	// Water in steps: level pools with falls between them. Red is depth, green is broken water, as in LayWaters.
	struct FSheet
	{
		FPoint Origin;
		std::vector<FPoint> Points,Normals;
		std::vector<double> Across,Down;
		std::vector<int> Depth,Broken,Faces;
	};
	struct FPool { FPoint Start,End,StartBank,EndBank; };
	struct FBridge { FPoint Start,End; double Half,Crown; };

	struct FPlan
	{
		std::vector<FPart> Parts;
		std::vector<FGrowth> Growths;
		std::vector<FStopper> Stoppers;
		std::vector<FLampPost> Lamps;
		std::vector<FSheet> Sheets;
		std::vector<FPool> Pools;
		std::vector<FBridge> Bridges;
	};

	// ---- shapes ------------------------------------------------------------

	struct FMason
	{
		FPart& Part;
		FDice& Dice;
		FTint Tint=Grey;

		static void Cell(const FTint& T,double& U,double& V)
		{
			auto Step=[](double C)
			{
				C=std::fmin(1.,std::fmax(0.,C));
				return int(std::lround((C<=.0031308 ? C*12.92 : 1.055*std::pow(C,1./2.4)-.055)*63.));
			};
			const int R=Step(T.R),G=Step(T.G),B=Step(T.B);
			U=(R+64*(B%8)+.5)/512.; V=(G+64*(B/8)+.5)/512.;
		}
		FTint Vary(const FTint& T,double Spread) { const double K=1.+Dice.Range(-Spread,Spread),W=Dice.Range(-.05,.05); return {T.R*K*(1.+W),T.G*K,T.B*K*(1.-W)}; }

		int Add(FSkin& S,const FPoint& P,const FPoint& N,const FPoint& Along,double U,double V,double TU,double TV)
		{
			S.Points.push_back(P-Part.Origin); S.Normals.push_back(N); S.Along.push_back(Along);
			S.U.push_back(U); S.V.push_back(V); S.TU.push_back(TU); S.TV.push_back(TV);
			return int(S.Points.size())-1;
		}
		// Winds the triangle so that it is seen from the side its normals point to.
		static void Tri(FSkin& S,int A,int B,int C)
		{
			const FPoint N=(S.Points[B]-S.Points[A]).Cross(S.Points[C]-S.Points[A]);
			if(N.Size()<1.e-6) return;
			if(N.Dot(S.Normals[A]+S.Normals[B]+S.Normals[C])>0.) std::swap(B,C);
			S.Faces.push_back(A); S.Faces.push_back(B); S.Faces.push_back(C);
		}
		static void Quad(FSkin& S,int A,int B,int C,int D) { Tri(S,A,B,C); Tri(S,A,C,D); }

		// A dressed stone or a plank with worn edges.
		void Block(ECover Cover,const FPoint& C,const FPoint& AX,const FPoint& AY,const FPoint& AZ,double HX,double HY,double HZ,
			double Edge,double Rough,const FTint& Colour)
		{
			FSkin& S=Part.Skin[int(Cover)];
			const FPoint Axis[3]={AX,AY,AZ};
			const double Half[3]={HX,HY,HZ};
			Edge=std::fmin(Edge,.42*std::fmin(HX,std::fmin(HY,HZ)));
			double TU,TV; Cell(Colour,TU,TV);
			const double SU=Dice.Roll()*3.,SV=Dice.Roll()*3.;
			int Id[8][3];
			for(int K=0;K<8;++K)
			{
				const double Sign[3]={K&1?1.:-1.,K&2?1.:-1.,K&4?1.:-1.};
				double Shift[3];
				for(double& Q:Shift) Q=Dice.Range(-Rough,Rough);
				for(int A=0;A<3;++A)
				{
					FPoint P=C;
					double Q[3];
					for(int B=0;B<3;++B)
					{
						Q[B]=Sign[B]*(Half[B]-(A==B ? 0. : Edge))+Shift[B];
						P=P+Axis[B]*Q[B];
					}
					// The grain or bed of the stone follows its length.
					const int E=A==0 ? 1 : 0,F=A==2 ? 1 : 2;
					Id[K][A]=Add(S,P,Axis[A]*Sign[A],Axis[E],SU+Q[E]*.01,SV-Q[F]*.01,TU,TV);
				}
			}
			for(int A=0;A<3;++A)
			{
				const int B=1<<((A+1)%3),D=1<<((A+2)%3),O=1<<A;
				for(int Side:{0,O}) Quad(S,Id[Side][A],Id[Side|B][A],Id[Side|B|D][A],Id[Side|D][A]);
				// The four worn edges that run along this axis.
				const int M=(A+1)%3,N=(A+2)%3;
				for(int U:{0,B}) for(int W:{0,D}) Quad(S,Id[U|W][M],Id[U|W|O][M],Id[U|W|O][N],Id[U|W][N]);
			}
			for(int K=0;K<8;++K) Tri(S,Id[K][0],Id[K][1],Id[K][2]);
		}

		struct FRing { double R,Z; };
		// Turned or tapered pieces: shafts, bases, capitals, knobs.
		void Lathe(ECover Cover,const FPoint& Foot,const FPoint& Up,const std::vector<FRing>& Rings,int Segments,const FTint& Colour)
		{
			FSkin& S=Part.Skin[int(Cover)];
			const FPoint Ref=std::fabs(Up.Z)>.9 ? FPoint{1.,0.,0.} : FPoint{0.,0.,1.};
			const FPoint X=Ref.Cross(Up).Unit(),Y=Up.Cross(X);
			double TU,TV; Cell(Colour,TU,TV);
			const double SU=Dice.Roll()*2.,SV=Dice.Roll()*2.;
			for(size_t I=0;I+1<Rings.size();++I)
			{
				const FRing& A=Rings[I]; const FRing& B=Rings[I+1];
				const double DR=B.R-A.R,DZ=B.Z-A.Z,L=std::fmax(1.e-6,std::hypot(DR,DZ));
				int Last[2]={-1,-1};
				for(int K=0;K<=Segments;++K)
				{
					const double T=2.*Pi*K/Segments;
					const FPoint Out=X*std::cos(T)+Y*std::sin(T),Way=Y*std::cos(T)-X*std::sin(T);
					const FPoint N=(Out*(DZ/L)-Up*(DR/L)).Unit();
					const double Girth=.02*Pi*std::fmax(A.R,B.R);
					const int P=Add(S,Foot+Out*A.R+Up*A.Z,N,Way,SU+Girth*K/Segments,SV-A.Z*.01,TU,TV);
					const int Q=Add(S,Foot+Out*B.R+Up*B.Z,N,Way,SU+Girth*K/Segments,SV-B.Z*.01-DR*.01,TU,TV);
					if(K) Quad(S,Last[0],P,Q,Last[1]);
					Last[0]=P; Last[1]=Q;
				}
			}
		}

		// Roots, vines and bars along a bent line.
		void Tube(ECover Cover,const std::vector<FPoint>& Line,double R0,double R1,int Segments,const FTint& Colour)
		{
			if(Line.size()<2) return;
			FSkin& S=Part.Skin[int(Cover)];
			double TU,TV; Cell(Colour,TU,TV);
			const double SU=Dice.Roll();
			double Run=0.;
			int Last=-1;
			for(size_t I=0;I<Line.size();++I)
			{
				const FPoint Way=(Line[I+1<Line.size()?I+1:I]-Line[I?I-1:0]).Unit();
				const FPoint Ref=std::fabs(Way.Z)>.9 ? FPoint{1.,0.,0.} : FPoint{0.,0.,1.};
				const FPoint X=Ref.Cross(Way).Unit(),Y=Way.Cross(X);
				const double T=double(I)/(Line.size()-1),R=R0+(R1-R0)*T;
				if(I) Run+=(Line[I]-Line[I-1]).Size();
				const int First=int(S.Points.size());
				for(int K=0;K<=Segments;++K)
				{
					const double A=2.*Pi*K/Segments;
					const FPoint Out=X*std::cos(A)+Y*std::sin(A);
					Add(S,Line[I]+Out*R,Out,Way,SU+Run*.01,double(K)/Segments*.4,TU,TV);
				}
				if(Last>=0) for(int K=0;K<Segments;++K) Quad(S,Last+K,Last+K+1,First+K+1,First+K);
				Last=First;
			}
		}

		// An upright slab cut to an outline, with a sunk panel on its face.
		// Outline points run around the stone, X across and Z up from the foot.
		void Slab(const std::vector<FRing>& Outline,const FPoint& Foot,const FPoint& Across,const FPoint& Front,const FPoint& Up,double Thick,double Panel,const FTint& Colour)
		{
			FSkin& S=Part.Skin[int(ECover::Stone)];
			double TU,TV; Cell(Colour,TU,TV);
			const double SU=Dice.Roll()*2.,SV=Dice.Roll()*2.;
			const int N=int(Outline.size());
			double Low=1.e9,High=-1.e9;
			for(const FRing& P:Outline) { Low=std::fmin(Low,P.Z); High=std::fmax(High,P.Z); }
			const double Mid=(Low+High)*.55;
			auto Loop=[&](double Scale,double Out,const FPoint& Normal)
			{
				const int First=int(S.Points.size());
				for(const FRing& P:Outline)
				{
					const double X=P.R*Scale,Z=Mid+(P.Z-Mid)*Scale;
					Add(S,Foot+Across*X+Up*Z+Front*Out,Normal,Across,SU+X*.01,SV-Z*.01,TU,TV);
				}
				return First;
			};
			auto Band=[&](int A,int B) { for(int K=0;K<N;++K) Quad(S,A+K,A+(K+1)%N,B+(K+1)%N,B+K); };
			auto Lid=[&](int A,double Out,const FPoint& Normal)
			{
				const int C=Add(S,Foot+Up*Mid+Front*Out,Normal,Across,SU,SV-Mid*.01,TU,TV);
				for(int K=0;K<N;++K) Tri(S,C,A+K,A+(K+1)%N);
			};
			const double T=Thick*.5;
			const int Face=Loop(.95,T,Front);
			if(Panel>0.)
			{
				const int Rim=Loop(.80,T,Front),Sunk=Loop(.77,T-Panel,Front);
				Band(Face,Rim); Band(Rim,Sunk); Lid(Sunk,T-Panel,Front);
			}
			else Lid(Face,T,Front);
			const int Back=Loop(.95,-T,Front*-1.);
			Lid(Back,-T,Front*-1.);
			// Rounded rim: two rows whose normals point outwards from the outline.
			const int Rows[2]={int(S.Points.size()),int(S.Points.size())+N};
			for(double Out:{T*.72,-T*.72}) for(int K=0;K<N;++K)
			{
				const FRing& P=Outline[K]; const FRing& A=Outline[(K+N-1)%N]; const FRing& B=Outline[(K+1)%N];
				const FPoint Way=(Across*(B.R-A.R)+Up*(B.Z-A.Z)).Unit();
				FPoint Normal=Way.Cross(Front).Unit();
				if(Normal.Dot(Across*P.R+Up*(P.Z-Mid))<0.) Normal=Normal*-1.;
				Add(S,Foot+Across*P.R+Up*P.Z+Front*Out,Normal,Way,SU+Out*.01,SV-P.Z*.01,TU,TV);
			}
			Band(Rows[0],Rows[1]); Band(Face,Rows[0]); Band(Rows[1],Back);
		}

		// Broken natural rock: a box cut by a few planes. Faces that look up carry moss.
		void Crag(const FPoint& C,double Yaw,double HX,double HY,double HZ,double Moss,const FTint& Colour)
		{
			FSkin& S=Part.Skin[int(ECover::Stone)];
			const FPoint AX{std::cos(Yaw),std::sin(Yaw),0.},AY{-std::sin(Yaw),std::cos(Yaw),0.},AZ{0.,0.,1.};
			constexpr int N=5,Cuts=9;
			FPoint Plane[Cuts]; double Reach[Cuts];
			for(int K=0;K<Cuts;++K)
			{
				const double A=Dice.Range(0.,2.*Pi),Z=Dice.Range(-.25,.95),R=std::sqrt(1.-Z*Z);
				Plane[K]={R*std::cos(A),R*std::sin(A),Z};
				Reach[K]=Dice.Range(.72,.98);
			}
			const int Salt=Dice.Pick(0,9999);
			auto Skin=[&](double X,double Y,double Z)
			{
				const FPoint D=FPoint{X,Y,Z}.Unit();
				double R=1.25/std::fmax(std::fabs(D.X),std::fmax(std::fabs(D.Y),std::fabs(D.Z)))*.92;
				for(int K=0;K<Cuts;++K) { const double Q=D.Dot(Plane[K]); if(Q>.05) R=std::fmin(R,Reach[K]/Q); }
				R*=1.+.09*(Drift(D.X*2.6+D.Z*1.7,D.Y*2.6-D.Z*1.3,Salt)-.5);
				return AX*(D.X*R*HX)+AY*(D.Y*R*HY)+AZ*(D.Z*R*HZ);
			};
			for(int Axis=0;Axis<3;++Axis) for(int Sign=-1;Sign<=1;Sign+=2) for(int J=0;J<N;++J) for(int I=0;I<N;++I)
			{
				if(Axis==2 && Sign<0) continue;      // it lies on that side
				FPoint Q[4];
				const double A0=-1.+2.*I/N,A1=-1.+2.*(I+1)/N,B0=-1.+2.*J/N,B1=-1.+2.*(J+1)/N;
				const double AB[4][2]={{A0,B0},{A1,B0},{A1,B1},{A0,B1}};
				for(int K=0;K<4;++K)
				{
					double W[3]; W[Axis]=Sign; W[(Axis+1)%3]=AB[K][0]; W[(Axis+2)%3]=AB[K][1];
					Q[K]=Skin(W[0],W[1],W[2]);
				}
				FPoint Normal=(Q[2]-Q[0]).Cross(Q[3]-Q[1]).Unit();
				const FPoint Heart=(Q[0]+Q[1]+Q[2]+Q[3])*.25;
				if(Normal.Dot(Heart)<0.) Normal=Normal*-1.;
				const double Green=Moss*Smooth(.18,.62,Normal.Z+.45*(Drift((C.X+Heart.X)*.016,(C.Y+Heart.Y)*.016,77)-.5));
				double TU,TV; Cell(Vary(Mix(Colour,Mossy,Green),.12),TU,TV);
				const FPoint Along=(Q[1]-Q[0]).Unit();
				int Id[4];
				for(int K=0;K<4;++K)
				{
					// Soften the light over the facets a little.
					const FPoint Soft=(Normal*.72+Q[K].Unit()*.28).Unit();
					const FPoint P=C+Q[K];
					Id[K]=Add(S,P,Soft,Along,(Axis==0 ? Q[K].Dot(AY) : Q[K].Dot(AX))*.01,(Axis==2 ? Q[K].Dot(AY) : -Q[K].Z)*.01,TU,TV);
				}
				Quad(S,Id[0],Id[1],Id[2],Id[3]);
			}
		}
	};

	// ---- layout ------------------------------------------------------------

	// Land must offer Elevation(X,Y) and Clear(X,Y,Room): no tree, road or water there.
	template<class TLand> struct TPlanner
	{
		const TLand& Land;
		FPlan Plan;
		explicit TPlanner(const TLand& InLand) : Land(InLand) {}

		struct FFrame
		{
			FPoint Site; double Yaw,C,S;
			FFrame(const FPoint& InSite,double InYaw) : Site(InSite),Yaw(InYaw),C(std::cos(InYaw*Pi/180.)),S(std::sin(InYaw*Pi/180.)) {}
			double X(double D,double W) const { return Site.X+C*D-S*W; }
			double Y(double D,double W) const { return Site.Y+S*D+C*W; }
			FPoint Ahead() const { return {C,S,0.}; }
			FPoint Right() const { return {-S,C,0.}; }
		};
		static FPoint Up() { return {0.,0.,1.}; }
		FPoint Ground(double X,double Y) const { return {X,Y,Land.Elevation(X,Y)}; }
		FPoint At(const FFrame& F,double D,double W) const { return Ground(F.X(D,W),F.Y(D,W)); }
		bool Clear(const FFrame& F,double D,double W,double Room) const { return Land.Clear(F.X(D,W),F.Y(D,W),Room); }
		FPoint Slope(double X,double Y,double R=90.) const
		{
			return FPoint{Land.Elevation(X-R,Y)-Land.Elevation(X+R,Y),Land.Elevation(X,Y-R)-Land.Elevation(X,Y+R),2.*R}.Unit();
		}
		FPart& Open(const FPoint& Origin,double See,bool Shadow=true)
		{
			Plan.Parts.emplace_back();
			FPart& P=Plan.Parts.back(); P.Origin=Origin; P.See=See; P.Shadow=Shadow;
			return P;
		}
		void Stop(const FPoint& P,double Radius,double Height) { Plan.Stoppers.push_back({P,Radius,Height}); }
		void Grow(EGrowth Kind,const FPoint& P,double Yaw,double Scale,double Sink=3.,double Block=0.,double Height=0.,double Pitch=0.,double Roll=0.)
		{
			Plan.Growths.push_back({Kind,P-Up()*Sink,Yaw,Pitch,Roll,Scale,Block,Height});
			if(Block>0.) Stop(P,Block,Height);
		}
		// Small plants lie on the slope they grow on.
		void Strew(EGrowth Kind,double X,double Y,double Scale,FDice& Dice,double Sink=3.)
		{
			const FPoint N=Slope(X,Y);
			const double Yaw=Dice.Range(0.,360.),A=Yaw*Pi/180.;
			const double Rise=-(N.X*std::cos(A)+N.Y*std::sin(A))/N.Z,Side=-(-N.X*std::sin(A)+N.Y*std::cos(A))/N.Z;
			Plan.Growths.push_back({Kind,Ground(X,Y)-Up()*Sink,Yaw,std::atan(Rise)*180./Pi,std::atan(Side)*-180./Pi,Scale,0.,0.});
		}

		// ---- masonry -----------------------------------------------------------

		// Coursed stone from Base up to Top(x). Gap(x0,x1,z) may shorten a stone or drop it.
		template<class TTop,class TGap> void Wall(FMason& M,const FPoint& Foot,const FPoint& Along,double Length,double Thick,double Base,
			TTop&& Top,TGap&& Gap,double Course,const FTint& Colour,double Green)
		{
			const FPoint Side=Up().Cross(Along);
			double Z=Base;
			for(int Row=0;Row<60;++Row)
			{
				const double High=Course*M.Dice.Range(.86,1.14);
				double X=-M.Dice.Range(0.,Course*1.6);
				bool Any=false;
				while(X<Length)
				{
					const double Long=Course*M.Dice.Range(1.15,2.5);
					double A=std::fmax(0.,X),B=std::fmin(Length,X+Long);
					X+=Long;
					if(B-A<8.) continue;
					const double Mid=(A+B)*.5,Crest=Top(Mid);
					if(Z<Crest) Any=true;
					if(Z+High*.6>Crest || !Gap(A,B,Z+High*.5) || B-A<9.) continue;
					const FPoint P=Foot+Along*((A+B)*.5);
					if(Foot.Z+Z+High<Land.Elevation(P.X,P.Y)-12.) continue;
					const bool Crown=Z+High*1.9>Crest;
					const double Turn=Crown ? M.Dice.Range(-.07,.07) : 0.;
					const FPoint Way=(Along+Side*Turn).Unit();
					// Old walls are stained in broad patches, greener towards the ground and the crest.
					const double Stain=Smooth(.38,.72,Drift(P.X/95.+P.Y/95.,(Foot.Z+Z)/80.,1213));
					const double Lush=Green*std::fmin(.92,(Crown ? .45 : .10)+.55*Stain+.3*Smooth(130.,0.,Z));
					const double Age=.6+.4*Smooth(.25,.7,Drift(P.X/60.-P.Y/60.,(Foot.Z+Z)/55.,1311));
					if(!Crown && Green>.5 && Row>2 && M.Dice.Roll()<.012) continue;             // a stone has fallen out
					const FTint Shade=M.Vary(Mix(Colour*Age,Mossy,Lush*(.35+.65*M.Dice.Roll())),.2);
					M.Block(ECover::Stone,FPoint{P.X,P.Y,Foot.Z+Z+High*.5}+Side*M.Dice.Range(-3.4,3.4),Way,Up().Cross(Way),Up(),(B-A)*.5,Thick*.5,High*.5,M.Dice.Range(2.6,6.2),2.,Shade);
				}
				Z+=High;
				if(!Any && Z>Base+80.) break;
			}
		}

		// Half the opening of a pointed arch (radius R over a span) at height Z above its springing.
		static double Opening(double Span,double R,double Extra,double Z)
		{
			if(Z<=0.) return Span*.5+Extra;
			const double Q=(R+Extra)*(R+Extra)-Z*Z;
			return Q<=0. ? -1. : Span*.5-R+std::sqrt(Q);
		}
		// Wedge stones along both limbs. From and To, 0 at the springing to 1 at the crown, say how much of each limb still hangs.
		void Limb(FMason& M,const FPoint& Middle,const FPoint& Along,double Span,double R,double Deep,double Thick,double Stone,int Side,double Whole,const FTint& Colour,double Green)
		{
			const double Sweep=std::acos(std::fmin(1.,std::fmax(-1.,(R-Span*.5)/R)));
			const int Count=int(std::fmax(3.,std::floor(Sweep*R/Stone+.5)));
			const FPoint Across=Up().Cross(Along);
			for(int K=0;K<Count;++K)
			{
				if((K+.6)/Count>Whole) break;
				const double A=Sweep*(K+.5)/Count;
				const FPoint Out=Along*(Side*std::cos(A))+Up()*std::sin(A),Way=Along*(Side*-std::sin(A))+Up()*std::cos(A);
				const FPoint Heart=Middle+Along*(Side*(Span*.5-R));
				const FTint Shade=M.Vary(Mix(Colour,Mossy,Green*M.Dice.Roll()*.5),.16);
				M.Block(ECover::Stone,Heart+Out*(R+Deep*.5+M.Dice.Range(-1.2,1.2)),Way,Across,Out,Sweep*(R+Deep*.5)/Count*.5,Thick*.5,Deep*.5,3.,.8,Shade);
			}
		}

		// A pier of clustered shafts with a moulded foot and head. Returns the height of its top.
		void Pier(FMason& M,const FPoint& Foot,double Tall,bool Head,const FTint& Colour,double Yaw)
		{
			const FPoint A{std::cos(Yaw),std::sin(Yaw),0.},B{-std::sin(Yaw),std::cos(Yaw),0.};
			M.Block(ECover::Stone,Foot+Up()*4.,A,B,Up(),62.,62.,26.,5.,2.,M.Vary(Colour,.15));
			M.Block(ECover::Stone,Foot+Up()*39.,A,B,Up(),54.,54.,11.,5.,1.2,M.Vary(Colour,.15));
			const double From=48.,To=Head ? Tall-46. : Tall;
			M.Lathe(ECover::Stone,Foot+Up()*From,Up(),{{47.,0.},{49.,6.},{44.,13.},{38.,16.},{40.,21.},{33.,27.}},14,M.Vary(Colour,.1));
			// Drums of the core, each a little out of line.
			for(double Z=From+20.;Z<To;)
			{
				const double High=std::fmin(To-Z,M.Dice.Range(62.,92.));
				if(High<8.) break;
				const FPoint Slip=A*M.Dice.Range(-1.1,1.1)+B*M.Dice.Range(-1.4,1.4);
				const FTint Shade=M.Vary(Colour,.17);
				M.Lathe(ECover::Stone,Foot+Slip+Up()*Z,Up(),{{24.,0.},{26.,1.6},{26.,High-1.6},{24.,High}},8,Shade);
				for(int K=0;K<8;++K)
				{
					const double T=K*Pi*.25;
					M.Lathe(ECover::Stone,Foot+Slip+A*((K%2 ? 25. : 30.)*std::cos(T))+B*((K%2 ? 25. : 30.)*std::sin(T))+Up()*Z,Up(),{{K%2 ? 7. : 10.5,0.},{K%2 ? 8. : 12.,1.4},{K%2 ? 8. : 12.,High-1.4},{K%2 ? 7. : 10.5,High}},6,M.Vary(Shade,.08));
				}
				Z+=High;
			}
			// A ring of stone halfway up ties the shafts together.
			if(To-From>220.) M.Lathe(ECover::Stone,Foot+Up()*(From+(To-From)*.52),Up(),{{40.,0.},{46.,3.},{47.,8.},{43.,12.},{40.,15.}},14,M.Vary(Colour,.1));
			if(!Head)
			{
				M.Block(ECover::Stone,Foot+Up()*(To+6.),A,(B+Up()*.22).Unit(),(Up()-B*.22).Unit(),25.,22.,11.,6.,5.,M.Vary(Colour,.2));
				return;
			}
			M.Lathe(ECover::Stone,Foot+Up()*To,Up(),{{34.,0.},{41.,3.},{41.,8.},{36.,11.},{39.,17.},{52.,29.},{57.,34.},{57.,37.}},14,M.Vary(Colour,.1));
			M.Block(ECover::Stone,Foot+Up()*(To+41.),A,B,Up(),59.,52.,6.,3.,.8,M.Vary(Colour,.12));
		}

		// Fallen stones, half sunk, thicker near the middle of the heap.
		void Rubble(FMason& M,double X,double Y,double Reach,int Count,double Size,const FTint& Colour,double Green)
		{
			for(int K=0;K<Count;++K)
			{
				const double A=M.Dice.Range(0.,2.*Pi),R=Reach*M.Dice.Roll();
				const double PX=X+R*std::cos(A),PY=Y+R*std::sin(A);
				if(!Land.Clear(PX,PY,20.)) continue;
				const double H=Size*M.Dice.Range(.35,1.);
				const double Yaw=M.Dice.Range(0.,2.*Pi),Tip=M.Dice.Range(-.55,.55),Roll=M.Dice.Range(-.4,.4);
				const FPoint AX=FPoint{std::cos(Yaw)*std::cos(Tip),std::sin(Yaw)*std::cos(Tip),std::sin(Tip)};
				const FPoint S0=FPoint{-std::sin(Yaw),std::cos(Yaw),0.},Z0=AX.Cross(S0);
				const FPoint AY=(S0*std::cos(Roll)+Z0*std::sin(Roll)).Unit(),AZ=AX.Cross(AY);
				const FPoint P=Ground(PX,PY)+Up()*(H*M.Dice.Range(-.1,.38)+Smooth(1.,0.,R/Reach)*Size*.35);
				M.Block(ECover::Stone,P,AX,AY,AZ,H*M.Dice.Range(.8,1.35),H*.66,H*.52,4.,H*.09,M.Vary(Mix(Colour,Mossy,Green*M.Dice.Roll()),.22));
			}
		}

		// Bare or leafy creepers that climb a face from the ground.
		void Climb(FMason& M,const FPoint& Foot,const FPoint& Out,const FPoint& Along,double Tall,double Radius)
		{
			std::vector<FPoint> Line;
			double Side=0.,Way=M.Dice.Range(-.3,.3);
			const int Steps=int(std::fmax(4.,Tall/34.));
			Line.push_back(Foot+Out*(Radius*4.)-Up()*14.);
			for(int K=0;K<=Steps;++K)
			{
				Way+=M.Dice.Range(-.34,.34); Way*=.86;
				Side+=Way*34.;
				Line.push_back(Foot+Out*(Radius*.7+M.Dice.Range(0.,2.))+Along*Side+Up()*(Tall*K/Steps));
			}
			M.Tube(ECover::Wood,Line,Radius,Radius*.35,5,M.Vary(Vine,.25));
			for(int B=0;B<int(Tall/95.);++B)
			{
				const size_t From=1+size_t(M.Dice.Roll()*(Line.size()-2));
				std::vector<FPoint> Twig{Line[From]};
				double Lean=M.Dice.Range(-1.,1.)>0. ? 1. : -1.;
				for(int K=1;K<5;++K) Twig.push_back(Twig.back()+Along*(Lean*M.Dice.Range(7.,19.))+Up()*M.Dice.Range(3.,20.)+Out*M.Dice.Range(-.6,.6));
				M.Tube(ECover::Wood,Twig,Radius*.5,Radius*.16,4,M.Vary(Vine,.25));
			}
		}

		// Ivy and creeper that cover a face. The kit's ground plants are stood on edge.
		void Cover(const FPoint& Foot,const FPoint& Along,const FPoint& Out,double Length,double Low,double High,int Count,FDice& Dice)
		{
			const double Face=std::atan2(Out.Y,Out.X)*180./Pi;
			for(int K=0;K<Count*3;++K)
			{
				const double T=Dice.Roll();
				const double Across=Length*Dice.Roll();
				const FPoint P=Foot+Along*Across+Up()*(Low+(High-Low)*T*(.35+.65*Drift(Across/70.,Face,307)))+Out*3.;
				Plan.Growths.push_back({Dice.Roll()<.6 ? EGrowth::IvyBed : EGrowth::Creeper,P,Face,-90.+Dice.Range(-8.,8.),0.,Dice.Range(.34,.74),0.,0.});
			}
		}
		// Ferns and moss along a broken crest.
		template<class TTop> void Crown(const FPoint& Foot,const FPoint& Along,double Length,TTop&& Top,int Count,FDice& Dice)
		{
			for(int K=0;K<Count;++K)
			{
				const double X=Length*Dice.Roll(),Z=Top(X);
				if(Z<60.) continue;
				const double Q=Dice.Roll();
				Plan.Growths.push_back({Q<.4 ? EGrowth::MossTuft : Q<.7 ? EGrowth::Creeper : EGrowth::FernLow,Foot+Along*X+Up()*(Z-26.),Dice.Range(0.,360.),0.,0.,Dice.Range(.5,.95),0.,0.});
			}
		}

		// A thick stem that winds round a pier and sends thinner ones up beside it.
		void Wind(FMason& M,const FPoint& Foot,double Around,double Tall,double Radius)
		{
			for(int Stem=0;Stem<3;++Stem)
			{
				double T=M.Dice.Range(0.,2.*Pi),Z=-16.;
				const double Turn=M.Dice.Range(.10,.24)*(M.Dice.Roll()<.5 ? -1. : 1.),Top=Tall*M.Dice.Range(.55,1.),Thick=Radius*(Stem ? .5 : 1.);
				std::vector<FPoint> Line;
				const FPoint Root=Foot+FPoint{std::cos(T-3.*Turn),std::sin(T-3.*Turn),0.}*(Around+75.);
				Line.push_back(Ground(Root.X,Root.Y)-Up()*6.);
				while(Z<Top)
				{
					const double R=Around*(Z<60. ? 1.5-.5*Z/60. : 1.)+Thick*.5+M.Dice.Range(-1.,4.);
					Line.push_back(Foot+FPoint{std::cos(T)*R,std::sin(T)*R,Z});
					T+=Turn*M.Dice.Range(.3,1.7); Z+=M.Dice.Range(15.,30.);
				}
				M.Tube(ECover::Wood,Line,Thick,Thick*.34,6,M.Vary(Vine,.2));
				for(size_t K=3;K+4<Line.size();K+=3)
				{
					std::vector<FPoint> Twig{Line[K]};
					double A=std::atan2(Line[K].Y-Foot.Y,Line[K].X-Foot.X);
					const double Lean=M.Dice.Roll()<.5 ? -.16 : .16;
					for(int J=1;J<6;++J) { A+=Lean; Twig.push_back({Foot.X+std::cos(A)*(Around+2.),Foot.Y+std::sin(A)*(Around+2.),Twig.back().Z+M.Dice.Range(4.,19.)}); }
					M.Tube(ECover::Wood,Twig,Thick*.42,Thick*.12,4,M.Vary(Vine,.25));
				}
			}
		}

		// ---- Bonewood ----------------------------------------------------------

		static std::vector<FMason::FRing> Outline(int Shape,double Half,double Tall)
		{
			std::vector<FMason::FRing> P;
			P.push_back({-Half,-34.}); P.push_back({Half,-34.});
			auto Bend=[&](double CX,double CZ,double R,double A0,double A1,int N)
			{
				for(int K=0;K<=N;++K) { const double A=(A0+(A1-A0)*K/N)*Pi/180.; P.push_back({CX+R*std::cos(A),CZ+R*std::sin(A)}); }
			};
			if(Shape==0) { P.push_back({Half,(Tall-Half)*.5}); Bend(0.,Tall-Half,Half,0.,180.,12); P.push_back({-Half,(Tall-Half)*.5}); }
			else if(Shape==1)                                  // shoulders and a small round head
			{
				const double S=Tall-Half*.95,R=Half*.72;
				P.push_back({Half,S*.5}); P.push_back({Half,S}); P.push_back({Half*.8,S+3.});
				Bend(0.,S+Half*.95-R,R,-4.,184.,10);
				P.push_back({-Half*.8,S+3.}); P.push_back({-Half,S}); P.push_back({-Half,S*.5});
			}
			else if(Shape==2)                                  // pointed
			{
				const double S=Tall-Half*1.45;
				P.push_back({Half,S*.5});
				for(int K=0;K<=6;++K) { const double T=K/6.; P.push_back({Half*std::cos(T*Pi*.5),S+Half*1.45*std::pow(std::sin(T*Pi*.5),1.15)}); }
				for(int K=5;K>=0;--K) { const double T=K/6.; P.push_back({-Half*std::cos(T*Pi*.5),S+Half*1.45*std::pow(std::sin(T*Pi*.5),1.15)}); }
				P.push_back({-Half,S*.5});
			}
			else                                               // broken off
			{
				const double Z[]={.52,.61,.5,.44,.40,.31};
				for(int K=0;K<6;++K) P.push_back({Half*(1.-.4*K),Tall*Z[K]});
				P.push_back({-Half,Tall*.12});
			}
			return P;
		}

		void Heap(FMason& M,const FPoint& Mid,const FPoint& Long,double HL,double HS,double Tall,bool Dug)
		{
			// Earth over a grave, or thrown up around an open one.
			FSkin& S=M.Part.Skin[int(ECover::Stone)];
			const FPoint Side=Up().Cross(Long);
			constexpr int Around=18;
			const double Ring[]={0.,.34,.58,.72,.86,1.06};
			const int Salt=M.Dice.Pick(0,9999);
			auto Height=[&](int R,double T)
			{
				const double N=.62+.76*Drift(std::cos(T)*2.4+7.,std::sin(T)*2.4+R*.7,Salt);
				if(!Dug) { const double Shape[]={1.,.93,.76,.55,.24,-.22}; return Tall*Shape[R]*(R==5 ? 1. : N); }
				const double Shape[]={.05,.05,.06,1.,.62,-.2};
				return Tall*Shape[R]*(R<3 || R==5 ? 1. : N);
			};
			auto Spot=[&](int R,double T)
			{
				const double Wob=1.+.13*(Drift(std::cos(T)*1.7,std::sin(T)*1.7,Salt+3)-.5)*2.;
				const double Square=std::pow(std::pow(std::fabs(std::cos(T)),3.)+std::pow(std::fabs(std::sin(T)),3.),-1./3.);
				const FPoint Q=Mid+Long*(HL*Ring[R]*std::cos(T)*Square*Wob)+Side*(HS*Ring[R]*std::sin(T)*Square*Wob);
				return Ground(Q.X,Q.Y)+Up()*Height(R,T);
			};
			for(int R=0;R<5;++R) for(int K=0;K<Around;++K)
			{
				const double T0=2.*Pi*K/Around,T1=2.*Pi*(K+1)/Around;
				const FPoint Q[4]={Spot(R,T0),Spot(R+1,T0),Spot(R+1,T1),Spot(R,T1)};
				FPoint N=(Q[1]-Q[0]).Cross(Q[2]-Q[0])+(Q[2]-Q[0]).Cross(Q[3]-Q[0]);
				N=N.Unit(); if(N.Z<0.) N=N*-1.;
				double TU,TV;
				M.Cell(Dug && R<2 ? Pit : Dug && R==2 ? Mix(Pit,Earth,.35) : M.Vary(Mix(Earth,Mossy,!Dug && M.Dice.Roll()<.35 ? .45 : 0.),.3),TU,TV);
				int Id[4];
				for(int J=0;J<4;++J)
				{
					const FPoint Soft=(N*.7+Up()*.3).Unit();
					Id[J]=M.Add(S,Q[J],Soft,Long,(Q[J]-Mid).Dot(Long)*.01,(Q[J]-Mid).Dot(Side)*.01,TU,TV);
				}
				M.Quad(S,Id[0],Id[1],Id[2],Id[3]);
			}
		}

		// One grave. The stone looks back towards the traveller; the dead lie in front of it.
		void Grave(FMason& M,const FFrame& F,double D,double W,int Kind)
		{
			FDice& Dice=M.Dice;
			const FPoint Foot=At(F,D,W);
			const double Turn=F.Yaw*Pi/180.+Dice.Range(-.2,.2);
			const FPoint Ahead{std::cos(Turn),std::sin(Turn),0.},Right{-std::sin(Turn),std::cos(Turn),0.};
			// Old stones lean with the sinking ground.
			const double Back=Dice.Range(-.17,.12),Over=Dice.Range(-.13,.13);
			const FPoint Tall=(Up()+Ahead*Back+Right*Over).Unit(),Across=(Right-Tall*Right.Dot(Tall)).Unit(),Front=Tall.Cross(Across)*(Tall.Cross(Across).Dot(Ahead)>0. ? -1. : 1.);
			const FTint Colour=M.Vary(Mix(Pale,Mossy,Dice.Range(0.,.38)),.24);
			const bool Dug=Kind==5;
			const double Half=Dice.Range(31.,43.),High=Dice.Range(92.,148.);
			if(Kind<=2 || Dug)
			{
				M.Slab(Outline(Dug ? 3 : Kind,Half,Dug ? 150. : High),Foot,Across,Front,Tall,Dice.Range(13.,19.),Kind==1 || Dice.Roll()<.6 ? 2.2 : 0.,Colour);
				M.Block(ECover::Stone,Foot+Up()*2.,Right,Ahead,Up(),Half+13.,17.,15.,4.,1.5,M.Vary(Colour,.14));
			}
			else if(Kind==3)                                    // broken off, the head lies in the grass
			{
				M.Slab(Outline(3,Half,High*1.15),Foot,Across,Front,Tall,16.,0.,Colour);
				const FPoint P=At(F,D-Dice.Range(75.,120.),W+Dice.Range(-26.,26.));
				const FPoint N=Slope(P.X,P.Y);
				const FPoint L=(Ahead*-1.+Right*Dice.Range(-.5,.5)).Unit(),X=N.Cross(L).Unit(),Z=X.Cross(N);
				auto Lost=Outline(Dice.Pick(0,2),Half,High*.62);
				for(auto& Q:Lost) if(Q.Z<0.) Q.Z=Q.R>0. ? 2. : 11.;
				M.Slab(Lost,P+N*7.,X,N,Z,15.,2.2,Colour);
			}
			else                                                // a cross, sometimes with a ring
			{
				const double H=Dice.Range(150.,215.),T=11.;
				const bool Ringed=Dice.Roll()<.5;
				M.Block(ECover::Stone,Foot+Up()*8.,Right,Ahead,Up(),40.,30.,20.,5.,2.,Colour);
				M.Block(ECover::Stone,Foot+Up()*34.,Right,Ahead,Up(),29.,21.,9.,4.,1.2,M.Vary(Colour,.1));
				const FPoint Hub=Foot+Tall*(H*.72);
				M.Block(ECover::Stone,Foot+Tall*(H*.5+18.),Across,Front,Tall,12.,T,H*.5-14.,3.2,1.4,Colour);
				const bool Lame=Dice.Roll()<.3;                 // one arm has gone
				M.Block(ECover::Stone,Hub+Across*(Lame ? 14. : 0.),Across,Front,Tall,Lame ? 27. : 41.,T*.94,11.,3.2,1.4,Colour);
				if(Ringed) for(int K=0;K<16;++K)
				{
					const double A=2.*Pi*(K+.5)/16.;
					if(Lame && K>5 && K<10) continue;
					const FPoint Out=Across*std::cos(A)+Tall*std::sin(A),Way=Tall*std::cos(A)-Across*std::sin(A);
					M.Block(ECover::Stone,Hub+Out*27.,Way,Front,Out,5.8,T*.6,3.6,1.2,.3,Colour);
				}
			}
			Stop(Foot,Half*.9,120.);
			const double Out=Dug ? 128. : 112.;
			const FPoint Bed=At(F,D-Out,W);
			Heap(M,Bed,Ahead,Dug ? 142. : 104.,Dug ? 88. : 50.,Dug ? Dice.Range(34.,46.) : Dice.Range(15.,30.),Dug);
			if(Dug)
			{
				// The lid was pushed off from below, and roots hang into the hole.
				for(int K=0;K<3;++K)
				{
					const FPoint P=At(F,D-Out+(K-1)*82.+Dice.Range(-15.,15.),W+(K%2 ? 1. : -1.)*Dice.Range(58.,84.));
					const double A=Turn+Dice.Range(-.8,.8);
					const FPoint X{std::cos(A)*.94,std::sin(A)*.94,(K%2 ? 1. : -1.)*.34},Y0{-std::sin(A),std::cos(A),0.};
					const FPoint Y=(Y0+Up()*Dice.Range(-.3,.3)).Unit(),Xn=(X-Y*X.Dot(Y)).Unit();
					M.Block(ECover::Stone,P+Up()*30.,Xn,Y,Xn.Cross(Y),52.,33.,7.5,3.,5.,M.Vary(Colour,.14));
				}
				for(int K=0;K<9;++K)
				{
					const double A=Dice.Range(0.,2.*Pi);
					std::vector<FPoint> Line;
					for(int J=0;J<6;++J)
					{
						const double R=1.12-.2*J;
						const FPoint Q=Bed+Ahead*(142.*R*std::cos(A+J*.07))+Right*(88.*R*std::sin(A+J*.07));
						Line.push_back(Ground(Q.X,Q.Y)+Up()*(J==0 ? -5. : J==1 ? 24. : J==2 ? 43. : J==3 ? 25. : 5.)+Right*Dice.Range(-7.,7.));
					}
					M.Tube(ECover::Wood,Line,Dice.Range(2.2,4.6),.9,5,M.Vary(Vine,.3));
				}
			}
			else if(Dice.Roll()<.3)                             // kerb stones around the bed
				for(int S:{-1,1}) for(int K=0;K<3;++K)
				{
					if(Dice.Roll()<.2) continue;
					const FPoint P=At(F,D-40.-K*62.,W+S*56.);
					M.Block(ECover::Stone,P+Up()*3.,(Ahead+Right*Dice.Range(-.08,.08)).Unit(),Right,Up(),29.,7.,11.,2.5,1.5,M.Vary(Colour,.18));
				}
			if(Dice.Roll()<.55) Strew(EGrowth::MossTuft,F.X(D-Dice.Range(0.,40.),W+Dice.Range(-50.,50.)),F.Y(D,W),Dice.Range(.7,1.2),Dice);
			if(Dice.Roll()<.35) Strew(EGrowth::IvyBed,F.X(D+20.,W+Dice.Range(-30.,30.)),F.Y(D+20.,W+Dice.Range(-30.,30.)),Dice.Range(.5,.85),Dice,-4.);
		}

		void Railing(FMason& M,const FPoint& A,const FPoint& B)
		{
			const FPoint Flat{B.X-A.X,B.Y-A.Y,0.};
			const double Length=Flat.Size();
			const FPoint Way=Flat.Unit(),Side=Up().Cross(Way);
			for(double L=0.;L<Length;L+=62.)
			{
				const FPoint P=Ground(A.X+Way.X*(L+31.),A.Y+Way.Y*(L+31.));
				M.Block(ECover::Stone,P+Up()*5.,Way,Side,Up(),30.,17.,24.,4.,2.,M.Vary(Mix(Grey,Mossy,M.Dice.Roll()*.45),.2));
			}
			const double Sag=M.Dice.Range(-.12,.12);
			for(double H:{52.,132.})
			{
				const FPoint P=Ground(A.X,A.Y),Q=Ground(B.X,B.Y);
				M.Tube(ECover::Iron,{P+Up()*H,(P+Q)*.5+Up()*(H-3.)+Side*(Sag*H),Q+Up()*H},1.9,1.9,4,M.Vary(Rust,.2));
			}
			for(double L=9.;L<Length;L+=15.5)
			{
				if(M.Dice.Roll()<.09) continue;
				const FPoint P=Ground(A.X+Way.X*L,A.Y+Way.Y*L);
				const double Lean=Sag*4.*(L/Length)*(1.-L/Length),High=M.Dice.Range(146.,156.);
				const FPoint T=(Up()+Side*Lean+Way*M.Dice.Range(-.03,.03)).Unit();
				M.Lathe(ECover::Iron,P+Up()*24.,T,{{1.3,0.},{1.3,High-24.},{3.1,High-19.},{.2,High-4.}},4,M.Vary(Rust,.25));
			}
			for(double L=0.;L<=Length;L+=70.) Stop(Ground(A.X+Way.X*L,A.Y+Way.Y*L),34.,150.);
		}

		void GatePier(FMason& M,const FFrame& F,double D,double W)
		{
			const FPoint P=At(F,D,W);
			double Z=-30.;
			for(int K=0;K<7;++K)
			{
				const double H=K==0 ? 34. : 32.;
				M.Block(ECover::Stone,P+Up()*(Z+H*.5),F.Ahead(),F.Right(),Up(),K==0 ? 41. : 34.,K==0 ? 41. : 34.,H*.5,3.5,1.6,M.Vary(Mix(Pale,Mossy,M.Dice.Roll()*.4),.17));
				Z+=H;
			}
			M.Block(ECover::Stone,P+Up()*(Z+7.),F.Ahead(),F.Right(),Up(),43.,43.,7.,3.,1.,M.Vary(Pale,.12));
			M.Lathe(ECover::Stone,P+Up()*(Z+14.),Up(),{{30.,0.},{22.,5.},{12.,9.},{12.,15.},{23.,23.},{28.,35.},{23.,47.},{10.,54.},{1.,57.}},12,M.Vary(Pale,.12));
			Stop(P,50.,260.);
		}

		void Graveyard(const FPoint& Site,double Yaw)
		{
			FDice Dice(23117);
			const FFrame F(Site,Yaw);
			// Graves in old, uneven rows on both sides of the walk.
			int Number=0;
			for(int Row=0;Row<11;++Row)
			{
				const double D0=140.+Row*395.;
				for(int S:{-1,1})
				{
					FPart& Part=Open(At(F,D0,S*1100.),Row<8 ? 13000. : 11000.);
					FMason M{Part,Dice};
					for(int K=0;K<5;++K)
					{
						const double D=D0+Dice.Range(-62.,62.)+(K%2)*46.,W=S*(385.+K*315.+Dice.Range(-48.,48.));
						const double Chance=Dice.Roll();
						++Number;
						if(Chance<.07+.04*K || !Clear(F,D,W,70.) || !Clear(F,D-130.,W,70.)) continue;
						// Open graves lie close to the walk, where the traveller sees them.
						const bool Dug=(S>0 && ((Row==2 && K==0) || (Row==6 && K==1))) || (S<0 && ((Row==4 && K==0) || (Row==8 && K==0)));
						Grave(M,F,D,W,Dug ? 5 : Number%5==0 ? 4 : Dice.Roll()<.17 ? 3 : Dice.Pick(0,2));
					}
				}
			}
			// Low wall with rusted railings, and a gate the walk goes through.
			for(int S:{-1,1})
			{
				{
					FPart& Part=Open(At(F,-520.,S*900.),13000.);
					FMason M{Part,Dice};
					GatePier(M,F,-520.,S*225.);
					for(int K=0;K<4;++K)
					{
						const double W0=270.+K*390.,W1=W0+366.;
						if(K==2 && S<0) continue;                           // fallen
						if(!Clear(F,-520.,S*(W0+180.),190.)) continue;
						Railing(M,At(F,-520.,S*W0),At(F,-520.,S*W1));
						if(K%2==1) GatePier(M,F,-520.,S*(W1+30.));
					}
					// One leaf of the gate still hangs, half open.
					if(S>0)
					{
						const FPoint P=At(F,-520.,186.),Way=(F.Ahead()*.86-F.Right()*.5).Unit();
						for(double H:{22.,96.,168.}) M.Tube(ECover::Iron,{P+Up()*H,P+Way*162.+Up()*(H-9.)},2.3,2.3,4,Rust);
						for(int K=0;K<=10;++K)
							M.Lathe(ECover::Iron,P+Way*(K*16.2)+Up()*(12.-K*.9),Up(),{{1.5,0.},{1.5,168.+18.*std::sin(K*.314)},{3.4,174.+18.*std::sin(K*.314)},{.2,192.+18.*std::sin(K*.314)}},4,M.Vary(Rust,.25));
					}
				}
				for(int K=0;K<5;++K)
				{
					const double D0=-480.+K*880.;
					FPart& Part=Open(At(F,D0+400.,S*2010.),11000.);
					FMason M{Part,Dice};
					for(int J=0;J<2;++J)
					{
						const double A=D0+J*430.,B=A+400.;
						if((K*2+J)%7==3 || !Clear(F,(A+B)*.5,S*2010.,210.)) continue;
						Railing(M,At(F,A,S*2010.),At(F,B,S*2010.));
					}
				}
			}
			Tomb(F,Dice);
			// The old dead trees lean over the walk like the picture's.
			struct FOld { EGrowth Kind; double D,W,Turn,Scale; };
			for(const FOld& T:{FOld{EGrowth::DeadTree,260.,-700.,60.,1.3},FOld{EGrowth::DeadTree,420.,760.,215.,1.2},FOld{EGrowth::DeadTree,1560.,-1180.,20.,1.05},FOld{EGrowth::DeadTree,2380.,1020.,310.,1.15},
				FOld{EGrowth::DeadTree,3050.,-900.,140.,1.},FOld{EGrowth::Haunted0,2900.,1900.,250.,.6},FOld{EGrowth::Haunted2,1500.,-2350.,190.,.7},FOld{EGrowth::DeadTree,4150.,760.,85.,1.25},FOld{EGrowth::DeadTree,-520.,1650.,300.,.9}})
			{
				if(!Clear(F,T.D,T.W,60.)) continue;
				const double Girth=T.Kind==EGrowth::DeadTree ? 120. : 190.;
				Grow(T.Kind,At(F,T.D,T.W),F.Yaw+T.Turn,T.Scale,26.,Girth*T.Scale,1500.*T.Scale);
				for(int K=0;K<5;++K)
				{
					const double A=Dice.Range(0.,2.*Pi),R=Dice.Range(150.,330.);
					Strew(K%2 ? EGrowth::Tangle : EGrowth::RootsA,F.X(T.D+R*std::cos(A),T.W+R*std::sin(A)),F.Y(T.D+R*std::cos(A),T.W+R*std::sin(A)),Dice.Range(.7,1.05),Dice,6.);
				}
			}
			// Broken slabs of the old walk, sunk in the mud, with roots grown across them.
			for(int Run=0;Run<5;++Run)
			{
				const double D0=-460.+Run*1000.;
				FPart& Part=Open(At(F,D0+500.,0.),8000.,false);
				FMason M{Part,Dice};
				for(int K=0;K<46;++K)
				{
					const double D=D0+Dice.Range(0.,1000.),W=Dice.Range(-300.,300.);
					if(!Clear(F,D,W,30.)) continue;
					const FPoint P=At(F,D,W),N=(Slope(P.X,P.Y)+F.Ahead()*Dice.Range(-.05,.05)+F.Right()*Dice.Range(-.05,.05)).Unit();
					const double A=Dice.Range(-.5,.5);
					const FPoint AX=F.Ahead()*std::cos(A)+F.Right()*std::sin(A),X=(AX-N*AX.Dot(N)).Unit();
					M.Block(ECover::Stone,P-Up()*Dice.Range(1.8,4.8),X,N.Cross(X),N,Dice.Range(16.,46.),Dice.Range(14.,36.),6.,2.6,3.6,M.Vary(Mix(Grey,Mossy,Dice.Roll()*.6),.28));
				}
			}
			// Dead fern and trailing root thicken towards the feet of the trees.
			for(int K=0;K<520;++K)
			{
				const double Hand=Dice.Roll()<.5 ? -1. : 1.,D=Dice.Range(-650.,4600.),W=Hand*(290.+1500.*std::pow(Dice.Roll(),1.5));
				if(!Clear(F,D,W,30.) || Drift(D/330.,W/330.,99)<.42) continue;
				const double Q=Dice.Roll();
				Strew(Q<.46 ? EGrowth::FernLow : Q<.66 ? EGrowth::MossTuft : Q<.8 ? EGrowth::RootsA : Q<.92 ? EGrowth::Tangle : EGrowth::FernBig,F.X(D,W),F.Y(D,W),Dice.Range(.7,1.3),Dice);
			}
			for(int K=0;K<30;++K)
			{
				const double D=Dice.Range(-420.,4400.),W=(K%2 ? 1. : -1.)*Dice.Range(330.,1250.);
				if(!Clear(F,D,W,45.)) continue;
				Strew(K%3 ? EGrowth::Tangle : EGrowth::Log,F.X(D,W),F.Y(D,W),K%3 ? Dice.Range(1.1,1.7) : Dice.Range(.4,.62),Dice,5.);
			}
			for(int K=0;K<420;++K)
			{
				const double D=Dice.Range(-700.,4700.),W=Dice.Range(-1950.,1950.);
				if(!Clear(F,D,W,30.)) continue;
				const bool Walk=std::fabs(W)<260.;
				const double Q=Dice.Roll();
				const EGrowth Kind=Q<.3 ? EGrowth::Litter : Q<.52 ? EGrowth::Debris : Q<.66 ? EGrowth::TangleLow : Q<.74 ? EGrowth::RootsB
					: Walk ? EGrowth::Litter : Q<.85 ? EGrowth::Creeper : Q<.95 ? EGrowth::FernLow : EGrowth::Log;
				Strew(Kind,F.X(D,W),F.Y(D,W),Kind==EGrowth::Log ? .42 : Dice.Range(.7,1.25),Dice);
			}
			for(const auto& L:{FPoint{-420.,-330.,0.},FPoint{2150.,372.,0.}})
				Plan.Lamps.push_back({At(F,L.X,L.Y),F.Yaw+(L.Y<0. ? 90. : -90.)});
		}

		// A small tomb house at the end of the walk, its door broken in.
		void Tomb(const FFrame& F,FDice& Dice)
		{
			const double D=4700.,HalfW=235.,Deep=430.,Tall=300.;
			if(!Clear(F,D+Deep*.5,0.,300.)) return;
			FPart& Part=Open(At(F,D+Deep*.5,0.),16000.);
			FMason M{Part,Dice};
			double Low=1.e9,High=-1.e9;
			for(double A:{0.,Deep}) for(double B:{-HalfW,HalfW}) { const double Z=At(F,D+A,B).Z; Low=std::fmin(Low,Z); High=std::fmax(High,Z); }
			const double Floor=std::fmax(High+12.,At(F,D,0.).Z+36.);
			auto P=[&](double A,double B,double Z){ return FPoint{F.X(D+A,B),F.Y(D+A,B),Floor+Z}; };
			const double Base=Low-Floor-40.;
			const FTint Colour=Mix(Pale,Mossy,.12);
			auto Whole=[&](double Z){ return [Z](double){ return Z; }; };
			auto Solid=[](double&,double&,double){ return true; };
			auto Door=[&](double& A,double& B,double Z)
			{
				const double O=Opening(118.,74.,0.,Z-150.),C=HalfW;
				if(Z<-2. || O<=0. || B<=C-O || A>=C+O) return true;
				if((A+B)*.5<C) B=std::fmin(B,C-O); else A=std::fmax(A,C+O);
				return B-A>9.;
			};
			auto Gable=[&](double X){ return Tall+std::fmax(0.,175.*(1.-std::fabs(X-HalfW)/HalfW)); };
			Wall(M,P(0.,-HalfW,0.),F.Right(),HalfW*2.,44.,Base,Gable,Door,31.,Colour,.5);
			Wall(M,P(Deep,-HalfW,0.),F.Right(),HalfW*2.,44.,Base,Gable,Solid,31.,Colour,.5);
			for(int S:{-1,1}) Wall(M,P(22.,S*(HalfW-22.),0.),F.Ahead(),Deep-44.,44.,Base,Whole(Tall),Solid,31.,Colour,.5);
			// Everything beyond the door is black.
			M.Block(ECover::Iron,P(Deep*.5+14.,0.,Tall*.5),F.Ahead(),F.Right(),Up(),Deep*.5-62.,HalfW-46.,Tall*.5,1.,0.,Pit);
			for(int S:{-1,1}) Limb(M,P(-4.,0.,150.),F.Right(),118.,74.,24.,60.,22.,S,1.,M.Vary(Pale,.08),.3);
			for(int S:{-1,1})
			{
				for(int K=0;K<5;++K) M.Block(ECover::Stone,P(-4.,S*72.,15.+K*30.),F.Ahead(),F.Right(),Up(),29.,13.,14.6,2.5,.8,M.Vary(Pale,.13));
				// Slates of heavy stone, laid from the eaves up.
				const FPoint Way=(F.Right()*(-S*HalfW)+Up()*175.).Unit(),Normal=(Up()*HalfW+F.Right()*(S*175.)).Unit();
				const double Run=std::hypot(HalfW,175.)+26.;
				for(int R=0;R<6;++R) for(double L=-30.;L<Deep+26.;)
				{
					const double Long=Dice.Range(48.,82.);
					const FPoint C=P(L+Long*.5,S*(HalfW+18.),Tall-13.)+Way*((R+.5)*Run/6.)+Normal*(19.+R%2);
					if(!(S>0 && R>2 && L>180. && L<300.)) M.Block(ECover::Stone,C,F.Ahead(),Way,Normal,Long*.5,Run/12.+7.,6.,2.5,1.4,M.Vary(Mix(Grey,Mossy,Dice.Roll()*.7),.2));
					L+=Long;
				}
				Climb(M,P(-24.,S*170.,-20.),F.Ahead()*-1.,F.Right(),Dice.Range(230.,320.),4.6);
			}
			for(int K=0;K<4;++K)                                 // steps
				M.Block(ECover::Stone,P(-44.-K*32.,0.,-6.-K*(Floor-At(F,D-160.,0.).Z)/4.),F.Right(),F.Ahead(),Up(),104.+K*9.,24.,13.,4.,2.,M.Vary(Pale,.15));
			M.Block(ECover::Stone,P(-8.,0.,Tall+186.),F.Right(),F.Ahead(),Up(),30.,26.,9.,3.,1.,Pale);
			M.Block(ECover::Stone,P(-8.,0.,Tall+228.),F.Right(),F.Ahead(),Up(),8.,8.,40.,2.4,.8,Pale);
			M.Block(ECover::Stone,P(-8.,0.,Tall+240.),F.Right(),F.Ahead(),Up(),27.,7.6,8.,2.4,.8,Pale);
			M.Block(ECover::Iron,P(-52.,58.,84.),(F.Ahead()*.93+F.Right()*.37).Unit(),(F.Right()*.93-F.Ahead()*.37).Unit(),Up(),50.,4.,92.,1.,1.,Rust);
			for(double A=40.;A<Deep;A+=95.) for(double B:{-HalfW+30.,-75.,75.,HalfW-30.}) Stop(P(A,B,-Floor+At(F,D+A,B).Z),78.,Tall+150.);
			Stop(At(F,D+30.,0.),70.,Tall);
			for(int S:{-1,1}) Rubble(M,F.X(D-110.,S*290.),F.Y(D-110.,S*290.),130.,6,24.,Pale,.5);
		}

		// ---- Veiled Ruins ------------------------------------------------------

		void Cloister(const FPoint& Site,double Yaw)
		{
			FDice Dice(25841);
			const FFrame F(Site,Yaw);
			constexpr int Bays=7;
			constexpr double Pitch=500.,Nave=655.,Aisle=1130.,Start=420.,Spring=345.;
			const double Span=Pitch-92.,R=Span*.86,Crown=std::sqrt(R*R-(R-Span*.5)*(R-Span*.5));
			// How much of each bay's two arch limbs and of the wall above still stands.
			const double Limbs[2][Bays][2]={{{1.,1.},{1.,1.},{1.,.42},{.0,1.},{1.,1.},{.55,.0},{.0,.3}},{{1.,1.},{1.,.5},{.36,1.},{1.,1.},{1.,1.},{1.,.6},{.3,.0}}};
			for(int Hand=0;Hand<2;++Hand)
			{
				const double S=Hand ? 1. : -1.;
				double Level=0.;
				for(int K=0;K<=Bays;++K) Level+=At(F,Start+K*Pitch,S*Nave).Z/(Bays+1);
				Level+=Spring;
				auto Height=[&](double D)
				{
					// Ragged crest: high where the arches are whole, low beside a gap.
					const double T=(D-Start)/Pitch;
					const int B=int(std::fmin(Bays-1.,std::fmax(0.,std::floor(T))));
					const double Q=T-B,L=Limbs[Hand][B][Q<.5 ? 0 : 1];
					const double Near=Smooth(.0,.5,Q<.5 ? Q : 1.-Q);
					const double Full=Crown+92.+120.*Drift(D/310.,Hand*9.+1.,41)-46.*Drift(D/70.,3.,43);
					return L>=.99 ? Full : Full*std::fmax(0.,L-.12)*(1.-.75*Near)-20.;
				};
				for(int K=0;K<=Bays;++K)
				{
					const double D=Start+K*Pitch;
					const FPoint Foot=At(F,D,S*Nave);
					const double Left=K ? Limbs[Hand][K-1][1] : 0.,Right=K<Bays ? Limbs[Hand][K][0] : 0.;
					const bool Head=Left>.2 || Right>.2;
					const double Tall=Head ? Level-Foot.Z : Dice.Range(120.,235.);
					FPart& Part=Open(Foot,20000.);
					FMason M{Part,Dice};
					Pier(M,Foot,Tall,Head,Mix(Pale,Mossy,Dice.Range(.02,.2)),F.Yaw*Pi/180.);
					Stop(Foot,64.,Head ? 700. : Tall);
					Rubble(M,F.X(D+Dice.Range(-60.,60.),S*(Nave-85.)),F.Y(D,S*(Nave-85.)),150.,Head ? 5 : 12,30.,Pale,.55);
					Wind(M,Foot,43.,Tall*(Head ? .97 : .8),Dice.Range(4.2,7.4));
					// Springers of the lost vault, broken off over the nave and the aisle.
					if(Head) for(int Q:{-1,1})
					{
						const FPoint Way=(F.Right()*(S*Q)+F.Ahead()*Dice.Range(-.12,.12)).Unit();
						Limb(M,FPoint{Foot.X,Foot.Y,Level}+Way*(Q>0 ? 235. : 330.),Way*-1.,Q>0 ? 420. : 610.,Q>0 ? 330. : 470.,24.,26.,34.,1,Q>0 ? Dice.Range(.4,1.) : Dice.Range(.24,.6),Grey,.3);
					}
					if(K==Bays) break;
					// The arch of this bay: a heavy outer order and a slimmer inner one.
					const FPoint Mid=(Foot+At(F,D+Pitch,S*Nave))*.5,Centre{Mid.X,Mid.Y,Level};
					for(int Side:{-1,1})
					{
						const double Whole=Limbs[Hand][K][Side<0 ? 0 : 1];
						if(Whole<=0.) continue;
						Limb(M,Centre,F.Ahead(),Span,R,27.,40.,27.,Side,Whole,Pale,.35);
						Limb(M,Centre,F.Ahead(),Span+54.,R+27.,25.,74.,32.,Side,Whole,Grey,.45);
					}
					const FPoint WallFoot{F.X(D,S*Nave),F.Y(D,S*Nave),Level};
					Wall(M,WallFoot,F.Ahead(),Pitch,62.,2.,[&](double X){ return Height(D+X); },
						[&](double& A,double& B,double Z)
						{
							const double O=Opening(Span,R,50.,Z);
							const double C=Pitch*.5;
							if(O<=0. || B<=C-O || A>=C+O) return true;
							if((A+B)*.5<C) B=std::fmin(B,C-O); else A=std::fmax(A,C+O);
							return B-A>8.;
						},33.,Grey,.6);
				}
				// Back wall of the aisle with narrow windows.
				for(int K=0;K<Bays;++K)
				{
					const double D=Start+K*Pitch;
					const FPoint Foot=At(F,D,S*Aisle);
					if(!Clear(F,D+Pitch*.5,S*Aisle,150.)) continue;
					FPart& Part=Open(Foot,18000.);
					FMason M{Part,Dice};
					const double Ruin=(Hand+K)%4==2 ? .34 : 1.;
					auto Crest=[&](double X){ return Ruin*(640.+190.*Drift((D+X)/420.,Hand*5.,51)-80.*Drift((D+X)/75.,Hand*5.,53)); };
					Wall(M,Foot,F.Ahead(),Pitch,58.,-70.,Crest,[&](double& A,double& B,double Z)
					{
						const double O=Z<128. ? 0. : Opening(112.,98.,0.,Z-300.),C=Pitch*.5;
						if(O<=0. || B<=C-O || A>=C+O) return true;
						if((A+B)*.5<C) B=std::fmin(B,C-O); else A=std::fmax(A,C+O);
						return B-A>8.;
					},36.,Grey,.65);
					if(Ruin>.9)
					{
						for(int Side:{-1,1}) Limb(M,Foot+F.Ahead()*(Pitch*.5)+Up()*300.,F.Ahead(),112.,98.,19.,66.,21.,Side,1.,Pale,.3);
						M.Block(ECover::Stone,Foot+F.Ahead()*(Pitch*.5)+Up()*124.,F.Ahead(),F.Right(),Up(),72.,37.,8.,3.,1.,M.Vary(Pale,.1));
					}
					else Rubble(M,F.X(D+250.,S*(Aisle-110.)),F.Y(D+250.,S*(Aisle-110.)),240.,16,40.,Grey,.6);
					Cover(Foot-F.Right()*(S*30.),F.Ahead(),F.Right()*-S,Pitch,20.,Ruin*360.,5,Dice);
					for(int V=0;V<3;++V) Climb(M,Foot+F.Ahead()*Dice.Range(20.,Pitch-20.)-F.Right()*(S*31.),F.Right()*-S,F.Ahead(),Ruin*Dice.Range(200.,430.),Dice.Range(2.2,4.4));
					for(double X=0.;X<Pitch;X+=85.) Stop(At(F,D+X,S*Aisle),48.,Ruin*500.);
				}
			}
			// The far wall: a portal below, half of a great window above.
			{
				const double D=Start+Bays*Pitch+330.;
				const FPoint Foot{F.X(D,-900.),F.Y(D,-900.),At(F,D,0.).Z};
				FPart& Part=Open(At(F,D,0.),30000.);
				FMason M{Part,Dice};
				auto Crest=[&](double X){ const double W=X-900.; return (W<120. ? 1010.-std::fabs(W+230.)*.62 : 1010.-350.*.62-(W-120.)*.93)+130.*(Drift(X/160.,2.,61)-.5)+50.*(Drift(X/48.,2.,62)-.5); };
				Wall(M,Foot,F.Right(),1800.,86.,-150.,Crest,[&](double& A,double& B,double Z)
				{
					const double C=900.;
					double O=Z<0. ? 0. : Opening(270.,215.,0.,Z-225.);
					if(Z>470.) O=Opening(430.,360.,0.,Z-640.);
					if(O<=0. || B<=C-O || A>=C+O) return true;
					if((A+B)*.5<C) B=std::fmin(B,C-O); else A=std::fmax(A,C+O);
					return B-A>8.;
				},39.,Grey,.6);
				const FPoint Mid{F.X(D,0.),F.Y(D,0.),Foot.Z};
				for(int Side:{-1,1})
				{
					Limb(M,Mid+Up()*225.,F.Right(),270.,215.,30.,112.,29.,Side,1.,Pale,.35);
					Limb(M,Mid+Up()*640.,F.Right(),430.,360.,29.,104.,31.,Side,Side<0 ? 1. : .34,Pale,.4);
					for(int K=0;K<7;++K) M.Block(ECover::Stone,Mid+F.Right()*(Side*150.)+Up()*(15.+K*31.),F.Ahead(),F.Right(),Up(),56.,16.,15.,3.,.9,M.Vary(Pale,.13));
					Rubble(M,F.X(D-190.,Side*520.),F.Y(D-190.,Side*520.),340.,Side>0 ? 34 : 16,52.,Grey,.6);
					for(double W=205.;W<900.;W+=88.) Stop(At(F,D,Side*W),56.,500.);
				}
				for(int V=0;V<7;++V) { const double W=(V%2 ? 1. : -1.)*Dice.Range(230.,760.); Climb(M,At(F,D-45.,W),F.Ahead()*-1.,F.Right(),Dice.Range(260.,600.),Dice.Range(3.,6.)); }
			}
			// Broken paving, thinner where the grass has taken it.
			for(int K=0;K<Bays+1;++K)
			{
				const double D0=60.+K*Pitch;
				FPart& Part=Open(At(F,D0+250.,0.),8000.,false);
				FMason M{Part,Dice};
				for(double D=D0;D<D0+Pitch;D+=96.) for(double W=-560.+Dice.Range(-20.,20.);W<590.;W+=118.)
				{
					const double Keep=.80-.62*Smooth(150.,620.,std::fabs(W))+.5*(Drift(D/260.,W/260.,71)-.5);
					if(Dice.Roll()>Keep) continue;
					const FPoint P=At(F,D+Dice.Range(-7.,7.),W+Dice.Range(-7.,7.));
					const FPoint N=(Slope(P.X,P.Y)+F.Ahead()*Dice.Range(-.028,.028)+F.Right()*Dice.Range(-.028,.028)).Unit();
					const FPoint AX=(F.Ahead()+F.Right()*Dice.Range(-.08,.08)).Unit(),X=(AX-N*AX.Dot(N)).Unit();
					const bool Heaved=Dice.Roll()<.07;
					M.Block(ECover::Stone,P+Up()*(Heaved ? 3. : Dice.Range(-5.6,-3.4)),X,N.Cross(X),Heaved ? (N+X*.16).Unit() : N,Dice.Range(38.,46.),Dice.Range(46.,57.),6.,2.6,2.6,M.Vary(Mix(Grey,Mossy,Dice.Roll()*.55),.25));
				}
			}
			struct FOld { EGrowth Kind; double D,W,Turn,Scale; };
			for(const FOld& T:{FOld{EGrowth::DeadTree,900.,-1520.,40.,.95},FOld{EGrowth::DeadTree,2620.,1500.,200.,1.},FOld{EGrowth::Haunted0,3350.,-1560.,75.,.62},FOld{EGrowth::DeadTree,4720.,700.,120.,1.05},FOld{EGrowth::DeadTree,2170.,-890.,250.,.6}})
				if(Clear(F,T.D,T.W,60.)) Grow(T.Kind,At(F,T.D,T.W),F.Yaw+T.Turn,T.Scale,24.,125.*T.Scale,1400.*T.Scale);
			for(int K=0;K<190;++K)
			{
				const double D=Dice.Range(-200.,4400.),W=(Dice.Roll()<.5 ? -1. : 1.)*Dice.Range(330.,1090.);
				if(!Clear(F,D,W,20.)) continue;
				const double Q=Dice.Roll();
				const EGrowth Kind=Q<.22 ? EGrowth::Creeper : Q<.4 ? EGrowth::MossTuft : Q<.52 ? EGrowth::IvyBed : Q<.66 ? EGrowth::Litter : Q<.78 ? EGrowth::Debris : Q<.9 ? EGrowth::FernLow : EGrowth::TangleLow;
				Strew(Kind,F.X(D,W),F.Y(D,W),Dice.Range(.7,1.25),Dice);
			}
			for(const auto& L:{FPoint{250.,-455.,0.},FPoint{2700.,455.,0.}})
				Plan.Lamps.push_back({At(F,L.X,L.Y),F.Yaw+(L.Y<0. ? 90. : -90.)});
		}

		// ---- the arch beside the Alder Water -----------------------------------

		// River: centre line, half width and surface height, in the order of the current.
		struct FBend { FPoint P; double Half; };

		void Arch(const std::vector<FBend>& River)
		{
			FDice Dice(30911);
			const FFrame F({ArchX,ArchY,Land.Elevation(ArchX,ArchY)},ArchYaw);
			const FTint Old=Mix(Grey*.82,Mossy,.2);
			// Gateway on the rise: a round arch in a thick wall that falls away on both sides.
			const double GD=2750.,GW=-160.,Span=330.,Spring=270.;
			const FPoint Gate=At(F,GD,GW);
			{
				FPart& Part=Open(Gate,30000.);
				FMason M{Part,Dice};
				const double L0=760.,Length=1330.;
				const FPoint Foot=Gate-F.Right()*L0;
				auto Crest=[&](double X)
				{
					const double W=X-L0;
					const double Body=std::fabs(W)<310. ? 690.-(W>0. ? W*.25 : 0.) : W<0. ? 640.-(-W-310.)*1.05 : 560.-(W-310.)*1.9;
					return Body+190.*(Drift(X/105.,5.,81)-.5)+80.*(Drift(X/40.,5.,82)-.5);
				};
				Wall(M,Foot,F.Right(),Length,118.,-190.,Crest,[&](double& A,double& B,double Z)
				{
					const double O=Z<-30. ? 0. : Opening(Span,Span*.5,0.,Z-Spring);
					if(O<=0. || B<=L0-O || A>=L0+O) return true;
					if((A+B)*.5<L0) B=std::fmin(B,L0-O); else A=std::fmax(A,L0+O);
					return B-A>8.;
				},49.,Old,1.);
				Crown(Foot,F.Right(),Length,Crest,34,Dice);
				Cover(Foot-F.Ahead()*59.,F.Right(),F.Ahead()*-1.,420.,60.,360.,16,Dice);
				Cover(Foot+F.Right()*1010.-F.Ahead()*59.,F.Right(),F.Ahead()*-1.,260.,30.,420.,14,Dice);
				Cover(Foot+F.Right()*(L0-280.)-F.Ahead()*60.,F.Right(),F.Ahead()*-1.,110.,330.,640.,7,Dice);
				for(int S:{-1,1})
				{
					Limb(M,Gate+Up()*Spring,F.Right(),Span,Span*.5,42.,136.,31.,S,1.,Mix(Pale,Mossy,.2),.6);
					// Pilasters and a string course beside the opening.
					for(int K=0;K<11;++K) M.Block(ECover::Stone,Gate+F.Right()*(S*(Span*.5+74.))+Up()*(-18.+K*41.),F.Right(),F.Ahead(),Up(),31.,75.,20.,4.,1.6,M.Vary(Mix(Old,Mossy,Dice.Roll()*.4),.2));
					M.Block(ECover::Stone,Gate+F.Right()*(S*(Span*.5+72.))+Up()*438.,F.Right(),F.Ahead(),Up(),42.,82.,11.,4.,1.,M.Vary(Pale,.12));
					for(int V=0;V<4;++V) Climb(M,At(F,GD-60.,GW+S*Dice.Range(190.,470.)),F.Ahead()*-1.,F.Right(),Dice.Range(240.,540.),Dice.Range(3.,6.));
				}
				for(double X=0.;X<Length;X+=80.)
				{
					if(std::fabs(X-L0)<Span*.5+38.) continue;
					const FPoint P=Foot+F.Right()*X;
					Stop(Ground(P.X,P.Y),62.,std::fmax(120.,Crest(X)));
				}
				Rubble(M,F.X(GD-40.,GW-720.),F.Y(GD-40.,GW-720.),330.,46,66.,Old,1.);
				Rubble(M,F.X(GD-70.,GW-430.),F.Y(GD-70.,GW-430.),170.,18,48.,Old,1.);
				Rubble(M,F.X(GD-80.,GW+330.),F.Y(GD-80.,GW+330.),150.,16,46.,Old,1.);
				Rubble(M,F.X(GD-120.,GW+520.),F.Y(GD-120.,GW+520.),260.,22,52.,Old,1.);
			}
			// A second, smaller arch seen through the first.
			{
				const double D=4050.,W=-250.;
				const FPoint Mid=At(F,D,W);
				FPart& Part=Open(Mid,16000.);
				FMason M{Part,Dice};
				const FPoint Foot=Mid-F.Right()*420.;
				Wall(M,Foot,F.Right(),820.,92.,-160.,[&](double X){ return 470.-std::fabs(X-380.)*.62+70.*(Drift(X/95.,1.,85)-.5); },[&](double& A,double& B,double Z)
				{
					const double O=Z<-30. ? 0. : Opening(230.,115.,0.,Z-215.);
					if(O<=0. || B<=420.-O || A>=420.+O) return true;
					if((A+B)*.5<420.) B=std::fmin(B,420.-O); else A=std::fmax(A,420.+O);
					return B-A>8.;
				},36.,Old,1.);
				for(int S:{-1,1})
				{
					Limb(M,Mid+Up()*215.,F.Right(),230.,115.,32.,106.,28.,S,1.,Mix(Pale,Mossy,.25),.7);
					for(double X=165.;X<430.;X+=82.) Stop(At(F,D,W+S*X),56.,350.);
				}
			}
			Keep(F,3750.,470.,Dice,Old);
			// Worn steps from the path up to the gate.
			{
				FPart& Part=Open(At(F,2200.,GW),9000.);
				FMason M{Part,Dice};
				for(int K=0;K<15;++K)
				{
					const double T=K/14.,D=1660.+K*66.,W=GW*Smooth(0.,1.,T)+(1.-T)*30.+Dice.Range(-9.,9.);
					const FPoint P=At(F,D,W);
					for(int J=-1;J<=1;++J)
					{
						if(Dice.Roll()<.1) continue;
						const FPoint Q=P+F.Right()*(J*94.+Dice.Range(-8.,8.));
						M.Block(ECover::Stone,FPoint{Q.X,Q.Y,(P.Z*.6+Land.Elevation(Q.X,Q.Y)*.4)-6.},(F.Right()+F.Ahead()*Dice.Range(-.09,.09)).Unit(),(F.Ahead()-F.Right()*Dice.Range(-.09,.09)).Unit(),Up(),Dice.Range(41.,48.),Dice.Range(28.,36.),13.,5.,3.4,M.Vary(Mix(Pale,Mossy,Dice.Roll()*(J ? .8 : .3)),.2));
					}
				}
			}
			// Mossy crags between the path and the water, and on the far bank.
			struct FRock { double D,W,Size,Tall; };
			const FRock Crags[]={{760.,620.,150.,.8},{980.,470.,105.,.7},{1240.,690.,190.,.95},{1440.,520.,120.,.75},{1720.,800.,210.,1.05},{2010.,640.,170.,1.},{2320.,820.,230.,1.1},{2640.,700.,150.,.9},
				{540.,-520.,170.,.8},{820.,-680.,120.,.8},{300.,560.,95.,.65},{3000.,930.,210.,1.},{1560.,-560.,130.,.7},{1080.,2350.,190.,.9},{1760.,2420.,230.,1.},{2480.,2330.,170.,.9},{620.,2460.,150.,.8},{3300.,2280.,240.,1.}};
			for(const FRock& C:Crags)
			{
				const FPoint P=At(F,C.D,C.W);
				FPart& Part=Open(P,15000.);
				FMason M{Part,Dice};
				const double Turn=Dice.Range(0.,Pi);
				M.Crag(P+Up()*(C.Size*C.Tall*.12),Turn,C.Size,C.Size*Dice.Range(.62,.85),C.Size*C.Tall*.72,1.,Grey);
				Stop(P,C.Size*.68,C.Size*C.Tall);
				for(int K=0;K<4;++K)
				{
					const double A=Dice.Range(0.,2.*Pi),R=C.Size*Dice.Range(.8,1.35),Q=C.Size*Dice.Range(.22,.5);
					const FPoint G=Ground(P.X+R*std::cos(A),P.Y+R*std::sin(A));
					M.Crag(G+Up()*(Q*.1),Dice.Range(0.,Pi),Q,Q*.75,Q*.66,1.,Grey);
				}
				for(int K=0;K<4;++K)
				{
					const double A=Dice.Range(0.,2.*Pi),R=C.Size*Dice.Range(.85,1.4);
					Strew(K%2 ? EGrowth::FernBig : EGrowth::FernLow,P.X+R*std::cos(A),P.Y+R*std::sin(A),Dice.Range(.8,1.4),Dice);
				}
			}
			Rapids(River,Dice);
			Footbridge(F,1500.,River,Dice);
			Footbridge(F,4350.,River,Dice);
			// Great old trees: two that frame the arch, redwoods over the water.
			struct FOld { EGrowth Kind; double D,W,Turn,Scale,Girth; };
			for(const FOld& T:{FOld{EGrowth::Ancient0,1500.,-1060.,-110.,.62,260.},FOld{EGrowth::Ancient2,3950.,1340.,150.,.6,290.},FOld{EGrowth::Redwood,2350.,3050.,0.,.62,420.},FOld{EGrowth::Redwood,900.,3350.,120.,.55,420.},
				FOld{EGrowth::Redwood,3900.,2800.,40.,.66,420.},FOld{EGrowth::Canopy0,3450.,-1050.,0.,1.,90.},FOld{EGrowth::Canopy2,5150.,300.,70.,1.05,75.},FOld{EGrowth::Redwood,5600.,1900.,200.,.6,420.}})
			{
				Grow(T.Kind,At(F,T.D,T.W),F.Yaw+T.Turn,T.Scale,30.,T.Girth*T.Scale,2000.);
				for(int K=0;K<7;++K)
				{
					const double A=K*.9+Dice.Range(-.3,.3),R=T.Girth*T.Scale+Dice.Range(60.,210.);
					Strew(K%3==0 ? EGrowth::RootsA : K%3==1 ? EGrowth::Tangle : EGrowth::MossTuft,F.X(T.D+R*std::cos(A),T.W+R*std::sin(A)),F.Y(T.D+R*std::cos(A),T.W+R*std::sin(A)),Dice.Range(.8,1.2),Dice,5.);
				}
			}
			// Undergrowth on both banks, roots and litter over the path.
			for(int K=0;K<1900;++K)
			{
				const double D=Dice.Range(-900.,5000.),W=Dice.Range(-1500.,3000.);
				const double X=F.X(D,W),Y=F.Y(D,W);
				if(!Land.Clear(X,Y,20.)) continue;
				const double Track=std::fabs(W-(D>1660. ? GW*Smooth(1660.,2600.,D) : 0.));
				const double Q=Dice.Roll();
				if(Track<120.)
				{
					if(D<2700.) Strew(Q<.5 ? EGrowth::Litter : Q<.72 ? EGrowth::RootsB : Q<.88 ? EGrowth::RootsA : EGrowth::Debris,X,Y,Dice.Range(.6,1.),Dice);
					continue;
				}
				const EGrowth Kind=Q<.26 ? EGrowth::FernBig : Q<.46 ? EGrowth::FernLow : Q<.62 ? EGrowth::MossTuft : Q<.74 ? EGrowth::IvyBed : Q<.86 ? EGrowth::Creeper : Q<.93 ? EGrowth::Litter : Q<.985 ? EGrowth::Shrub : EGrowth::Log;
				if((Kind==EGrowth::Shrub || Kind==EGrowth::Log) && Track<420.) continue;
				Strew(Kind,X,Y,Kind==EGrowth::Shrub ? Dice.Range(.45,.8) : Kind==EGrowth::Log ? .55 : Kind==EGrowth::FernBig ? Dice.Range(1.,1.9) : Dice.Range(.8,1.45),Dice);
			}
		}

		// Two corners and a stair turret of a square keep, open to the sky.
		void Keep(const FFrame& F,double D,double W,FDice& Dice,const FTint& Colour)
		{
			const double Half=290.;
			const FPoint Mid=At(F,D,W);
			FPart& Part=Open(Mid,36000.);
			FMason M{Part,Dice};
			const FPoint Dirs[4]={F.Right(),F.Ahead(),F.Right()*-1.,F.Ahead()*-1.};
			const FPoint Corner[4]={Mid-F.Right()*Half-F.Ahead()*Half,Mid+F.Right()*Half-F.Ahead()*Half,Mid+F.Right()*Half+F.Ahead()*Half,Mid-F.Right()*Half+F.Ahead()*Half};
			const double Tops[4]={960.,1620.,1480.,1020.};
			for(int K=0;K<4;++K)
			{
				const double A=Tops[K],B=Tops[(K+1)%4];
				auto Crest=[&](double X){ const double T=X/(2.*Half); return A+(B-A)*T-(K==0 ? 210. : K==3 ? 330. : 90.)*std::sin(T*Pi)+230.*(Drift(X/110.,K*3.,91)-.5)+44.*(Drift(X/42.,K*3.,92)-.5); };
				FPoint Foot=Corner[K]; Foot.Z=Mid.Z;
				Wall(M,Foot,Dirs[K],2.*Half,84.,-230.,Crest,[&](double& P,double& Q,double Z)
				{
					const double O=K==0 && Z<380. && Z>-30. ? Opening(150.,75.,0.,Z-190.) : Z>470. && Z<700. ? Opening(74.,37.,0.,Z-620.) : Z>960. && Z<1210. ? Opening(96.,48.,0.,Z-1120.) : 0.;
					if(O<=0. || Q<=Half-O || P>=Half+O) return true;
					if((P+Q)*.5<Half) Q=std::fmin(Q,Half-O); else P=std::fmax(P,Half+O);
					return Q-P>8.;
				},38.,Colour,1.);
				for(double X=0.;X<=2.*Half;X+=92.)
				{
					if(K==0 && std::fabs(X-Half)<118.) continue;
					const FPoint P=Foot+Dirs[K]*X; Stop(Ground(P.X,P.Y),56.,600.);
				}
			}
			Cover(Corner[0]-F.Ahead()*44.,F.Right(),F.Ahead()*-1.,2.*Half,40.,620.,26,Dice);
			for(int S:{-1,1}) Limb(M,Mid-F.Ahead()*Half+Up()*190.,F.Right(),150.,75.,28.,98.,25.,S,1.,Mix(Pale,Mossy,.25),.6);
			Rubble(M,F.X(D-Half-160.,W+210.),F.Y(D-Half-160.,W+210.),270.,20,58.,Colour,1.);
			for(int V=0;V<6;++V) Climb(M,At(F,D-Half-43.,W+Dice.Range(-250.,250.)),F.Ahead()*-1.,F.Right(),Dice.Range(300.,620.),Dice.Range(3.,6.));
		}

		// The current falls in steps. Between two falls the water lies level.
		void Rapids(const std::vector<FBend>& River,FDice& Dice)
		{
			std::vector<double> Run{0.};
			for(size_t I=1;I<River.size();++I) Run.push_back(Run.back()+std::hypot(River[I].P.X-River[I-1].P.X,River[I].P.Y-River[I-1].P.Y));
			auto Find=[&](double S,FPoint& P,FPoint& Way,double& Half)
			{
				size_t I=1;
				while(I+1<Run.size() && Run[I]<S) ++I;
				const double T=(S-Run[I-1])/(Run[I]-Run[I-1]);
				P=River[I-1].P+(River[I].P-River[I-1].P)*T;
				Half=River[I-1].Half+(River[I].Half-River[I-1].Half)*T;
				Way=River[I].P-River[I-1].P; Way.Z=0.; Way=Way.Unit();
			};
			auto Flat=[&](double From,double To)
			{
				FSheet Sheet; FPoint Way0,Way1; double H0,H1;
				FPool Pool;
				Find(From,Pool.Start,Way0,H0); Find(To,Pool.End,Way1,H1);
				Pool.StartBank=FPoint{-Way0.Y,Way0.X,0.}*(H0+150.); Pool.EndBank=FPoint{-Way1.Y,Way1.X,0.}*(H1+150.);
				Sheet.Origin=Pool.Start;
				constexpr int Strips=12,Cuts=5;
				for(int R=0;R<=Cuts;++R)
				{
					const double S=From+(To-From)*R/Cuts;
					FPoint P,W; double Half;
					Find(S,P,W,Half);
					for(int K=0;K<=Strips;++K)
					{
						const double U=2.*K/Strips-1.;
						const FPoint V=P+FPoint{-W.Y,W.X,0.}*(U*(Half+150.));
						Sheet.Points.push_back(V-Sheet.Origin); Sheet.Normals.push_back(Up());
						Sheet.Across.push_back(U*(Half+150.)*.01); Sheet.Down.push_back((S-From)*.01);
						Sheet.Depth.push_back(int(255.*std::fmin(1.,std::fmax(0.,(P.Z-Land.Elevation(V.X,V.Y))/250.))));
						Sheet.Broken.push_back(int(255.*(.34+.3*Drift(U*4.,S*.01,97))));
					}
					if(R) for(int K=0;K<Strips;++K)
					{
						const int A=(R-1)*(Strips+1)+K,B=A+Strips+1;
						for(int I:{A,A+1,B,B,A+1,B+1}) Sheet.Faces.push_back(I);
					}
				}
				Plan.Sheets.push_back(Sheet); Plan.Pools.push_back(Pool);
			};
			double From=0.;
			while(From<Run.back()-500.)
			{
				double To=std::fmin(Run.back()-150.,From+Dice.Range(900.,1180.));
				FPoint A,B,Way,Dummy; double HA,HB;
				Find(From,A,Dummy,HA); Find(To,B,Way,HB);
				const double Level=A.Z+1.5,Fall=Level-B.Z;
				if(Fall<18.) { Flat(From,To); From=To; continue; }
				const FPoint Side{-Way.Y,Way.X,0.};
				FSheet Sheet; Sheet.Origin=B;
				constexpr int Strips=16;
				auto Row=[&](double S,double Lift,double Depth,double Broken,double Step,double Rag,double Steep)
				{
					FPoint P,W; double Half;
					Find(std::fmin(S,Run.back()),P,W,Half);
					const FPoint Q{-W.Y,W.X,0.};
					const int First=int(Sheet.Points.size());
					for(int K=0;K<=Strips;++K)
					{
						const double U=2.*K/Strips-1.,Wide=Half+150.;
						// The lip is a broken line, further down in the middle of the stream.
						const double Bow=Rag*(58.*(1.-U*U)+70.*(Drift(U*3.1+To*.01,7.,95)-.5));
						const FPoint V=P+Q*(U*Wide)+W*(Bow+Step);
						Sheet.Points.push_back(FPoint{V.X,V.Y,Lift}-Sheet.Origin);
						Sheet.Normals.push_back((Up()*(1.-Steep)+W*Steep).Unit());
						Sheet.Across.push_back(U*Wide*.01); Sheet.Down.push_back(std::fmod(S,960.)*.01+(S-std::fmod(S,960.)-(From-std::fmod(From,960.)))*.01+Step*.01+(Level-Lift)*.01);
						const double Bed=Lift-Land.Elevation(V.X,V.Y);
						Sheet.Depth.push_back(int(255.*std::fmin(1.,std::fmax(0.,(Depth<0. ? Bed : Depth)/250.))));
						Sheet.Broken.push_back(int(255.*std::fmin(1.,std::fmax(0.,Broken*(.8+.4*Drift(U*4.,S*.01,96))))));
					}
					return First;
				};
				std::vector<int> Rows;
				const double Length=To-From;
				const int Cuts=int(std::fmax(2.,Length/170.));
				for(int K=0;K<Cuts;++K) Rows.push_back(Row(From+(Length-90.)*K/Cuts,Level,-1.,K==0 ? .75 : K==1 ? .32 : .05,0.,0.,0.));
				Rows.push_back(Row(To-70.,Level,-1.,.12,0.,.6,0.));
				Rows.push_back(Row(To,Level-1.5,-1.,.45,0.,1.,.12));
				Rows.push_back(Row(To,Level-Fall*.22,60.,.9,17.,1.,.6));
				Rows.push_back(Row(To,Level-Fall*.62,60.,1.,29.,1.,.85));
				Rows.push_back(Row(To,B.Z+3.,60.,1.,42.,1.,.5));
				Rows.push_back(Row(To,B.Z+2.4,-1.,1.,105.,1.,0.));
				Rows.push_back(Row(To,B.Z+1.9,-1.,.6,235.,.6,0.));
				for(size_t R=1;R<Rows.size();++R) for(int K=0;K<Strips;++K)
				{
					const int P=Rows[R-1]+K,Q=Rows[R]+K;
					for(int V:{P,P+1,Q,Q,P+1,Q+1}) Sheet.Faces.push_back(V);
				}
				Plan.Sheets.push_back(Sheet);
				FPool Pool; FPoint W0,W1;
				Find(From,A,W0,HA); Find(To,B,W1,HB);
				const FPoint BA=FPoint{-W0.Y,W0.X,0.}*(HA+150.),BB=FPoint{-W1.Y,W1.X,0.}*(HB+150.);
				Pool.Start={A.X,A.Y,Level}; Pool.End={B.X,B.Y,Level}; Pool.StartBank=BA; Pool.EndBank=BB;
				Plan.Pools.push_back(Pool);
				// Rocks hold the lip and stand in the white water below it.
				FPart& Part=Open(B,15000.);
				FMason M{Part,Dice};
				for(int K=0;K<13;++K)
				{
					const double U=-1.08+2.16*K/12.+Dice.Range(-.05,.05);
					const bool Bank=std::fabs(U)>.72;
					if(!Bank && Dice.Roll()<.34) continue;
					const double Size=Bank ? Dice.Range(95.,180.) : Dice.Range(48.,108.);
					const FPoint P=B+Side*(U*(HB+70.))+Way*(Dice.Range(-25.,75.)+58.*(1.-U*U));
					M.Crag({P.X,P.Y,B.Z+Fall*(Bank ? .55 : .28)},Dice.Range(0.,Pi),Size,Size*.78,Size*(Bank ? .74 : .62),Bank ? 1. : .5,Grey*.62);
					Stop({P.X,P.Y,Land.Elevation(P.X,P.Y)},Size*.72,220.);
				}
				for(int K=0;K<9;++K)
				{
					const double S=Dice.Range(From+80.,To-80.); FPoint P,W; double Half; Find(S,P,W,Half);
					const double Hand=K%2 ? 1. : -1.,Size=Dice.Range(45.,125.);
					const FPoint Q=P+FPoint{-W.Y,W.X,0.}*(Hand*(Half+Dice.Range(-60.,130.)));
					M.Crag(Ground(Q.X,Q.Y)+Up()*(Size*.15),Dice.Range(0.,Pi),Size,Size*.8,Size*.62,.9,Grey*.8);
				}
				From=To;
			}
			Flat(From,Run.back());
		}

		// Split logs on two long beams, with a hand rail.
		void Footbridge(const FFrame& F,double D,const std::vector<FBend>& River,FDice& Dice)
		{
			// The river point nearest to this line across the valley.
			const double Y=F.Y(D,0.);
			size_t Best=0;
			for(size_t I=1;I<River.size();++I) if(std::fabs(River[I].P.Y-Y)<std::fabs(River[Best].P.Y-Y)) Best=I;
			const double T=(Y-River[Best].P.Y);
			const FBend& B=River[Best];
			const FPoint Next=River[Best+1<River.size() ? Best+1 : Best].P,Prev=River[Best ? Best-1 : 0].P;
			const double X=B.P.X+(Next.X-Prev.X)/(Next.Y-Prev.Y)*T;
			FPoint A=Ground(X-B.Half-260.,Y),E=Ground(X+B.Half+260.,Y);
			const double Low=B.P.Z+165.;
			A.Z=std::fmax(A.Z+9.,Low); E.Z=std::fmax(E.Z+9.,Low);
			const double Crown=26.,Length=E.X-A.X,Half=96.;
			FPart& Part=Open((A+E)*.5,17000.);
			FMason M{Part,Dice};
			auto Deck=[&](double S){ const double Q=S/Length; return FPoint{A.X+S,Y,A.Z+(E.Z-A.Z)*Q+4.*Crown*Q*(1.-Q)}; };
			const FPoint Side{0.,1.,0.};
			for(double S=0.;S<Length;)
			{
				const double Wide=Dice.Range(19.,27.);
				const FPoint P=Deck(S+Wide*.5),W=(Deck(S+Wide)-Deck(S)).Unit();
				if(Dice.Roll()>.03) M.Block(ECover::Wood,P-Up()*4.5+Side*Dice.Range(-5.,5.),(Side+W*Dice.Range(-.03,.03)).Unit(),W,Up(),Half+Dice.Range(4.,15.),Wide*.47,4.6,2.,1.2,M.Vary(Mix(Plank,Mossy,Dice.Roll()*.3),.28));
				S+=Wide;
			}
			for(int S:{-1,1})
			{
				std::vector<FPoint> Beam,Rail;
				for(int K=0;K<=10;++K) { const FPoint P=Deck(Length*K/10.); Beam.push_back(P+Side*(S*66.)-Up()*25.); Rail.push_back(P+Side*(S*(Half+3.))+Up()*(94.+Dice.Range(-4.,4.))); }
				M.Tube(ECover::Wood,Beam,17.,15.,8,M.Vary(Plank*.8,.1));
				M.Tube(ECover::Wood,Rail,5.5,4.6,6,M.Vary(Plank,.15));
				for(int K=0;K<=6;++K)
				{
					const FPoint P=Deck(Length*K/6.)+Side*(S*(Half+4.));
					M.Tube(ECover::Wood,{P-Up()*30.,P+Up()*104.+Side*(S*Dice.Range(-4.,6.))},6.6,5.4,6,M.Vary(Plank*.85,.2));
				}
				for(double X0:{-30.,Length+30.}) for(int K=0;K<2;++K)
				{
					const FPoint P=Ground(A.X+X0,Y+S*(130.+K*85.));
					const double Size=Dice.Range(55.,100.);
					M.Crag(P+Up()*(Size*.1),Dice.Range(0.,Pi),Size,Size*.8,Size*.7,1.,Grey);
					Stop(P,Size*.65,160.);
				}
			}
			Plan.Bridges.push_back({A,E,Half-18.,Crown});
		}

		// ---- the moor ----------------------------------------------------------

		// Ruined Road and the Lantern Patrol: a gateway and stumps of wall on the skyline.
		void Moor(const FPoint& Site,double Yaw)
		{
			FDice Dice(27449);
			const FFrame F(Site,Yaw);
			struct FStub { double D,W,Length,Tall,Turn; bool Portal; };
			for(const FStub& S:{FStub{6900.,-3300.,900.,560.,14.,true},FStub{6300.,-4300.,620.,300.,-20.,false},FStub{8100.,-2700.,540.,250.,62.,false},FStub{7700.,-4700.,700.,420.,80.,false},
				FStub{2300.,-2780.,560.,150.,9.,false},FStub{3300.,2820.,480.,130.,-15.,false}})
			{
				if(!Clear(F,S.D,S.W,S.Length*.5)) continue;
				const double A=(F.Yaw+90.+S.Turn)*Pi/180.;
				const FPoint Along{std::cos(A),std::sin(A),0.},Mid=At(F,S.D,S.W),Foot=Mid-Along*(S.Length*.5);
				FPart& Part=Open(Mid,S.Tall>200. ? 32000. : 13000.);
				FMason M{Part,Dice};
				const int Salt=Dice.Pick(0,999);
				auto Crest=[&](double X)
				{
					const double T=std::fabs(X/S.Length-.5)*2.;
					return S.Tall*(S.Portal ? 1.-.55*Smooth(.45,1.,T) : 1.-.8*Smooth(.1,1.,T))+S.Tall*.3*(Drift(X/120.,4.,Salt)-.5);
				};
				Wall(M,Foot,Along,S.Length,82.,-120.,Crest,[&](double& P,double& Q,double Z)
				{
					const double C=S.Length*.5,O=S.Portal && Z>-30. ? Opening(260.,130.,0.,Z-265.) : 0.;
					if(O<=0. || Q<=C-O || P>=C+O) return true;
					if((P+Q)*.5<C) Q=std::fmin(Q,C-O); else P=std::fmax(P,C+O);
					return Q-P>8.;
				},36.,Grey,.4);
				if(S.Portal) for(int Side:{-1,1}) Limb(M,Mid+Up()*265.,Along,260.,130.,36.,98.,29.,Side,1.,Pale,.2);
				for(double X=20.;X<S.Length;X+=80.)
				{
					if(S.Portal && std::fabs(X-S.Length*.5)<165.) continue;
					const FPoint P=Foot+Along*X; Stop(Ground(P.X,P.Y),50.,std::fmax(90.,Crest(X)));
				}
				Rubble(M,Mid.X-Along.X*S.Length*.45,Mid.Y-Along.Y*S.Length*.45,S.Length*.33,12,42.,Grey,.4);
			}
			for(const auto& T:{FPoint{3500.,2750.,1.},FPoint{5700.,-3050.,.8}})
				if(Clear(F,T.X,T.Y,60.)) Grow(EGrowth::DeadTree,At(F,T.X,T.Y),F.Yaw+200.,T.Z,24.,125.*T.Z,1500.);
		}
	};
}
