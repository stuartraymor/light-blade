#ifdef DB_FX_PREVIEW
#include "shim.h"
#else
#include "Effects/DBFxCanvas.h"
#endif

// Every shape is a function of time alone. Nothing here is stored between
// frames, so hitstop, slow machines and reloads all draw the same picture.
namespace
{
	const FColor White(255,255,255);
	double Hash(int I,int Salt=0)
	{
		const double X=FMath::Sin(I*127.1+Salt*311.7+17.3)*43758.5453;
		return X-FMath::FloorToDouble(X);
	}
	double Step(double A,double B,double X)
	{
		const double T=FMath::Clamp((X-A)/(B-A),0.,1.);
		return T*T*(3.-2.*T);
	}
	double Bell(double T) { return FMath::Max(0.,FMath::Sin(UE_DOUBLE_PI*FMath::Clamp(T,0.,1.))); }
	FVector Ring(double A) { return FVector(0.,FMath::Cos(A),FMath::Sin(A)); }
	FVector Flat(double A) { return FVector(FMath::Cos(A),FMath::Sin(A),0.); }

	struct FLook
	{
		FColor Line, Deep, Spark;   // ribbons, second ribbons, sparks
		double Gain, Block;         // main sheet
		double Length;              // centimetres of trail for one repeat of the sheet
		double Reach;               // how much of the sheet's height carries paint
	};
	const FLook& LookOf(EDBElement Element)
	{
		static const FLook Looks[]={
			{{120,222,255},{168,96,255},{255,214,140},1.55,.36,520.,.80},
			{{140,222,255},{58,140,255},{236,250,255},2.1,.34,400.,.62},
			{{255,170,52},{255,74,10},{255,206,96},1.45,.82,430.,.60},
			{{120,240,240},{30,150,190},{220,255,252},1.35,.74,400.,.84},
			{{142,236,255},{52,150,255},{235,255,255},1.4,.66,520.,.62}};
		return Looks[int(Element)];
	}

	/** A soft luminous thread. Path(t) gives the centre, Width(t) half its breadth. */
	template<class P,class W,class A>
	void Thread(FDBFxCanvas& Canvas,int Steps,P&& Path,W&& Width,A&& Alpha,FColor Tint,double Gain,double Scroll,double Repeat,double Block=.12,EDBSheet Sheet=EDBSheet::Light)
	{
		FVector Side=Canvas.Up;
		Canvas.Grid(Sheet,Steps,1,[&](int I,int K)
		{
			const double T=double(I)/Steps;
			const FVector At=Path(T);
			if(K==0)
			{
				const FVector Along=Path(FMath::Min(1.,T+.01))-Path(FMath::Max(0.,T-.01));
				const FVector Next=FVector::CrossProduct(Along,Canvas.Eye-At).GetSafeNormal();
				if(!Next.IsNearlyZero()) Side=(Next|Side)<0. && I ? Next*-1. : Next;
			}
			FDBFxVert Q;
			Q.P=At+Side*(Width(T)*(K*2.-1.));
			Q.U=T*Repeat+Scroll;Q.V=K;
			Q.Tint=Tint;Q.Alpha=Alpha(T);Q.Gain=Gain;Q.Block=Block;
			return Q;
		});
	}
}

EDBSheet DBFx::SheetOf(EDBElement Element)
{
	static const EDBSheet Sheets[]={EDBSheet::Arcane,EDBSheet::Lightning,EDBSheet::Fire,EDBSheet::Water,EDBSheet::Ice};
	return Sheets[int(Element)];
}

