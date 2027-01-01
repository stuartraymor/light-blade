#include "Creatures/DBAntlerFinish.h"

#include "DBAssets.h"
#include "Creatures/DBMonster.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "World/DBWorld.h"

namespace DBAntlerFinish
{
	struct FHoof
	{
		int32 Joint=INDEX_NONE;
		FVector Heel=FVector::ZeroVector,Toe=FVector::ZeroVector;
	};

	static void FitHooves(USkeletalMeshComponent& Skin,const FReferenceSkeleton& Ref,double Scale)
	{
		// The survey stance sits correctly, but even the supporting hoof
		// clears the ground by 4–9 cm in Run. Sample the actual heel and
		// toe after blending, leaving the lifted hoof free to swing.
		auto Measure=[&](const TCHAR* Name)
		{
			FHoof Foot;
			Foot.Joint=Ref.FindBoneIndex(FName(Name));
			if(Foot.Joint==INDEX_NONE) return Foot;
			FTransform Bind=Ref.GetRefBonePose()[Foot.Joint];
			for(int32 I=Ref.GetParentIndex(Foot.Joint);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
				Bind=Bind*Ref.GetRefBonePose()[I];
			const double X=Bind.GetLocation().X;
			Foot.Heel=Bind.InverseTransformPosition(FVector(X,-1.8*Scale,-2.*Scale));
			Foot.Toe=Bind.InverseTransformPosition(FVector(X,20.9*Scale,.35*Scale));
			return Foot;
		};
		const FHoof Left=Measure(TEXT("bl_footIV")),Right=Measure(TEXT("br_footIV"));
		if(Left.Joint==INDEX_NONE || Right.Joint==INDEX_NONE) return;
		Skin.RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(&Skin,[&Skin,Left,Right]()
		{
			if(!IsInGameThread() || !Skin.IsRegistered()) return;
			const auto* Hunter=Cast<ADBMonster>(Skin.GetOwner());
			if(!Hunter || Hunter->IsHidden() || !IsValid(Hunter->Terrain) || Hunter->Freeze>0) return;
			const auto& Pose=Skin.GetComponentSpaceTransforms();
			if(!Pose.IsValidIndex(Left.Joint) || !Pose.IsValidIndex(Right.Joint)) return;
			const FVector Relative=Skin.GetRelativeLocation();
			double Target=0.;
			using dblade::MonsterState;
			const auto State=Hunter->Rules.State;
			if(State==MonsterState::Engage || State==MonsterState::Return ||
				State==MonsterState::Rest || State==MonsterState::Suspect)
			{
				// The pivot is upright. Remove the previous correction before
				// testing this frame's four points against the terrain grid.
				auto Gap=[&](const FHoof& Foot,const FVector& Sample)
				{
					const FVector P=Skin.GetComponentTransform().TransformPosition(
						Pose[Foot.Joint].TransformPosition(Sample));
					return P.Z-Relative.Z-Hunter->Terrain->Elevation(P.X,P.Y);
				};
				const double A=FMath::Min(Gap(Left,Left.Heel),Gap(Left,Left.Toe));
				const double B=FMath::Min(Gap(Right,Right.Heel),Gap(Right,Right.Toe));
				Target=FMath::Clamp(-2.-FMath::Min(A,B),-10.,0.);
			}
			// Ease out for lunges, staggers and death. The actor, collision
			// and combat distances remain at their simulation coordinates.
			const double Blend=1.-FMath::Exp(-26.*Skin.GetWorld()->GetDeltaSeconds());
			const double Z=FMath::Lerp(Relative.Z,Target,Blend);
			if(FMath::Abs(Z-Relative.Z)>.025)
				Skin.SetRelativeLocation(FVector(Relative.X,Relative.Y,Z));
		}));
	}

	static uint8 Channel(double Value)
	{
		return uint8(FMath::Clamp(Value+.5,0.,255.));
	}

