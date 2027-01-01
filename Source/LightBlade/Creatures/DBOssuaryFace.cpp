#include "Creatures/DBMonster.h"
#include "Components/SkeletalMeshComponent.h"
#include "DBAssets.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace OssuaryFace
{
	uint8 Channel(double Value)
	{
		return uint8(FMath::Clamp(Value+.5,0.,255.));
	}

	// The shoulder blades, ribs and claws share the tooth material. Work
	// in the imported bind pose so the pigment follows each joint and
	// survives changes of triangulation. Preserve the sculpt's local grain.
	void Stain(FColor& C,double Value,double Marrow,double Wear)
	{
		C.R=Channel(C.R*Value+Wear);
		C.G=Channel(C.G*Value*(1.-.54*Marrow)+Wear*.72);
		C.B=Channel(C.B*Value*(1.-.43*Marrow)+Wear*.41);
	}

	void Paw(FColor& C,const FVector& P,const FVector& N,bool Bone)
	{
		// The four digits splay from X=48.5. The two outer toes and
		// nail beds end ~3 cm short of the centre pair on all four feet.
		const double Spread=FMath::Abs(FMath::Abs(P.X)-48.5);
		const double Along=P.Y+(P.Y<0. ? 132.1 : 0.)+FMath::SmoothStep(9.,17.,Spread)*3.2;
		const double Top=FMath::SmoothStep(-.1,.92,N.Z);
		if(Bone)
		{
			const double Tip=FMath::SmoothStep(92.,102.,Along);
			const double Edge=FMath::SmoothStep(.32,.83,N.Z+.28*N.Y);
			Stain(C,.51+.76*Tip,1.-Tip,Tip*(18.+47.*Edge));
			return;
		}
		// Light on the knuckles, blood-dark creases across the joints,
		// and a thin highlight on each extensor tendon.
		const double Pad=FMath::SmoothStep(2.,10.,P.Z);
		const double Fold=1.-FMath::SmoothStep(.6,3.7,FMath::Abs(Along-80.));
		const double NailBed=FMath::SmoothStep(88.,95.,Along);
		const double Density=(.49+.6*Pad)*(1.-Fold*.47);
		const double Knuckle=1.-FMath::SmoothStep(1.,6.,FMath::Abs(Along-86.));
		const double Cord=FMath::Square(Top)*(1.-Fold)*(1.-NailBed);
		Stain(C,Density,.77*NailBed+.23*Fold,Cord*(13.+23.*Knuckle));
	}

	void Rib(FColor& C,const FVector& P,const FVector& N,double Out,double Fleck)
	{
		// Each rib curves down around the thorax. Its crown points
		// upwards at the spine and downwards at the sternum. The sides
		// are almost touching and need the dark occlusion between ribs.
		const double Vertical=FMath::Clamp((P.Z-120.)/31.,-1.,1.);
		const double Radial=Out*FMath::Sqrt(1.-Vertical*Vertical)+N.Z*Vertical;
		const double Ridge=FMath::SmoothStep(.18,.9,Radial);
		const double Ends=FMath::SmoothStep(7.,21.,FMath::Abs(P.X));
		const double Streak=FMath::SmoothStep(.58,.96,Fleck)*Ends;
		const double Edge=Ridge*(.52+.48*Ends)*(1.-.55*Streak);
		Stain(C,.24+.78*Edge,.78*(1.-Edge),12.*Edge);
	}

	void Limbs(FColor& C,const FVector& P,const FVector& N,bool Bone)
	{
		const double X=FMath::Abs(P.X),Y=P.Y,Z=P.Z;
		if(Z<23. && X>22.) { Paw(C,P,N,Bone); return; }
		// Keep all paint off the jaw, ears, neck, tail and dorsal spines.
		const double NeckLimit=(Bone || Z<87.) ? 75. : 48.;
		if(Y < -99. || Y>NeckLimit || Z>157. || X<6. || (X<15. && Z>132.)) return;
		const double Out=P.X<0. ? -N.X : N.X;
		const double Fleck=.5+.27*FMath::Sin(P.X*.36+Y*.23+Z*.11)
			+.23*FMath::Sin(P.X*.13-Y*.47+Z*.31);
		if(Bone && Z>86. && X<37. && Y>-41. && Y<45. && (X<30. || Y<23.))
		{
			Rib(C,P,N,Out,Fleck);
			return;
		}
		if(X<17. || (Y>-34. && Y<14.)) return;
		// Follow the two bends of a digitigrade leg. The leading
		// ridge reverses between the paired forearms and hind legs.
		const bool Front=Y>0.;
		const double Bend=Front ? Z-74. : Z-77.;
		const double Axis=Front ? Y-25.-FMath::Max(.44*Bend,-.76*Bend)
			: -Y-43.-FMath::Max(.33*Bend,-.79*Bend);
		const double Cord=FMath::Abs(Axis+1.9*Fleck-1.);
		const double Joint=1.-FMath::SmoothStep(2.,11.,FMath::Abs(Bend));
		const double Raised=FMath::SmoothStep(.08,.93,Out+.28*N.Z);
		if(!Bone)
		{
			const double Tendon=1.-FMath::SmoothStep(.55,3.4,Cord);
			const double Muscle=FMath::SmoothStep(.42,.98,Fleck);
			const double Pale=Raised*(6.+Tendon*21.+Muscle*11.)*(1.-.65*Joint);
			Stain(C,.52+.52*Raised+.23*Fleck,.39*Joint+.19*(1.-Tendon),Pale);
			return;
		}

		// A raised scapular spine and chipped lower lip. Darken the
		// tendon channel beside it so the blade reads against the arm.
		if(Front && Z>=99. && X>=35. && Y>=29.)
		{
			const double Track=Y-34.-.011*FMath::Square(Z-108.)+Fleck;
			const double Rim=1.-FMath::SmoothStep(.55,3.6,FMath::Abs(Track));
			const double Groove=1.-FMath::SmoothStep(.25,2.3,FMath::Abs(Track+3.5));
			const double Wear=Raised*(1.-Groove)*(.61+.39*Fleck);
			Stain(C,.24+.66*Wear,.18+.74*Groove,Wear*(14.+48.*Rim));
			return;
		}
		// Exposed shafts retain narrow strips of connective tissue.
		// Separate the growths at each elbow from the long bone beneath.
		const double Ridge=1.-FMath::SmoothStep(.75,5.2,Cord);
		const double Spur=FMath::SmoothStep(40.,48.,X)*(1.-FMath::SmoothStep(9.,20.,FMath::Abs(Bend)));
		const double Exposed=Raised*(.26+.64*Ridge+.25*Fleck)*(1.-.7*Joint);
		const double Ivory=FMath::Max(Exposed,Spur);
		Stain(C,.38+.66*Ivory,.73*(1.-Ivory),Ivory*(Bend>0. ? 59. : 28.));
	}

	// The VI eye slot is entirely white in vertex paint. Use its curved,
	// skinned surface directly. Each cornea points 25 degrees outwards.
	FColor Iris(const FVector& P, int32 Level)
	{
		const double X=(FMath::Abs(P.X)-19.76)*.9077-(P.Y-108.636)*.4196;
		const double Z=P.Z-126.34;
		const double R=FMath::Sqrt(X*X+Z*Z);
		const double Edge=1.-FMath::SmoothStep(1.13,2.42,R);
		const double Core=1.-FMath::SmoothStep(.48,1.37,R);
		// Preserve the centre at distance when the tiny pupil is subpixel.
		const double Pupil=Level>0 ? 1. : FMath::SmoothStep(.14,.55,R);
		const double Gleam=Level>0 ? 0. : 1.-FMath::SmoothStep(.04,.34,
			FMath::Square(X+.55)+FMath::Square(Z-.49));
		const double Light=Core*Pupil;
		return FColor(Channel(1.+3.*Edge+64.*Light+73.*Gleam),
			Channel(2.+36.*Edge*Pupil+96.*Light+60.*Gleam),
			Channel(4.+89.*Edge*Pupil+86.*Light+42.*Gleam),255);
	}

	// Coordinates in the reference pose, before the gameplay scale. The
	// upper tooth roots form a shallow arc. The lower teeth follow the
	// mandible diagonally even when the jaw is open in the reference pose.
	void Carve(FColor& C,const FVector& P,bool Enamel)
	{
		const double X=FMath::Abs(P.X),Y=P.Y,Z=P.Z;
		if(Y<92. || X>29. || Z<54. || Z>151.) return;
		const double LowerLine=192.-Y;
		if(Enamel)
		{
			if(X>20. || Z>109. || Y<96.) return;
			const double Base=FMath::Min(FMath::Abs(Z-103.),FMath::Abs(Z-LowerLine));
			const double Tip=FMath::SmoothStep(.5,5.5,Base);
			// Warm roots, clean enamel facing the sky, retain each tooth's
			// individual mottling from the original vertex colours.
			C.R=Channel(C.R*(.82+.77*Tip)+18.*Tip);
			C.G=Channel(C.G*(.56+.97*Tip)+13.*Tip);
			C.B=Channel(C.B*(.38+.98*Tip)+6.*Tip);
			return;
		}

		const double Orbit=FMath::Square((X-19.76)/7.1)+FMath::Square((Z-126.34)/5.6);
		const double Socket=(1.-FMath::SmoothStep(.45,1.42,Orbit))*FMath::SmoothStep(97.,105.,Y);
		const double Maxilla=FMath::SmoothStep(98.,119.,Y)*(1.-FMath::SmoothStep(1.5,7.,FMath::Abs(Z-103.)));
		const double Jaw=FMath::SmoothStep(102.,118.,Y)*(1.-FMath::SmoothStep(1.,5.,FMath::Abs(Z-LowerLine)));
		const double Gum=FMath::Max(Maxilla,Jaw);
		const double Nostrils=FMath::SmoothStep(128.,137.,Y)*(1.-FMath::SmoothStep(112.,123.,Z));
		// Thin central suture through the skull and nasal bridge. Keep it
		// out of the jaw and nostrils. The offset follows the bind pose.
		const double Bridge=FMath::SmoothStep(103.,107.,Y)*FMath::SmoothStep(117.,124.,Z)*
			(1.-FMath::SmoothStep(141.,149.,Z));
		const double Seam=Bridge*(1.-FMath::SmoothStep(.22,1.32,FMath::Abs(P.X-.42*FMath::Sin(.81*Z))));
		const double Value=(1.-.68*Socket)*(1.-.43*Seam)*(1.-.38*Nostrils);
		C.R=Channel(C.R*Value*(1.-.41*Gum));
		C.G=Channel(C.G*Value*(1.-.77*Gum));
		C.B=Channel(C.B*Value*(1.-.72*Gum));
	}
}