void DBFx::Swing(FDBFxCanvas& Canvas,const FSwing& S)
{
	if(S.Count<2 || S.Fade<=0.) return;
	const FLook& Look=LookOf(S.Element);
	const EDBSheet Sheet=SheetOf(S.Element);
	const bool Fire=S.Element==EDBElement::Fire,Water=S.Element==EDBElement::Water,Bolt=S.Element==EDBElement::Lightning;
	const bool Arcane=S.Element==EDBElement::Arcane,Ice=S.Element==EDBElement::Ice;
	const int N=S.Count-1;
	const FSwingPose& Head=S.Poses[N];
	const double Blade=FVector::Dist(Head.Grip,Head.Tip);
	const double Seconds=S.Frame/60.;
	const FVector Z=FVector::UpVector;
	// No two cuts are alike: the seed moves every tongue, drop and spark.
	const auto Pick=[&](int I,int Salt){return Hash(I,Salt+S.Seed%64*53);};
	auto Pose=[&](double T)
	{
		const double At=FMath::Clamp(T,0.,1.)*N;
		const int I=FMath::Min(N-1,int(At));
		const FSwingPose& A=S.Poses[I];const FSwingPose& B=S.Poses[I+1];
		return FSwingPose{FMath::Lerp(A.Grip,B.Grip,At-I),FMath::Lerp(A.Tip,B.Tip,At-I),FMath::Lerp(A.Travel,B.Travel,At-I)};
	};
	FVector Plane=FVector::ZeroVector;
	for(int I=0;I<N;++I) Plane+=FVector::CrossProduct(S.Poses[I].Tip-S.Poses[I].Grip,S.Poses[I+1].Tip-S.Poses[I+1].Grip);
	Plane=Plane.GetSafeNormal();
	if(Plane.IsNearlyZero()) Plane=Z;

	// Body: hangs from the path of the tip toward the hand. Two leaves lean
	// apart across the plane of the cut, so the trail keeps some thickness
	// when it turns edge-on. Crest: the same sheet thrown outward.
	const int Leaves=5;
	const bool Live=S.Melt<=0.;
	for(int Leaf=0;Leaf<Leaves;++Leaf)
	{
		const bool Crest=Leaf==2 || Leaf==4;
		const double Lean=Leaf==4?-.30:Crest?.35:Leaf==3?.62:Leaf?-.42:.16;
		const double Depth=(Leaf==4?.62:1.)*(Crest?(Fire?1.05:Water?.80:Bolt?.62:Ice?.60:.55):(Leaf==3?1.12:Leaf?.70:.96));
		const double Power=Crest?(Fire?.95:Water?.8:.62):(Leaf==3?.42:Leaf?.62:1.);
		Canvas.Grid(Sheet,N,6,[&](int I,int K)
		{
			const double T=double(I)/N,Age=1.-T,V=K/6.;
			const FSwingPose& A=S.Poses[I];
			const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
			// Broad at the shoulder, pointed at both ends.
			const double Swell=FMath::Pow(FMath::Max(0.,Step(0.,.42,T)),.8)*(Crest?Step(0.,.16,Age):.55+.45*Step(0.,.10,Age));
			const double Roll=FMath::Sin(A.Travel*.021+Leaf*2.1-Seconds*7.);
			const FVector Out=Crest?Axis:Axis*-1.;
			const double Throw=Blade*Depth*Swell*(Crest?.8+.2*Roll:1.);
			FDBFxVert Q;
			Q.P=A.Tip-Axis*(Crest?Blade*.05:0.)+Out*(Throw*V)+Plane*(Lean*Throw*V*(.6+.4*Roll)+Leaf*2.);
			// Fire climbs once it has left the steel; water falls.
			const double Rise=Fire?46.:Water?-34.:Arcane?13.:0.;
			Q.P+=Z*(Rise*Age*Age*(.35+.65*V));
			Q.U=-A.Travel/Look.Length+Leaf*.37+Hash(S.Seed%64,77)-Seconds*(Fire?.55:.22);
			Q.V=.004+V*Look.Reach;
			Q.Alpha=S.Fade*S.Wake*Power*Step(0.,.13,T);
			Q.Gain=Look.Gain*(.72+.52*FMath::Pow(T,1.6));
			Q.Block=Look.Block*(Crest?.8:1.);
			Q.Erode=.62*FMath::Pow(Age,2.6)+.20*V*V+.85*S.Melt*(.45+.55*V+.35*Age);
			return Q;
		});
	}
	// The cutting edge itself: one clean line that follows the tip.
	Thread(Canvas,N,[&](double T){return Pose(T).Tip;},[&](double T){return (S.bHeavy?11.:8.)*Step(0.,.6,T);},
		[&](double T){return S.Fade*S.Wake*FMath::Pow(T,1.4)*.92;},Fire?FColor(255,214,130):Water?FColor(214,250,255):Look.Spark,1.7,-Head.Travel/420.,1.2);
	// Light caught along the blade.
	if(Live)
	{
		const FVector Axis=Head.Tip-Head.Grip;
		Thread(Canvas,8,[&](double T){return Head.Grip+Axis*(.12+.93*T);},[&](double T){return 13.*Step(0.,.2,T)*(1.-.75*Step(.72,1.,T));},
			[&](double T){return S.Fade*.80;},Look.Line,1.5,Seconds*1.7,.5);
		Canvas.Card(DBCell::Star,Head.Tip,S.bHeavy?46.:34.,Seconds*3.,Look.Line,S.Fade*S.Wake*.9,1.7);
		Canvas.Card(DBCell::Glow,Head.Tip-Axis*.2,62.,0.,Look.Deep,S.Fade*S.Wake*.34,1.);
	}
	if(Arcane)
	{
		// Written light: one band of letters wraps the arc, two small seals ride it.
		Canvas.Grid(EDBSheet::Runes,N,1,[&](int I,int K)
		{
			const double T=double(I)/N;const FSwingPose& A=S.Poses[I];
			const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
			const double Turn=T*7.6-Seconds*3.;
			const FVector Off=(Axis*FMath::Cos(Turn)+Plane*FMath::Sin(Turn));
			const FVector Face=(Axis*FMath::Sin(Turn)*-1.+Plane*FMath::Cos(Turn));
			FDBFxVert Q;
			Q.P=A.Tip-Axis*(Blade*.20)+Off*(Blade*.30)+Face*(9.*(K*2.-1.));
			Q.U=A.Travel/300.-Seconds*.25;Q.V=K;
			Q.Tint=FColor(206,226,255);Q.Alpha=S.Fade*S.Wake*Bell(T)*.95;Q.Gain=1.5;Q.Block=.1;
			return Q;
		});
		for(int I=0;I<2;++I)
		{
			const FSwingPose A=Pose(I?.40:.70);
			const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
			const double Size=(I?15.:23.)*(S.bHeavy?1.35:1.),Turn=Seconds*(I?-2.4:1.8)+I;
			const FVector X=Canvas.Right*FMath::Cos(Turn)+Canvas.Up*FMath::Sin(Turn),Y=Canvas.Up*FMath::Cos(Turn)-Canvas.Right*FMath::Sin(Turn);
			Canvas.Seal(I?3:1,A.Tip-Axis*(Blade*(I?-.18:.34)),X*Size,Y*Size,FColor(196,214,255),S.Fade*S.Wake*.95,1.5);
		}
		Thread(Canvas,N,[&](double T){const FSwingPose A=Pose(T);const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
			return A.Tip+Axis*(15.*FMath::Sin(T*8.-Seconds*5.))+Plane*(24.*FMath::Cos(T*6.4+1.));},[&](double T){return 5.*Bell(T);},
			[&](double T){return S.Fade*S.Wake*Bell(T)*.9;},FColor(255,214,150),1.5,-Seconds,1.);
	}
	if(Bolt)
	{
		// Arcs leap from the trail and look for something to strike.
		const int Beat=int(S.Frame/3.);
		for(int I=0;I<(S.bHeavy?20:15);++I)
		{
			const double T=.25+.75*Hash(I,Beat);
			const FSwingPose A=Pose(T);
			const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
			const double Turn=(Hash(I,Beat+9)-.5)*2.6;
			FVector Dir=(Axis*FMath::Cos(Turn)+Plane*(FMath::Sin(Turn))+Z*(Hash(I,Beat+4)-.6)).GetSafeNormal();
			const double L=(26.+44.*Hash(I,Beat+2))*(S.bHeavy?1.3:1.);
			if(I<2) Dir=(Dir-Z*1.6).GetSafeNormal();
			Canvas.Dash(DBCell::Bolt+I%4,A.Tip-Axis*(Blade*.18*Pick(I,3))+Dir*L,Dir*L,L*.62,White,S.Fade*S.Wake*(.55+.45*Hash(I,Beat+5)),2.,.1);
		}
	}
	if(Fire || Water)
	{
		// The pictures break the outline: flames peel off and hook over, crests
		// curl and foam. Each one stays where the sword left it and grows there.
		const int Count=Fire?(S.bHeavy?40:32):(S.bHeavy?24:19);
		for(int I=0;I<Count;++I)
		{
			const bool Inner=I%3==2;
			const double T=.10+.87*(I+.7*Pick(I,20))/Count,Age=1.-T;
			const FSwingPose A=Pose(T),B=Pose(T-.03);
			const FVector Axis=(A.Tip-A.Grip).GetSafeNormal(),Back=(B.Tip-A.Tip).GetSafeNormal();
			const FVector Out=Axis*(Inner?-1.:1.);
			const double Sway=.35*FMath::Sin(Seconds*(9.+4.*Pick(I,21))+I*2.);
			const FVector Dir=(Back*(Fire?.85:.55)+Out*(.62+Sway)+Z*(Fire?.42+.5*Age:.10)).GetSafeNormal();
			const double Grow=Step(0.,.16,Age)*Step(0.,.20,T);
			const double L=Blade*(Fire?.24+.38*FMath::Square(Pick(I,22)):.17+.13*Pick(I,22))*(S.bHeavy?1.2:1.)*(Inner?.8:1.)*(.35+.65*Grow);
			const FVector At=A.Tip+Axis*(Inner?Blade*-.40*Step(0.,.5,T):Blade*-.10)+Dir*(L*.72)+Plane*((Pick(I,23)-.5)*16.)+Z*((Fire?46.:-34.)*Age*Age*.5);
			const FVector Side=FVector::CrossProduct(Dir,Canvas.Eye-At).GetSafeNormal();
			// Turn the hook to trail behind the sword.
			const double Hand=(Side|Back)>0.?1.:-1.;
			Canvas.Sprite(Fire?DBCell::Flame+1+2*(I%2):DBCell::Crest+1,At,Side*(L*(Fire?.72:.95)*Hand),Dir*(L*-1.),White,
				S.Fade*S.Wake*Grow*FMath::Pow(T,.45),Fire?1.35:1.15,Fire?.72:.85,.55*Age*Age+.8*S.Melt);
		}
	}
	// What the element sheds. Each mote is born at a fixed point of the arc
	// and then obeys its own velocity, instead of sliding along with the sword.
	const int Motes=S.bHeavy?150:110;
	for(int I=0;I<Motes;++I)
	{
		const double Life=.22+.30*Pick(I,1);
		const double Clock=Seconds/Life+Pick(I,2);
		const double T=Clock-FMath::FloorToDouble(Clock);
		const double Old=T*Life;
		const double Birth=1.-Pick(I,3)*.95;
		const FSwingPose A=Pose(Birth),B=Pose(Birth-.03);
		const FVector Axis=(A.Tip-A.Grip).GetSafeNormal();
		const FVector Along=(A.Tip-B.Tip).GetSafeNormal();
		const FVector Loose=Flat(Pick(I,4)*UE_DOUBLE_TWO_PI);
		const double Alpha=S.Fade*S.Wake*FMath::Pow(Bell(FMath::Pow(T,.6)),.8);
		FVector V;double Fall=0.;
		if(Fire) V=Along*(150.*Pick(I,5))+Axis*(190.*Pick(I,6))+Loose*85.+Z*(110.+190.*Pick(I,7));
		else if(Water){V=Along*(210.*Pick(I,5))+Axis*(230.*Pick(I,6)+40.)+Loose*70.+Z*(70.+120.*Pick(I,7));Fall=980.;}
		else if(Ice){V=Along*(170.*Pick(I,5))+Axis*(170.*Pick(I,6))+Loose*60.;Fall=420.;}
		else if(Bolt) V=Along*(260.*Pick(I,5))+Axis*(330.*(Pick(I,6)-.2))+Loose*130.;
		else V=Axis*(74.*(Pick(I,6)-.3))+Loose*52.+Z*(44.*Pick(I,7));
		const FVector At=A.Tip-Axis*(Blade*.45*Pick(I,8))+V*Old-Z*(.5*Fall*Old*Old);
		const FVector Speed=V-Z*(Fall*Old);
		const double Size=.6+.9*Pick(I,9);
		if(Fire && I%13==0) Canvas.Card(DBCell::Smoke+I%2,At+Z*18.,30.+84.*T,Pick(I,10)*6.,FColor(74,66,62),Alpha*.50,.28,.95,.25*T);
		else if(Fire && I%5==0) {const FVector Lick=(Speed.GetSafeNormal()+Z*.6).GetSafeNormal();Canvas.Dash(DBCell::Ember,At,Lick*(13.*Size),4.4*Size,FColor(255,120,24),Alpha,2.,.3);}
		else if(Fire) Canvas.Dash(DBCell::Streak,At,Speed*(.028*Size),3.4*Size,I%3?FColor(255,168,58):FColor(255,226,150),Alpha,2.3,.15);
		else if(Water && I%6==0) Canvas.Card(DBCell::Foam,At,9.*Size+10.*T,Pick(I,10)*6.,White,Alpha*.85,1.,.8,.4*T);
		else if(Water) Canvas.Dash(I%3?DBCell::Drop:DBCell::LongDrop,At,Speed.GetSafeNormal()*((I%3?3.6:6.6)*Size),3.4*Size,White,FMath::Min(1.,Alpha*1.3),1.25,.7);
		else if(Ice && I%2) Canvas.Dash(DBCell::Shard,At,(Speed.GetSafeNormal()+Loose*.6).GetSafeNormal()*(10.*Size),6.5*Size,White,Alpha,1.3,.7);
		else if(Bolt) Canvas.Dash(DBCell::Streak,At,Speed*(.030*Size),2.6*Size,I%4?FColor(170,220,255):FColor(255,206,140),Alpha,2.2,.1);
		else Canvas.Card(I%4?DBCell::Glow:DBCell::Star,At,(I%4?5.5:10.)*Size,.3,I%3==0?Look.Deep:I%7==0?Look.Spark:Look.Line,Alpha,1.9,.1);
	}
	// Every element marks the ground in its own way.
	const FVector Middle(Head.Grip.X*.35,Head.Grip.Y*.35,S.Floor);
	const double Mark=S.Fade*S.Wake*(1.-.6*S.Melt),Wide=S.bHeavy?1.:.72;
	if(Arcane)
	{
		const double Spin=Seconds*5.;
		for(int R=0;R<5;++R) Thread(Canvas,48,[&](double T){const double A=T*(5.8-R*.35)+Spin*(1.-.13*R)+R*2.4,Far=(118.+R*13.)*(.55+.45*Wide)+7.*FMath::Sin(A*2.+R);return FVector(FMath::Cos(A)*Far,FMath::Sin(A)*Far,S.Floor+9.+R*5.+5.*FMath::Sin(A*3.+R*2.));},
			[&](double T){return (R%2?5.:13.)*Bell(T);},[&](double T){return Mark*Bell(T)*.62;},R%2?Look.Deep:Look.Line,1.45,-Seconds*2.,2.);
	}
	else for(int I=0;I<int(46*Wide);++I)
	{
		// Struck below the arc: where the blade passed, scattered, never a clean circle.
		const FSwingPose A=Pose(.12+.86*Pick(I,30));
		FVector Out=(A.Tip-Head.Grip)*FVector(1.,1.,0.);
		Out=Out.IsNearlyZero()?FVector(1.,0.,0.):Out.GetSafeNormal();
		const FVector Side=FVector::CrossProduct(Z,Out);
		const FVector At=Middle+Out*((70.+105.*Pick(I,31))*Wide)+Side*(70.*(Pick(I,32)-.5));
		const double Size=.55+.9*Pick(I,33)*Pick(I,34);
		const double Clock=Seconds*(1.6+1.4*Pick(I,35))+Pick(I,36),T=Clock-FMath::FloorToDouble(Clock);
		if(Fire)
		{
			// Grass catches: small tongues, a red bed under them, thin smoke above.
			const double H=(13.+15.*Size)*(.55+.45*Bell(T));
			const FVector Lean=(Z+Out*(.35*FMath::Sin(Seconds*8.+I))).GetSafeNormal();
			if(I%2) Canvas.Sprite(DBCell::Flame+I%4,At+Z*(H*.72),Canvas.Right*(H*.62*(I%4==1?1.:-1.)),Lean*(H*-1.),White,Mark*(.55+.45*Bell(T)),1.2,.7,.5*T);
			else Canvas.Sprite(DBCell::Glow,At+Z*2.,Flat(0.)*(26.*Size),Flat(UE_DOUBLE_HALF_PI)*(26.*Size),FColor(255,84,16),Mark*.55,1.1,.0);
			if(I%7==0) Canvas.Card(DBCell::Smoke+I%2,At+Z*(26.+74.*T)+Out*(16.*T),20.+38.*T,I+T,FColor(84,76,72),Mark*Bell(T)*.42,.30,.95,.35*T);
		}
		else if(Water)
		{
			// Rain from the arc: ripples lying on the ground and little crowns.
			const double Q=(6.+34.*T)*Size;
			if(I%3) Canvas.Sprite(DBCell::Ring,At+Z*(2.+.05*I),Flat(0.)*Q,Flat(UE_DOUBLE_HALF_PI)*Q,FColor(172,226,236),Mark*Bell(T)*.42*Size,.7,.10);
			else for(int K=0;K<5;++K)
			{
				const FVector D=Flat(K*1.257+I);
				const double Up=T*(1.-T)*4.;
				Canvas.Dash(DBCell::LongDrop,At+D*(17.*T*Size)+Z*(20.*Up*Size),(D*.5+Z*(1.-2.*T)).GetSafeNormal()*(4.5*Size),2.*Size,White,Mark*Bell(T),1.1,.6);
			}
		}
		else if(Ice)
		{
			// Frost spears stand where the cut went by, then sublimate.
			const double H=(15.+27.*Size)*Step(0.,.25,1.-S.Melt);
			const FVector Lean=(Z+Out*(.55*Pick(I,37))+Side*(.7*(Pick(I,38)-.5))).GetSafeNormal();
			if(I%3) Canvas.Dash(DBCell::Shard,At+Lean*(H*.12),Lean*(H*1.5),H*.50,White,Mark,1.15,.75);
			else Canvas.Card(DBCell::Smoke+I%2,At+Z*(8.+14.*T)+Side*(20.*T),22.+20.*T,I,FColor(170,214,232),Mark*Bell(T)*.30,.6,.25,.3*T);
		}
		else
		{
			// Current runs to earth: arcs that crawl outward and flicker out.
			const int Beat=int(S.Frame/3.)+I;
			const double Lit=Hash(I,Beat+40);
			if(Lit<.45) continue;
			const FVector D=(Out+Side*(1.8*(Hash(I,Beat+41)-.5))).GetSafeNormal();
			const double L=(22.+26.*Size);
			const FVector From=At+Z*3.;
			Canvas.Sprite(DBCell::Bolt+Beat%4,From+D*L,D*L,FVector::CrossProduct(Z,D)*(L*.6),White,Mark*Lit,1.8,.1);
			if(I%4==0) Canvas.Sprite(DBCell::Glow,From,Flat(0.)*30.,Flat(UE_DOUBLE_HALF_PI)*30.,Look.Line,Mark*Lit*.6,1.2,.05);
		}
	}
}