	// Bind-space centimetres. Both antlers and the teeth share the bone
	// material. The actual cranium and mandible are part of the hide.
	static void Tines(FColor& C,const FVector& P,const FVector& N)
	{
		// Rubbed points on all nine branches. The outer tips turn down and
		// the two inner tines angle forward, so height alone misses them.
		static const FVector Tips[]={
			{82.2,26.,352.8}, {46.5,78.3,292.5}, {46.2,35.5,284.},
			{8.8,75.1,306.5}, {57.6,32.4,302.3}, {93.5,72.8,306.2},
			{91.8,29.9,313.8}, {53.4,67.4,340.9}, {102.,24.9,331.6}
		};
		const FVector At(FMath::Abs(P.X),P.Y,P.Z);
		double DistSq=144.;
		for(const FVector& Tip:Tips) DistSq=FMath::Min(DistSq,FVector::DistSquared(At,Tip));
		const double Rub=1.-FMath::SmoothStep(1.,144.,DistSq);
		const double Ridge=FMath::SmoothStep(.13,.88,N.Z);
		const double Grain=.5+.27*FMath::Sin(.38*P.Y+.65*P.Z)+.23*FMath::Cos(.27*P.X+.14*P.Z);
		const double Bark=C.G*(.34+.42*Grain+.47*Ridge);
		const double Wear=(7.+8.*Grain)*Ridge+(34.+16.*Ridge)*Rub;
		C.R=Channel(1.27*Bark+Wear);
		C.G=Channel(1.07*Bark+.93*Wear);
		C.B=Channel(.96*Bark+.84*Wear);
	}

	static void Skull(FColor& C,const FVector& P,const FVector& N)
	{
		// Preserve the authored black cracks, cheek sinews and jaw hinges.
		if(C.G<6) return;
		const double X=FMath::Abs(P.X), Y=P.Y, Z=P.Z;
		const double Orbit=FMath::Square((X-5.55)/4.9)+FMath::Square((Z-249.5)/3.86);
		const double Socket=(1.-FMath::SmoothStep(.53,1.33,Orbit))*FMath::SmoothStep(65.,73.,Y);
		const double Nose=(1.-FMath::SmoothStep(.63,1.92,X))*FMath::SmoothStep(85.,92.,Y)*
			(1.-FMath::SmoothStep(1.1,3.7,FMath::Abs(Z-242.5)));
		const double Crack=FMath::Abs(P.X-.44*FMath::Sin(.66*Z)-.18*FMath::Cos(.88*Y));
		const double Suture=(1.-FMath::SmoothStep(.13,.78,Crack))*FMath::SmoothStep(250.,255.,Z);
		const double Stain=FMath::SmoothStep(228.,243.,Z);
		const double Outer=.53+.47*FMath::SmoothStep(55.,73.,Y);
		const double Cut=(1.-.94*Socket)*(1.-.87*Nose)*(1.-.67*Suture);
		const double Weather=.95+.09*FMath::Sin(P.X*.7+Z*.52)*FMath::Cos(Y*.28+Z*.47);
		const double Ivory=150.*C.G/(C.G+15.)*FMath::SmoothStep(4.,12.,double(C.G))*
			Outer*Cut*Weather*(.93+.17*N.Z);
		C.R=Channel(.09*C.R+Ivory*(.84+.12*Stain));
		C.G=Channel(Ivory*(.56+.51*Stain));
		C.B=Channel(Ivory*(.43+.75*Stain));
	}

	static void Mane(FColor& C,const FVector& P,const FVector& N)
	{
		// Pigment already varies from one lock to the next. Keep that
		// variation and silver the exposed sides of the charcoal guard hairs.
		const double Outside=P.X<0. ? -N.X : N.X;
		const double Frost=FMath::SmoothStep(.08,.93,N.Z+.29*Outside);
		const double Fibre=.22*C.R+.55*C.G+.19*C.B;
		const double Silver=Frost*(1.8+.44*Fibre);
		C.R=Channel(.75*Fibre+.84*Silver);
		C.G=Channel(1.18*Fibre+Silver);
		C.B=Channel(1.82*Fibre+1.13*Silver);
	}

	static void Throat(FColor& C,const FVector& P)
	{
		// The inner mouth and the stretched cheek tendons share a section
		// with the eyes. Leave the eyes, nostrils and chest entirely alone.
		if(P.Y<60. || P.Y>87. || P.Z>245. || P.Z<214.) return;
		if(C.R<3)
		{
			if(P.Z>240.) return; // Behind the nasal bridge.
			// Recede into shadow under the palate, with a dark wine edge
			// where the cheek meets the cavity.
			const double Lip=FMath::SmoothStep(2.2,6.5,FMath::Abs(P.X));
			const double Fold=Lip*(1.-FMath::SmoothStep(231.,239.,P.Z));
			C.R=Channel(1.+7.*Fold);
			C.G=Channel(1.2*Fold);
			C.B=Channel(2.1*Fold);
			return;
		}
		const double Tone=.49+.31*FMath::SmoothStep(66.,83.,P.Y);
		C.R=Channel(C.R*Tone);
		C.G=Channel(C.G*Tone*.78);
		C.B=Channel(C.B*Tone);
	}