bool ADBMonster::PaintOssuaryFace()
{
	const auto* Mesh=HunterRig->GetSkeletalMeshAsset();
	const auto* Data=Mesh ? Mesh->GetResourceForRendering() : nullptr;
	if(!Data || Data->LODRenderData.Num()==0) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	const int32 Head=Ref.FindBoneIndex(TEXT("head"));
	if(Head==INDEX_NONE) return false;
	FTransform Bind=Ref.GetRefBonePose()[Head];
	for(int32 I=Ref.GetParentIndex(Head);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
		Bind=Bind*Ref.GetRefBonePose()[I];
	const double Scale=Bind.GetLocation().Z/117.173;
	if(Scale<=0. || FMath::Abs(Bind.GetLocation().Y/Scale-80.598)>1.) return false;

	int32 Eye=INDEX_NONE, Bone=INDEX_NONE, Hide=INDEX_NONE;
	for(int32 Slot=0;Slot<HunterRig->GetNumMaterials();++Slot)
	{
		auto* Surface=HunterRig->GetMaterial(Slot);
		if(!Surface) continue;
		const FName Name=Surface->GetFName();
		if(Name==FName(TEXT("M_OssuaryHoundBeastVI_eye"))) Eye=Slot;
		if(Name==FName(TEXT("M_OssuaryBoneVI"))) Bone=Slot;
		if(Name==FName(TEXT("M_OssuaryHideVI"))) Hide=Slot;
	}
	if(Eye==INDEX_NONE) return false;
	auto* Iris=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_eye"));
	if(!Iris) return false;

	// This extra pass uses the existing colour override. If a streamed
	// LOD has no CPU normals, retain the previous finish on every limb.
	bool PaintBody=Hide!=INDEX_NONE && Bone!=INDEX_NONE;
	for(const auto& LOD:Data->LODRenderData)
	{
		const auto& Basis=LOD.StaticVertexBuffers.StaticMeshVertexBuffer;
		if(!Basis.GetAllowCPUAccess() || !Basis.GetTangentData() || Basis.GetNumVertices()!=LOD.GetNumVertices())
		{
			PaintBody=false;
			break;
		}
	}

	// Prepare the overrides together before registration. If a cooked
	// mesh discarded CPU data, let the existing socket-based eyes take over.
	TArray<TArray<FColor>,TInlineAllocator<3>> Paint;
	for(const auto& LOD:Data->LODRenderData)
	{
		const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
		const auto& Source=LOD.StaticVertexBuffers.ColorVertexBuffer;
		const uint32 Count=LOD.GetNumVertices();
		if(!Count || !Positions.GetAllowCPUAccess() || !Positions.GetVertexData() ||
			!Source.GetAllowCPUAccess() || !Source.GetVertexData() ||
			Source.GetNumVertices()!=Count || Positions.GetNumVertices()!=Count) return false;
		auto& Colours=Paint.AddDefaulted_GetRef();
		Source.GetVertexColors(Colours);
		if(uint32(Colours.Num())!=Count) return false;
		int32 EyesFound=0;
		for(const auto& Section:LOD.RenderSections)
		{
			const int32 Slot=Section.MaterialIndex;
			if(Slot!=Eye && Slot!=Hide && Slot!=Bone) continue;
			if(Section.BaseVertexIndex>=Count || Section.NumVertices>Count-Section.BaseVertexIndex) return false;
			const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
			for(uint32 I=Section.BaseVertexIndex;I<End;++I)
			{
				const FVector P=FVector(Positions.VertexPosition(I))/Scale;
				if(Slot==Eye)
				{
					Colours[I]=OssuaryFace::Iris(P,Paint.Num()-1);
					if(Colours[I].B>=40) EyesFound|=P.X<0. ? 1 : 2;
				}
				else if(P.Y>=92. && P.Z>=54.) OssuaryFace::Carve(Colours[I],P,Slot==Bone);
				else if(PaintBody)
				{
					const auto N=LOD.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(I);
					OssuaryFace::Limbs(Colours[I],P,FVector(N.X,N.Y,N.Z),Slot==Bone);
				}
			}
		}
		if(EyesFound!=3) return false;
	}
	for(int32 Level=0;Level<Paint.Num();++Level) HunterRig->SetVertexColorOverride(Level,Paint[Level]);
	HunterRig->SetMaterial(Eye,Iris);
	UE_LOG(LogTemp,Display,TEXT("Hunter eyes: %s on %s, skinned irises across %d LODs, bone %d hide %d"),
		*Mesh->GetName(),*Ref.GetBoneName(Head).ToString(),Paint.Num(),Bone,Hide);
	if(PaintBody)
	{
		UE_LOG(LogTemp,Display,TEXT("OssuaryVI: rib, shoulder and paw paint across %d LODs"),Paint.Num());
	}
	return true;
}