void DBFx::Lance(FDBFxCanvas& Canvas,EDBElement Element,double Reach,double Age)
{
	const FLook& Look=LookOf(Element);
	const bool Fire=Element==EDBElement::Fire,Water=Element==EDBElement::Water,Bolt=Element==EDBElement::Lightning,Ice=Element==EDBElement::Ice;
	const bool Arcane=Element==EDBElement::Arcane;
	const double Scale=FMath::Min(1.,Reach/250.);
	const double Open=Step(0.,.07,Age),Close=Step(.27,.5,Age),Fade=1.-Close;
	const double Start=Reach*.75*Close;
	const double Front=Reach*Step(-.02,.075,Age);
	auto Along=[&](double T){return FMath::Lerp(Start,Front,T);};
	const double Span=FMath::Max(1.,Front-Start);

	// Core: a white-hot line inside a wide coloured haze.
	auto Axis=[&](double T){return FVector(Along(T),0.,0.);};
	const double Beat=1.+.16*FMath::Sin(Age*95.);
	Thread(Canvas,10,Axis,[&](double T){return 46.*Scale*Open*(.5+.5*T);},[&](double T){return Fade*.55*Step(0.,.06,T);},Look.Deep,1.1,-Age*5.,Span/420.);
	Thread(Canvas,10,Axis,[&](double T){return 21.*Scale*Open*Beat*(.6+.4*T);},[&](double T){return Fade*.95;},Look.Line,1.7,-Age*7.,Span/360.);
	Thread(Canvas,10,Axis,[&](double T){return 8.*Scale*Open*Beat;},[&](double T){return Fade;},FColor(255,252,240),2.2,-Age*9.,Span/300.);

	// Coils: three slow ribbons that open into wide loops and close on the target.
	const int Coils=Bolt?2:3;
	for(int C=0;C<Coils;++C)
	{
		const FColor Tint=C==0?Look.Line:C==1?Look.Deep:FColor(255,224,164);
		auto Coil=[&](double T)
		{
			const double X=Along(T);
			const double Loop=X*.0135-Age*13.+C*UE_DOUBLE_TWO_PI/3.;
			const double Reel=(46.+17.*C)*Scale*Open*Step(0.,.13,T)*(1.-.75*Step(.80,1.,T))*(1.+.35*FMath::Sin(X*.006+C));
			return FVector(X,0.,0.)+Ring(Loop)*Reel;
		};
		Thread(Canvas,54,Coil,[&](double T){return (C==2?6.:12.)*Scale*(.5+.5*Bell(T));},[&](double T){return Fade*.92*Step(0.,.05,T)*(1.-Step(.93,1.,T));},Tint,1.6,-Age*4.,Span/260.);
	}
	// The painted element winds around the core as a loose sleeve.
	const EDBSheet Sheet=SheetOf(Element);
	for(int Leaf=0;Leaf<(Arcane?2:3);++Leaf) Canvas.Grid(Sheet,36,4,[&](int I,int K)
	{
		const double T=I/36.,V=K/4.,X=Along(T);
		const double Turn=X*.0088*(Leaf%2?-1.:1.)-Age*(8.+Leaf*2.)+Leaf*2.1+V*.9;
		const double Flare=Scale*Open*Step(0.,.18,T)*(1.-.55*Step(.86,1.,T));
		FDBFxVert Q;
		Q.P=FVector(X-V*24.*Scale,0.,0.)+Ring(Turn)*((6.+V*(Fire?92.:Water?84.:Bolt?84.:Ice?72.:70.))*Flare);
		if(Fire) Q.P.Z+=26.*V*V*T*Scale;
		if(Water) Q.P.Z-=9.*V*V*T*Scale;
		Q.U=-X/Look.Length+Age*3.4+Leaf*.31;Q.V=.004+V*Look.Reach;
		Q.Alpha=Fade*Step(0.,.1,T)*(1.-.4*Step(.9,1.,T));Q.Gain=Look.Gain;Q.Block=Look.Block*.8;
		Q.Erode=.12+.55*Close+.25*FMath::Square(1.-T);
		return Q;
	});
	// The gate it came through, and a smaller one ahead of it.
	const double Turn=Age*1.6;
	const FVector GX=Ring(Turn),GY=Ring(Turn+UE_DOUBLE_HALF_PI),HX=Ring(-Turn*1.7),HY=Ring(-Turn*1.7+UE_DOUBLE_HALF_PI);
	const double Gate=(58.+16.*Close)*Scale*(.8+.2*Open);
	Canvas.Seal(0,FVector(FMath::Min(62.,Reach*.25),0.,0.),GX*Gate,GY*Gate,Look.Line,Fade*.95,1.55,.12,.4*Close);
	Canvas.Seal(2,FVector(FMath::Min(150.,Reach*.45),0.,0.),HX*(Gate*.62),HY*(Gate*.62),FColor(236,232,255),Fade*.85,1.4,.1,.5*Close);
	// Where it lands: burst, then two pale rings running outward.
	const FVector End(Front-6.,0.,0.);
	const double Hit=Step(.05,.10,Age);
	Canvas.Card(DBCell::BigBurst,End,86.*Scale*(.7+.3*Beat)*Hit,Age*4.,FColor(255,242,214),Fade*Hit,2.1,.2);
	Canvas.Card(DBCell::Burst,End,58.*Scale*Hit,-Age*6.,Look.Line,Fade*Hit,2.,.2);
	Canvas.Card(DBCell::Glow,End,150.*Scale*Hit,0.,Look.Deep,Fade*Hit*.7,1.2,.1);
	for(int R=0;R<3;++R)
	{
		const double Out=Step(.05+.06*R,.34+.07*R,Age);
		const double Size=(24.+(120.+24.*R)*Out)*Scale;
		Canvas.Sprite(DBCell::Ring,FVector(Front-14.-R*34.*Out,0.,0.),Ring(R)*Size,Ring(R+UE_DOUBLE_HALF_PI)*Size,R==1?Look.Deep:Look.Line,Bell(Out)*.75,1.3,.1);
	}
	if(Bolt) for(int I=0;I<18;++I)
	{
		const int Tick=int(Age*24.);
		const double X=Along(Hash(I,Tick));
		const FVector Out=Ring(Hash(I,Tick+3)*UE_DOUBLE_TWO_PI);
		const FVector Dir=(Out+FVector(I%3?.7:-.4,0.,0.)).GetSafeNormal();
		const double L=(I>11?64.:40.)*Scale*(.6+.6*Hash(I,Tick+5));
		Canvas.Dash(DBCell::Bolt+I%4,(I>11?End:FVector(X,0.,0.))+Dir*L,Dir*L,L*.6,White,Fade*Open,2.1,.1);
	}
	for(int I=0;I<130;++I)
	{
		const double Life=.16+.26*Hash(I,1),Clock=Age/Life+Hash(I,2),T=Clock-FMath::FloorToDouble(Clock);
		const bool Splash=I%3==0;
		const FVector Out=Ring(Hash(I,3)*UE_DOUBLE_TWO_PI);
		const FVector From=Splash?End:FVector(Along(Hash(I,4)),0.,0.)+Out*(14.*Scale);
		const FVector V=Splash?Out*(330.*Hash(I,5)+60.)-FVector(230.*Hash(I,6),0.,0.):Out*(120.*Hash(I,5)+24.)+FVector(520.,0.,0.);
		const FVector At=From+V*(T*Life)*Scale;
		const double Alpha=Fade*Bell(FMath::Pow(T,.55))*(Splash?Hit:Open),Size=.7+.8*Hash(I,7);
		if(Water) Canvas.Dash(DBCell::Drop+I%2,At,V.GetSafeNormal()*(5.*Size),3.5*Size,White,Alpha,1.25,.7);
		else if(Ice && I%2) Canvas.Dash(DBCell::Shard,At,V.GetSafeNormal()*(13.*Size),7.*Size,White,Alpha,1.3,.7);
		else if(Arcane && I%9==4) Canvas.Card(DBCell::Rune+I%8,At+Out*(34.*Scale),9.*Size,.2*FMath::Sin(double(I)),I%2?Look.Line:FColor(206,176,255),Alpha,1.7,.1);
		else Canvas.Dash(DBCell::Streak,At,V*(.030*Size),3.*Size,Splash?FColor(255,214,146):Look.Line,Alpha,2.2,.1);
	}
}