	static void Surface(FColor& C,const FVector& P,const FVector& N,bool Bone)
	{
		if(Bone && P.Z<20. && FMath::Abs(P.X)>29.)
		{
			// Separate the two halves of the cloven hoof. Only the outer
			// lip is scuffed, with damp soil on the lowest few centimetres.
			const double Groove=FMath::SmoothStep(.6,4.4,FMath::Abs(FMath::Abs(P.X)-43.3));
			const double Rim=FMath::SmoothStep(1.,4.,P.Z)*(1.-FMath::SmoothStep(4.,7.,P.Z));
			const double Scuff=Groove*(.45+.55*FMath::Abs(N.Y))*(3.+7.*Rim)*
				(1.-FMath::SmoothStep(13.,20.,P.Z));
			const double Tone=.52+.51*Groove;
			C.R=Channel(C.R*Tone+Scuff);
			C.G=Channel(C.G*Tone+.82*Scuff);
			C.B=Channel(C.B*Tone+.67*Scuff);
			return;
		}
		if(Bone && P.Z>250. && P.Y>24.5)
		{
			Tines(C,P,N);
			return;
		}
		if(Bone && P.Y>75. && P.Z>226. && FMath::Abs(P.X)<8.)
		{
			// Each jaw has a separate line of enamel. Preserve dark roots.
			const double Enamel=C.G*(2.3+1.56*FMath::SmoothStep(.15,2.,FMath::Abs(P.Z-230.)));
			C.R=Channel(Enamel*1.26);
			C.G=Channel(Enamel);
			C.B=Channel(Enamel*.89);
			return;
		}
		if(!Bone && P.Z>225. && P.Y>55.9 && FMath::Abs(P.X)<16.)
		{
			Skull(C,P,N);
			return;
		}
		// The paired shoulder spines share the rib material. Let the long
		// shafts recede into the mane, picking out their upturned edges.
		if(Bone && P.Z>182. && P.Y<25. && P.Z+FMath::Abs(P.X)>258.5)
		{
			const double Edge=FMath::SmoothStep(.15,.84,N.Z);
			const double Quill=C.G*(.65+.57*Edge);
			C.R=Channel(.88*Quill);
			C.G=Channel(1.04*Quill);
			C.B=Channel(1.47*Quill+Edge);
			return;
		}
		if(Bone)
		{
			// Worn ridges stand clear of the darker tissue between ribs.
			const double Edge=FMath::SmoothStep(-.58,.54,N.Z);
			const double Tone=.63+.69*Edge;
			C.R=Channel(C.R*.74*Tone);
			C.G=Channel(C.G*1.13*Tone);
			C.B=Channel(C.B*1.88*Tone);
			return;
		}
		// Keep the darker, warmer tendons visible under the cooler coat.
		C.R=Channel(C.R*.63);
		C.G=Channel(C.G*1.08);
		C.B=Channel(C.B*2.07);
	}