void DBFx::Crescent(FDBFxCanvas& Canvas,EDBElement Element,double Age)
{
	const FLook& Look=LookOf(Element);
	const EDBSheet Sheet=SheetOf(Element);
	const bool Fire=Element==EDBElement::Fire,Water=Element==EDBElement::Water,Bolt=Element==EDBElement::Lightning,Arcane=Element==EDBElement::Arcane,Ice=Element==EDBElement::Ice;
	const double Open=Step(0.,.10,Age),Fade=1.-Step(.30,.42,Age);
	// The middle of the leading edge stays 80 cm ahead of the actor, where the hit is traced.
	auto Edge=[&](double T)
	{
		const double A=(T*2.-1.)*1.32*(.55+.45*Open),W=T*2.-1.;
		return FVector(FMath::Cos(A)*170.-90.,FMath::Sin(A)*170.,-58.*W*W);
	};
	auto Back=[&](double T){const double A=(T*2.-1.)*1.32;return FVector(-FMath::Cos(A)*.75-.45,-FMath::Sin(A)*.62,0.);};
	for(int Leaf=0;Leaf<4;++Leaf) Canvas.Grid(Sheet,34,5,[&](int I,int K)
	{
		const double T=I/34.,V=K/5.,Tip=FMath::Pow(Bell(T),.62);
		const double Depth=(Leaf==0?104.:Leaf==1?78.:Leaf==2?62.:44.)*Tip;
		const double Lift=(Leaf==0?0.:Leaf==1?.62:Leaf==2?-.75:1.75);
		FDBFxVert Q;
		Q.P=Edge(T)+Back(T)*(Depth*V)+FVector(0.,0.,Depth*V*Lift*(.7+.3*FMath::Sin(T*9.+Age*20.+Leaf)));
		if(Fire) Q.P.Z+=22.*V*V;
		Q.U=T*1.5*(Leaf%2?-1.:1.)+Leaf*.27+Age*1.1;Q.V=.004+V*Look.Reach;
		Q.Alpha=Fade*Tip*(Leaf?.72:1.);Q.Gain=Look.Gain*(1.2-.35*V);Q.Block=Look.Block;
		Q.Erode=.55*Step(.25,.42,Age)+.32*FMath::Square(T*2.-1.);
		return Q;
	});
	if(Fire || Water) for(int I=0;I<11;++I)
	{
		// The same broken outline as the sword: tongues and foaming crests.
		const double T=.09+.82*(I+.6*Hash(I,20))/11.,W=T*2.-1.;
		const FVector Dir=(Back(T)*.8+FVector(0.,W*.5,.75+.3*FMath::Sin(Age*22.+I*2.))).GetSafeNormal();
		const double L=(Fire?34.+22.*Hash(I,21):25.+13.*Hash(I,21))*Open*(.55+.45*Bell(T));
		const FVector At=Edge(T)+Back(T)*(14.+22.*Hash(I,22))+Dir*(L*.65);
		const FVector Side=FVector::CrossProduct(Dir,Canvas.Eye-At).GetSafeNormal()*(W>0.?1.:-1.);
		Canvas.Sprite(Fire?DBCell::Flame+1+2*(I%2):DBCell::Crest+1,At,Side*(L*(Fire?.75:.95)),Dir*(L*-1.),White,Fade*Open,Fire?1.35:1.15,Fire?.72:.85,.6*Step(.25,.42,Age));
	}
	Thread(Canvas,34,Edge,[&](double T){return 13.*Bell(T);},[&](double T){return Fade*Bell(T);},Look.Spark,2.,Age*4.,1.5);
	Thread(Canvas,34,[&](double T){return Edge(T)+Back(T)*7.;},[&](double T){return 30.*Bell(T);},[&](double T){return Fade*Bell(T)*.65;},Look.Line,1.3,-Age*3.,1.);
	if(Arcane) Canvas.Grid(EDBSheet::Runes,34,1,[&](int I,int K)
	{
		const double T=I/34.;
		FDBFxVert Q;
		Q.P=Edge(T)+Back(T)*(40.+(K?15.:0.))+FVector(0.,0.,16.+(K?6.:0.));
		Q.U=T*2.+Age;Q.V=K;Q.Tint=FColor(214,226,255);Q.Alpha=Fade*Bell(T);Q.Gain=1.5;Q.Block=.1;
		return Q;
	});
	for(int I=0;I<90;++I)
	{
		const double Life=.18+.22*Hash(I,1),Clock=Age/Life+Hash(I,2),T=Clock-FMath::FloorToDouble(Clock);
		const double Where=.06+.88*Hash(I,3);
		const FVector Drift(-420.*Hash(I,4)-120.,(Where-.5)*190.,(Fire?150.:Water?20.:60.)*(Hash(I,5)-.25));
		const FVector At=Edge(Where)+Drift*(T*Life)-FVector(0.,0.,Water?490.*FMath::Square(T*Life):0.);
		const double Alpha=Fade*Open*Bell(FMath::Pow(T,.55)),Size=.7+.8*Hash(I,6);
		if(Water) Canvas.Dash(DBCell::Drop+I%2,At,Drift.GetSafeNormal()*(6.*Size),4.*Size,White,Alpha,1.25,.7);
		else if(Ice) Canvas.Dash(DBCell::Shard,At,(Drift+FVector(0.,0.,(I%5-2)*90.)).GetSafeNormal()*(13.*Size),7.*Size,White,Alpha,1.3,.7);
		else if(Bolt && I%2) {const FVector D=(Drift.GetSafeNormal()+FVector(0.,0.,(I%7-3)*.35)).GetSafeNormal();const double L=34.*Size;Canvas.Dash(DBCell::Bolt+int(I+Age*20.)%4,Edge(Where)+D*L,D*L,L*.6,White,Fade*Open*(.4+.6*Hash(I,int(Age*20.))),2.,.1);}
		else Canvas.Dash(DBCell::Streak,At,Drift*(.034*Size),3.2*Size,I%4?Look.Line:Look.Spark,Alpha,2.2,.1);
	}
}

void DBFx::Cast(FDBFxCanvas& Canvas,EDBElement Element,const FVector& Focus,double Time,double Gather,double Launch,bool bLance)
{
	const FLook& Look=LookOf(Element);
	const double Bright=Step(0.,.35,Gather)*(1.-Launch);
	if(Bright<=0.) return;
	const double Size=(bLance?62.:46.)*(.55+.45*Gather)*(1.+.35*Launch),Turn=Time*1.9;
	Canvas.Seal(0,Focus,Ring(Turn)*Size,Ring(Turn+UE_DOUBLE_HALF_PI)*Size,Look.Line,Bright*.95,1.5,.12,.75*(1.-Gather));
	Canvas.Seal(3,Focus+FVector(16.,0.,0.),Ring(-Turn*1.4)*(Size*.55),Ring(-Turn*1.4+UE_DOUBLE_HALF_PI)*(Size*.55),FColor(238,226,255),Bright*.85,1.4,.1,.75*(1.-Gather));
	Canvas.Card(DBCell::Glow,Focus,(26.+38.*Gather),0.,Look.Deep,Bright*.8,1.3,.1);
	Canvas.Card(DBCell::Burst,Focus,(8.+30.*Gather*Gather),Time*5.,Look.Spark,Bright*Gather,1.9,.1);
	// Light drawn in from around the caster.
	for(int C=0;C<4;++C)
	{
		const double A0=C*UE_DOUBLE_HALF_PI+.6-Time*2.2;
		Thread(Canvas,22,[&](double T){const double R=(118.-54.*Gather)*(1.-T)*(1.-.35*T);return Focus+Ring(A0+T*2.7)*R-FVector(64.*FMath::Square(1.-T),0.,0.);},
			[&](double T){return 6.5*Bell(.15+.8*T);},[&](double T){return Bright*.85*Step(0.,.5,T);},C%2?Look.Deep:C?FColor(255,220,160):Look.Line,1.5,-Time*3.,.8);
	}
	for(int I=0;I<18;++I)
	{
		const double Clock=Time*2.6+Hash(I,1),T=Clock-FMath::FloorToDouble(Clock);
		const FVector Out=Ring(Hash(I,2)*UE_DOUBLE_TWO_PI+T*1.4);
		const double R=(1.-T)*(60.+50.*Hash(I,3))+4.;
		if(I%6==0) Canvas.Card(DBCell::Rune+I%8,Focus+Out*(R+22.),7.5,0.,Look.Line,Bright*Bell(T),1.6,.1);
		else Canvas.Dash(DBCell::Streak,Focus+Out*R,Out*8.,2.2,I%3?Look.Line:Look.Spark,Bright*Bell(T),2.,.1);
	}
}