	void Apply(USkeletalMeshComponent& Skin)
	{
		const auto* Mesh=Skin.GetSkeletalMeshAsset();
		const auto* Data=Mesh ? Mesh->GetResourceForRendering() : nullptr;
		if(!Data || Data->LODRenderData.Num()==0) return;
		const auto& Ref=Mesh->GetRefSkeleton();
		const int32 Head=Ref.FindBoneIndex(TEXT("headIV"));
		if(Head==INDEX_NONE) return;
		FTransform Bind=Ref.GetRefBonePose()[Head];
		for(int32 I=Ref.GetParentIndex(Head);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
			Bind=Bind*Ref.GetRefBonePose()[I];
		const double Scale=Bind.GetLocation().Z/245.44;
		if(Scale<=0. || FMath::Abs(Bind.GetLocation().Y/Scale-58.236)>1.) return;

		int32 Bone=INDEX_NONE,Hide=INDEX_NONE,Hair=INDEX_NONE,Wet=INDEX_NONE;
		for(int32 Slot=0;Slot<Skin.GetNumMaterials();++Slot)
		{
			const auto* Material=Skin.GetMaterial(Slot);
			if(!Material) continue;
			if(Material->GetFName()==FName(TEXT("M_AntleredForestHorrorHauntVI_hide"))) Hide=Slot;
			if(Material->GetFName()==FName(TEXT("M_AntleredForestHorrorHauntVI_bone"))) Bone=Slot;
			if(Material->GetFName()==FName(TEXT("M_AntleredForestHorrorHauntVI_hair"))) Hair=Slot;
			if(Material->GetFName()==FName(TEXT("M_AntleredForestHorrorHauntVI_wet"))) Wet=Slot;
		}
		if(Bone==INDEX_NONE || Hide==INDEX_NONE) return;
		FitHooves(Skin,Ref,Scale);

		// Muzzle, mouth cavity and eye sockets share the wet slot. The hide
		// has the same maps but raises roughness from .26 to .75. The small
		// luminous pupils are on an independent component.
		if(Wet!=INDEX_NONE) Skin.SetMaterial(Wet,Skin.GetMaterial(Hide));

		// If a cooked LOD discarded CPU buffers, retain the source colours
		// on all levels.
		TArray<TArray<FColor>,TInlineAllocator<3>> Paint;
		for(const auto& LOD:Data->LODRenderData)
		{
			const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
			const auto& Colours=LOD.StaticVertexBuffers.ColorVertexBuffer;
			const auto& Basis=LOD.StaticVertexBuffers.StaticMeshVertexBuffer;
			const uint32 Count=LOD.GetNumVertices();
			if(!Count || !Positions.GetAllowCPUAccess() || !Positions.GetVertexData() ||
				!Colours.GetAllowCPUAccess() || !Colours.GetVertexData() ||
				!Basis.GetAllowCPUAccess() || !Basis.GetTangentData() ||
				Positions.GetNumVertices()!=Count || Colours.GetNumVertices()!=Count || Basis.GetNumVertices()!=Count) return;
			auto& Coat=Paint.AddDefaulted_GetRef();
			Colours.GetVertexColors(Coat);
			if(uint32(Coat.Num())!=Count) return;
			bool HasHide=false,HasBone=false;
			for(const auto& Section:LOD.RenderSections)
			{
				const int32 Slot=Section.MaterialIndex;
				if(Slot!=Hide && Slot!=Bone && Slot!=Hair && Slot!=Wet) continue;
				if(Section.BaseVertexIndex>=Count || Section.NumVertices>Count-Section.BaseVertexIndex) return;
				HasHide|=Slot==Hide;
				HasBone|=Slot==Bone;
				const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
				for(uint32 I=Section.BaseVertexIndex;I<End;++I)
				{
					const FVector P=FVector(Positions.VertexPosition(I))/Scale;
					if(Slot==Wet)
					{
						Throat(Coat[I],P);
						continue;
					}
					const auto N=Basis.VertexTangentZ(I);
					if(Slot==Hair) Mane(Coat[I],P,FVector(N.X,N.Y,N.Z));
					else Surface(Coat[I],P,FVector(N.X,N.Y,N.Z),Slot==Bone);
				}
			}
			if(!HasHide || !HasBone) return;
		}
		for(int32 Level=0;Level<Paint.Num();++Level) Skin.SetVertexColorOverride(Level,Paint[Level]);

		// The VI mane has 6,900 fine ribbons with roots at V=0 and tips at
		// V=.83. Share the wolf's lengthwise guard hair colour and normal
		// maps in place of the generic hide texture on the hair section.
		auto* GuardHair=Hair!=INDEX_NONE ? DBAssets::Find<UMaterialInterface>(
			TEXT("ArtExpansion/Creatures/Beasts/SK_WolfDemonBeastVI/SK_WolfDemonBeastVI/Materials/M_WolfDemonBeastVI_hair")) : nullptr;
		if(GuardHair) Skin.SetMaterial(Hair,GuardHair);
		UE_LOG(LogTemp,Display,TEXT("AntlerVI: skull and tine paint across %d LODs, guard hair %d, matte muzzle %d"),
			Paint.Num(),int32(GuardHair!=nullptr),int32(Wet!=INDEX_NONE));
	}
}