void DBFx::Heal(FDBFxCanvas& Canvas,const FHeal& H)
{
	if(H.Fade<=0.) return;
	const FColor Cream(255,240,190),Gold(255,206,104),Leaf(112,240,150),Mint(168,255,205);
	const FColor Main=H.bSurge?Cream:Mint,Second=H.bSurge?Leaf:Gold;
	const double Full=H.Rank>=3?1.:H.Rank==2?.82:.62;
	const double Height=(H.bSurge?252.:178.)*Full*(.3+.7*H.Rise);
	const double Radius=(H.bSurge?56.:47.)*(.85+.15*Full)*(.65+.35*H.Rise)*(1.+.10*H.Bloom);
	const double Low=H.Floor+6.;
	// A braid of silk: broad ribbons with a fine companion, crossing in front
	// of and behind the body. The face stays clear between two turns.
	const int Ribbons=H.Rank>=3?14:H.Rank==2?10:7;
	for(int R=0;R<Ribbons;++R)
	{
		const bool Fine=R>=2,Counter=R%2==1;
		const double Phase=R*UE_DOUBLE_PI+(Fine?.42*(R/2):0.),Dir=Counter && Fine?-1.:1.;
		const double Turns=(H.bSurge?1.55:1.25)*(Fine?1.12:1.);
		const FColor Tint=R==0?Main:R==1?(H.bSurge?Gold:Main):R%2?Second:Cream;
		auto Path=[&](double T)
		{
			const double A=Phase+Dir*(T*Turns*UE_DOUBLE_TWO_PI-H.Time*(H.bSurge?3.1:3.7));
			const double Waist=1.+.17*FMath::Sin(T*UE_DOUBLE_TWO_PI*1.1+R)-.42*Step(.72,1.,T)+.16*(1.-T);
			return FVector(FMath::Cos(A)*Radius*Waist*(Fine?1.13:1.),FMath::Sin(A)*Radius*Waist*(Fine?1.13:1.),Low+Height*T+5.*FMath::Sin(A*2.));
		};
		Thread(Canvas,56,Path,[&](double T){return (R>=8?3.6:Fine?6.4:13.)*(.45+.55*Bell(T))*(.8+.2*Full);},
			[&](double T)
			{
				const FVector P=Path(T);
				const FVector ToEye=(Canvas.Eye*FVector(1.,1.,0.)).GetSafeNormal();
				const double Near=Step(-.1,.8,(P*FVector(1.,1.,0.)).GetSafeNormal()|ToEye);
				const double Face=1.-Step(16.,46.,FMath::Abs(P.Z-H.Floor-158.));
				return H.Fade*(Fine?.80:.95)*Step(0.,.10,T)*(1.-Step(.80,1.,T))*(1.-.72*Near*Face);
			},Tint,Fine?1.5:1.35,-H.Time*1.3+R*.3,1.6,.16);
	}
	// Ground: a turning seal, running ripples and a thin mist.
	const double Seal=(H.Rank>=3?108.:H.Rank==2?88.:68.)*(.6+.4*H.Rise)*(1.+.12*H.Bloom),Spin=H.Time*.55;
	Canvas.Seal(0,FVector(0.,0.,Low),Flat(Spin)*Seal,Flat(Spin+UE_DOUBLE_HALF_PI)*Seal,H.bSurge?Gold:Leaf,H.Fade*.88,1.15,.1,.8*(1.-H.Rise));
	for(int I=0;I<3;++I)
	{
		const double Clock=H.Time*.75+I/3.,T=Clock-FMath::FloorToDouble(Clock);
		const double Size=Seal*(.45+1.05*T);
		Canvas.Sprite(DBCell::Ring,FVector(0.,0.,Low+1.5+I),Flat(I)*Size,Flat(I+UE_DOUBLE_HALF_PI)*Size,I%2?Second:Main,H.Fade*Bell(T)*.6,1.,.05);
	}
	for(int R=0;R<2;++R) Thread(Canvas,44,[&](double T){const double A=T*5.5+H.Time*(R?-1.7:2.1)+R*2.;return Flat(A)*(Seal*(R?.80:1.02))+FVector(0.,0.,Low+6.+4.*FMath::Sin(A*3.));},
		[&](double T){return 8.5*Bell(T);},[&](double T){return H.Fade*Bell(T)*.8;},R?Second:Main,1.3,-H.Time,2.);
	for(int I=0;I<5;++I)
	{
		const double Clock=H.Time*.55+Hash(I,1),T=Clock-FMath::FloorToDouble(Clock),A=I*1.31+.4;
		Canvas.Card(DBCell::Smoke+I%2,Flat(A)*(Seal*.78)+FVector(0.,0.,Low+12.+52.*T),24.+30.*T,A,FColor(236,222,176),H.Fade*Bell(T)*.20,.75,.10,.2);
	}
	// Light behind the caster. For the surge it falls from above the trees.
	const FVector Behind=(Canvas.Eye*FVector(1.,1.,0.)).GetSafeNormal()*-26.;
	const double Shaft=H.bSurge?Height*(1.1+1.7*FMath::Max(H.Bloom,.35*H.Rise)):Height*.95;
	for(int R=0;R<3;++R) Canvas.Grid(EDBSheet::Light,12,1,[&](int I,int K)
	{
		const double T=I/12.;
		FDBFxVert Q;
		const double Wide=(R==2?98.:R?24.:58.)*Full*(H.bSurge?1.+.35*H.Bloom:.7)*(1.-.22*T);
		Q.P=Behind+FVector(0.,0.,Low+Shaft*T)+Canvas.Right*(Wide*(K*2.-1.));
		Q.U=T*.4-H.Time*.35+R*.4;Q.V=.18+.64*K;
		Q.Tint=R?Cream:(H.bSurge?Gold:Leaf);
		Q.Alpha=H.Fade*(H.bSurge?.46+.40*H.Bloom:.26)*Step(0.,.08,T)*(1.-Step(.55,1.,T))*(R==2?.55:1.);Q.Gain=1.5;Q.Block=.05;
		return Q;
	});
	Canvas.Sprite(DBCell::Glow,Behind+FVector(0.,0.,Low+100.),Canvas.Right*(235.*Full),Canvas.Up*(-330.*Full),H.bSurge?Gold:Leaf,H.Fade*(.80+.20*H.Bloom),1.9,.05);
	// Light pools where the feet touch the seal.
	Canvas.Sprite(DBCell::Glow,FVector(0.,0.,Low+2.),Flat(0.)*(Seal*1.5),Flat(UE_DOUBLE_HALF_PI)*(Seal*1.5),H.bSurge?Gold:Leaf,H.Fade*(.60+.3*H.Bloom),1.2,.05);
	Canvas.Card(DBCell::Star,H.Hand,15.+8.*FMath::Sin(H.Time*9.),H.Time,Cream,H.Fade*.9,1.7,.1);
	const int Motes=H.Rank>=3?150:H.Rank==2?110:80;
	for(int I=0;I<Motes;++I)
	{
		const double Clock=H.Time*(.42+.35*Hash(I,1))+Hash(I,2),T=Clock-FMath::FloorToDouble(Clock);
		const double A=Hash(I,3)*UE_DOUBLE_TWO_PI+T*2.2;
		const FVector At=Flat(A)*(Radius*(1.05+.95*Hash(I,4)))+FVector(0.,0.,Low+Height*1.08*T);
		const double Alpha=H.Fade*Bell(T)*(.7+.3*FMath::Sin(H.Time*11.+I)),Size=.7+.8*Hash(I,5);
		const FColor Tint=I%3==0?Second:I%3==1?Main:Gold;
		if(I%6==0) Canvas.Card(DBCell::Leaf,At,6.6*Size,A*2.+H.Time*2.,Leaf,Alpha,1.1,.6);
		else if(I%6==3) Canvas.Card(DBCell::Star,At,9.*Size,.4,Cream,Alpha,1.9,.1);
		else Canvas.Dash(DBCell::Ember,At,FVector(0.,0.,5.4*Size),3.1*Size,Tint,Alpha,1.7,.1);
	}
}

void DBFx::Ward(FDBFxCanvas& Canvas,const FWard& W)
{
	if(W.Light<=0.) return;
	const FColor Sun(255,226,160),Gold(255,192,96),Sky(150,216,255),Pearl(255,247,226);
	const FVector Z=FVector::UpVector;
	const FVector ToEye=Canvas.Eye-W.Centre;
	const double Distance=FMath::Max(1.,ToEye.Size());
	const FVector Eye=ToEye/Distance;
	const double R=W.Radius,Light=FMath::Min(1.35,W.Light);
	const double Pop=W.Impact*W.Impact;
	auto Grounded=[&](const FVector& P){return Step(-3.,14.,P.Z-W.Floor);};
	if(W.Rank>=3)
	{
		// Glass: clear in the middle, bright where the shell turns away.
		constexpr int Lon=30,Lat=13;
		const double Limb=R/Distance;
		Canvas.Grid(EDBSheet::Shell,Lon,Lat,[&](int I,int K)
		{
			const double A=UE_DOUBLE_TWO_PI*I/Lon,B=-.86+(UE_DOUBLE_HALF_PI+.86)*K/Lat;
			const FVector N(FMath::Cos(A)*FMath::Cos(B),FMath::Sin(A)*FMath::Cos(B),FMath::Sin(B));
			const double Facing=FMath::Abs((N|Eye)-Limb);
			const double Turned=1.-FMath::Clamp(Facing,0.,1.);
			const double Hit=Pop*FMath::Exp(-6.*(1.-(N|W.Blow)));
			FDBFxVert Q;
			Q.P=W.Centre+N*R;
			Q.U=3.*double(I)/Lon+W.Time*.025;Q.V=1.35*K/Lat-W.Time*.018;
			Q.Alpha=FMath::Min(1.,Light*Grounded(Q.P)*(.15+.95*FMath::Pow(Turned,2.6)+Hit));
			Q.Gain=1.3+1.6*Hit;Q.Block=.16;Q.Erode=.55*W.Cast;
			return Q;
		});
		// The outline the eye sees is a small circle, tilted toward the camera.
		const FVector X=FVector::CrossProduct(Eye,Z).GetSafeNormal(),Y=FVector::CrossProduct(X,Eye);
		const double Cut=FMath::Sqrt(FMath::Max(0.,1.-Limb*Limb));
		for(int L=0;L<3;++L) Thread(Canvas,60,[&](double T){const double A=T*UE_DOUBLE_TWO_PI;return W.Centre+(Eye*Limb+(X*FMath::Cos(A)+Y*FMath::Sin(A))*Cut)*(R*(L==1?.965:.995));},
			[&](double T){return L==0?3.6:L==1?9.:17.;},[&](double T){const double A=T*UE_DOUBLE_TWO_PI;return FMath::Min(1.,Light*(L==0?.95:L==1?.52:.24)*(.72+.28*FMath::Sin(A*3.+W.Time*2.))*Grounded(W.Centre+(X*FMath::Cos(A)+Y*FMath::Sin(A))*R));},
			L==0?Pearl:L==1?Gold:Sky,1.3,W.Time*.12*(L%2?-1.:1.),L==0?3.:2.,.1);
		// Seals pressed into the glass. Three sizes, unevenly placed, as painted.
		struct FMark{double Lon,Lat,Size;int Which;};
		static const FMark Marks[]={{0.,.34,.46,1},{.95,-.10,.40,3},{1.62,.62,.34,2},{2.45,.10,.43,3},{3.30,.52,.38,1},{4.02,-.12,.36,2},{4.75,.44,.44,3},{5.55,-.06,.35,2},{.80,1.05,.27,2},{3.90,1.12,.26,1}};
		int Index=0;
		for(const FMark& M:Marks)
		{
			const double A=M.Lon+W.Time*.16;
			const FVector N(FMath::Cos(A)*FMath::Cos(M.Lat),FMath::Sin(A)*FMath::Cos(M.Lat),FMath::Sin(M.Lat));
			const FVector East(-FMath::Sin(A),FMath::Cos(A),0.),North=FVector::CrossProduct(N,East);
			const double Turn=W.Time*(Index%2?.35:-.28)+Index,Size=M.Size*(1.+.08*Pop);
			const double Centre=FMath::Abs((N|Eye)-Limb);
			// Keep the sight line open: seals dim as they drift across the middle.
			const double Clear=1.-.62*Step(.55,.95,Centre);
			const double Struck=Pop*Step(.2,.95,N|W.Blow);
			Canvas.Grid(EDBSheet::Seals,5,5,[&](int I,int K)
			{
				const double U=I/5.,V=K/5.,PX=(U*2.-1.)*Size,PY=(V*2.-1.)*Size;
				const FVector D=(N+East*(PX*FMath::Cos(Turn)-PY*FMath::Sin(Turn))+North*(PX*FMath::Sin(Turn)+PY*FMath::Cos(Turn))).GetSafeNormal();
				FDBFxVert Q;
				Q.P=W.Centre+D*(R*1.004);
				Q.U=(M.Which%2+U)*.5;Q.V=(M.Which/2+V)*.5;
				Q.Tint=Index%3==2?Pearl:Sun;Q.Alpha=FMath::Min(1.,Light*Clear*Grounded(Q.P)*(.82+Struck));Q.Gain=1.35+1.4*Struck;Q.Block=.1;
				Q.Erode=.85*W.Cast;
				return Q;
			});
			++Index;
		}
		// Where the shell meets the ground.
		const double Dip=FMath::Clamp((W.Centre.Z-W.Floor-5.)/R,-1.,1.),Foot=R*FMath::Sqrt(1.-Dip*Dip);
		Thread(Canvas,48,[&](double T){return FVector(W.Centre.X,W.Centre.Y,W.Floor+5.)+Flat(T*UE_DOUBLE_TWO_PI)*Foot;},[&](double T){return 7.;},[&](double T){return FMath::Min(1.,Light*.75);},Sun,1.2,W.Time*.2,4.,.1);
	}
	else
	{
		// A round shield of light on the forearm: bowed glass and one seal.
		const double Bow=.26;
		auto Face=[&](double X,double Y){const double Q=X*X+Y*Y;return W.Centre+(W.Side*X+Z*Y+W.Front*(Bow*(1.-Q)))*R;};
		Canvas.Grid(EDBSheet::Shell,24,4,[&](int I,int K)
		{
			const double A=UE_DOUBLE_TWO_PI*I/24.,D=K/4.;
			FDBFxVert Q;
			Q.P=Face(FMath::Cos(A)*D,FMath::Sin(A)*D);
			Q.U=.5+.42*D*FMath::Cos(A);Q.V=.5+.42*D*FMath::Sin(A)+W.Time*.03;
			Q.Alpha=FMath::Min(1.,Light*(.30+.60*FMath::Pow(D,3.)+Pop));Q.Gain=1.3+Pop;Q.Block=.2;Q.Erode=.5*W.Cast;
			return Q;
		});
		for(int Layer=0;Layer<(W.Rank==2?2:1);++Layer) Canvas.Grid(EDBSheet::Seals,6,6,[&](int I,int K)
		{
			const double U=I/6.,V=K/6.,Turn=W.Time*(Layer?-.7:.45),Size=Layer?.52:1.02;
			const double X=(U*2.-1.)*Size,Y=(V*2.-1.)*Size;
			const int Which=Layer?1:W.Rank==2?0:3;
			FDBFxVert Q;
			Q.P=Face(X*FMath::Cos(Turn)-Y*FMath::Sin(Turn),X*FMath::Sin(Turn)+Y*FMath::Cos(Turn))+W.Front*(1.+7.*Layer);
			Q.U=(Which%2+U)*.5;Q.V=(Which/2+V)*.5;
			Q.Tint=Layer?Pearl:Sun;Q.Alpha=FMath::Min(1.,Light*(.92+Pop));Q.Gain=1.4+1.2*Pop;Q.Block=.1;Q.Erode=.85*W.Cast;
			return Q;
		});
		for(int L=0;L<2;++L) Thread(Canvas,44,[&](double T){const double A=T*UE_DOUBLE_TWO_PI;return Face(FMath::Cos(A),FMath::Sin(A));},[&](double T){return L?10.:3.6;},
			[&](double T){return FMath::Min(1.,Light*(L?.45:.95));},L?Gold:Pearl,1.4,W.Time*.3,2.,.1);
	}
	// Summoning flash, then motes that stay with the shell.
	if(W.Cast>0.) Canvas.Card(DBCell::Burst,W.Centre+W.Front*(W.Rank>=3?42.:4.),(30.+.55*R)*W.Cast,W.Time*2.,Sun,W.Cast*.8,1.7,.1);
	for(int I=0;I<(W.Rank>=3?60:24);++I)
	{
		const double Clock=W.Time*(.3+.2*Hash(I,1))+Hash(I,2),T=Clock-FMath::FloorToDouble(Clock),A=Hash(I,3)*UE_DOUBLE_TWO_PI+T;
		const FVector At=W.Rank>=3?FVector(W.Centre.X,W.Centre.Y,W.Floor+8.+R*1.7*T)+Flat(A)*(R*(1.04+.10*Hash(I,4))*FMath::Sqrt(FMath::Max(.05,1.-.75*T*T))):
			W.Centre+(W.Side*FMath::Cos(A)+Z*FMath::Sin(A))*(R*(1.05+.35*T));
		Canvas.Card(I%5?DBCell::Glow:DBCell::Star,At,(I%5?4.2:8.)*(.7+.6*Hash(I,5)),.2,I%2?Sun:Pearl,FMath::Min(1.,Light*Bell(T)*.85),1.7,.1);
	}
	if(W.Impact>0.)
	{
		// The blow lands: a hard flash, sparks thrown back at the attacker and
		// two rings running off the glass.
		const double Flight=1.-W.Impact;
		const FVector Hit=W.Rank>=3?W.Centre+(W.Blow+Z*.18).GetSafeNormal()*R:W.Centre+W.Front*(R*.28);
		const FVector Out=W.Rank>=3?W.Blow:W.Front,S1=FVector::CrossProduct(Z,Out).GetSafeNormal(),S2=FVector::CrossProduct(Out,S1);
		Canvas.Card(DBCell::BigBurst,Hit,(34.+58.*W.Impact)*(W.Rank>=3?1.2:.8),Flight*2.,Pearl,FMath::Min(1.,W.Impact*1.3),2.3,.2);
		Canvas.Card(DBCell::Glow,Hit,130.*W.Impact,0.,Gold,W.Impact*.8,1.3,.1);
		for(int I=0;I<2;++I){const double Q=(20.+(120.+40.*I)*Flight)*(W.Rank>=3?1.:.6);Canvas.Sprite(DBCell::Ring,Hit+Out*(6.+22.*I*Flight),S1*Q,S2*Q,I?Gold:Sun,W.Impact*.85,1.4,.1);}
		for(int I=0;I<70;++I)
		{
			const double A=Hash(I,11)*UE_DOUBLE_TWO_PI;
			const FVector V=(S1*FMath::Cos(A)+S2*FMath::Sin(A))*(.35+Hash(I,12))+Out*(.35+.5*Hash(I,13));
			const double Far=(30.+110.*Hash(I,14))*(1.-FMath::Square(1.-Flight));
			Canvas.Dash(DBCell::Streak,Hit+V*Far-Z*(44.*Flight*Flight),V*(5.+15.*W.Impact),2.7,I%3?Gold:Pearl,W.Impact,2.4,.1);
		}
	}
}

void DBFx::Impact(FDBFxCanvas& Canvas,EDBElement Element,const FVector& Normal,const FVector& Sweep,uint32 Seed,double Age,bool bHeavy)
{
	const FLook& Look=LookOf(Element);
	const bool Fire=Element==EDBElement::Fire,Water=Element==EDBElement::Water,Bolt=Element==EDBElement::Lightning,Ice=Element==EDBElement::Ice;
	const double T=FMath::Clamp(Age/ImpactLife,0.,1.);
	if(T>=1.) return;
	const int Salt=int(Seed%997);
	const FVector Z=FVector::UpVector;
	const double Big=bHeavy?1.35:1.;
	const double Flash=1.-Step(.04,.38,T),Late=1.-Step(.35,1.,T);
	// Flash, a cut mark along the stroke, and one ring.
	Canvas.Card(DBCell::BigBurst,FVector::ZeroVector,(30.+42.*Step(0.,.22,T))*Big,Salt,FColor(255,244,222),Flash,2.1,.2);
	Canvas.Card(DBCell::Burst,FVector::ZeroVector,(40.+44.*T)*Big,Salt+T,Look.Line,Flash*.9,1.9,.15);
	Canvas.Card(DBCell::Glow,FVector::ZeroVector,92.*Big,0.,Look.Deep,Flash*.75,1.3,.1);
	Canvas.Dash(DBCell::Streak,FVector::ZeroVector,Sweep*((46.+70.*T)*Big),13.*Big*(1.-T),FColor(255,250,238),Flash,2.4,.2);
	Canvas.Card(DBCell::Ring,FVector::ZeroVector,(16.+78.*FMath::Sqrt(T))*Big,0.,Look.Line,Late*.55,1.2,.05);
	if(Bolt) for(int I=0;I<9;++I)
	{
		const int Tick=Salt+int(Age*26.);
		const double A=Hash(I,Tick)*UE_DOUBLE_TWO_PI,L=(30.+38.*Hash(I,Tick+1))*Big;
		const FVector D=Canvas.Right*FMath::Cos(A)+Canvas.Up*FMath::Sin(A);
		Canvas.Dash(DBCell::Bolt+I%4,D*L,D*L,L*.6,White,Late,2.1,.1);
	}
	if(Fire) for(int I=0;I<9;++I)
	{
		const double L=(24.+26.*Hash(I,Salt))*Big*(.5+.9*T);
		const FVector D=(Sweep*(Hash(I,Salt+1)*1.6-.5)+Z*(.7+.5*Hash(I,Salt+2))+Normal*.3).GetSafeNormal();
		// The flame cell burns from its lower edge, so its height runs along D.
		const FVector Side=FVector::CrossProduct(D,Canvas.Eye).GetSafeNormal();
		Canvas.Sprite(DBCell::Flame+I%4,D*(L*.9),Side*(L*.7),D*L*-1.,White,Late,1.35,.72,.7*T);
	}
	if(Water) for(int I=0;I<6;++I)
	{
		const double A=Hash(I,Salt)*UE_DOUBLE_TWO_PI;
		const FVector D=Canvas.Right*FMath::Cos(A)+Canvas.Up*FMath::Sin(A);
		Canvas.Card(DBCell::Foam,D*(46.*T*Big),(17.+26.*T)*Big,A,White,Late*.9,1.05,.8,.55*T);
	}
	const int Count=bHeavy?46:34;
	for(int I=0;I<Count;++I)
	{
		const FVector Loose=(FVector(Hash(I,Salt+3)-.5,Hash(I,Salt+4)-.5,Hash(I,Salt+5)-.5)*2.4);
		const double Fast=(I%4==0?560.:300.)*(.5+Hash(I,Salt+6))*Big;
		const FVector V=(Normal*.5+Sweep*(I%4==1?-.4:.9)+Z*.35+Loose).GetSafeNormal()*Fast;
		const double Drag=(1.-FMath::Exp(-5.*Age))/5.,Fall=Water||Ice?620.:260.;
		const FVector At=V*Drag-Z*(Fall*Age*Age*.5);
		const FVector Speed=V*FMath::Exp(-5.*Age)-Z*(Fall*Age);
		const double Alpha=1.-Step(.45+.5*Hash(I,Salt+7)-.3,.6+.4*Hash(I,Salt+7),T),Size=.7+.7*Hash(I,Salt+8);
		if(Water && I%3) Canvas.Dash(DBCell::Drop+I%2,At,Speed.GetSafeNormal()*(5.5*Size),3.8*Size,White,Alpha,1.25,.7);
		else if(Ice && I%3) Canvas.Dash(DBCell::Shard,At,(Speed.GetSafeNormal()+Loose*.4).GetSafeNormal()*(12.*Size),7.*Size,White,Alpha,1.3,.7);
		else Canvas.Dash(DBCell::Streak,At,Speed*(.034*Size)+Speed.GetSafeNormal()*3.,2.8*Size,I%3?FColor(255,176,74):Look.Spark,Alpha,2.4,.15);
	}
	if(!Water) for(int I=0;I<2;++I) Canvas.Card(DBCell::Smoke+I,Z*(30.*T)+Sweep*(22.*(I?-T:T)),(24.+46.*T)*Big,I+Salt,FColor(120,110,104),Bell(T)*.26,.45,.7,.3*T);
}
