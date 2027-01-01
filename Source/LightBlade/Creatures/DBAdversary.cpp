#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Engine/World.h"
#include "Player/DBAnimInstance.h"
#include "DBAssets.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

using namespace dblade;

namespace
{
	// The weapons use +Z from the grip to the tip. The crystal and the sword
	// fuller follow the weapon during both the telegraph and the swing.
	void EnchantArm(AActor* OwnerActor,UStaticMeshComponent* Weapon,bool Knight)
	{
		auto* Glow=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Blight"));
		if (!Glow) return;
		auto* Setting=NewObject<UProceduralMeshComponent>(OwnerActor);
		Setting->SetupAttachment(Weapon);
		Setting->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Setting->SetCullDistance(6800);
		Setting->RegisterComponent();
		TArray<FVector> P,N;
		TArray<int32> Tri;
		TArray<FVector2D> UV;
		auto Rod=[&](FVector Start,FVector End,double R0,double R1)
		{
			const FVector D=(End-Start).GetSafeNormal();
			FVector L,R;
			D.FindBestAxisVectors(L,R);
			R=FVector::CrossProduct(D,L);
			const int I=P.Num();
			for(int K=0;K<=8;++K)
			{
				const FVector Out=L*FMath::Cos(K*PI*.25)+R*FMath::Sin(K*PI*.25);
				P.Add(Start+Out*R0); P.Add(End+Out*R1);
				N.Add(Out); N.Add(Out);
				UV.Add(FVector2D(K/8.,0)); UV.Add(FVector2D(K/8.,1));
				const int J=I+K*2;
				if(K<8) Tri.Append({J,J+1,J+2,J+2,J+1,J+3});
			}
		};
		auto Finish=[&](int Index,UMaterialInterface* Mat)
		{
			Setting->CreateMeshSection(Index,P,Tri,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
			Setting->SetMaterial(Index,Mat);
			P.Reset(); N.Reset(); Tri.Reset(); UV.Reset();
		};
		if (Knight)
		{
			for (int Side:{-1,1})
			{
				Rod(FVector(0,0,12),FVector(14*Side,0,11),3.,1.7);
				Rod(FVector(14*Side,0,11),FVector(19*Side,0,19),1.8,.08);
				Rod(FVector(5*Side,0,11),FVector(9*Side,0,5),1.7,.05);
				Rod(FVector(0,0,15),FVector(2.5*Side,0,58),2.7,1.3);
			}
		}
		else
		{
			for (int J=0;J<6;++J)
			{
				const double A=J*PI/3.;
				const FVector Out(FMath::Cos(A),FMath::Sin(A),0);
				const FVector Bend=Out*12.+FVector(0,0,88.);
				Rod(FVector(0,0,67.),Bend,2.6,1.88);
				Rod(Bend,Out*8.+FVector(0,0,111.+(J%2)*5.),1.96,.05);
				Rod(Out*9.+FVector(0,0,83.),Out*16.+FVector(0,0,93.),1.49,.06);
			}
		}
		Finish(0,DBAssets::Material(TEXT("iron")));
		if (Knight)
		{
			for (int S:{-1,1})
			{
				Rod(FVector(0,S*2.,8),FVector(0,S*2.,12),.06,2.28);
				Rod(FVector(0,S*2.,12),FVector(0,S*2.,17),2.28,.07);
				Rod(FVector(0,S*2.7,16),FVector(1.4,S*2.4,28),.54,.37);
				Rod(FVector(1.4,S*2.4,28),FVector(-1.,S*1.85,35),.4,.26);
				Rod(FVector(-1.,S*1.85,35),FVector(0,S*.82,52),.26,.04);
			}
		}
		else
		{
			for (const FName Slot:Weapon->GetMaterialSlotNames())
				if (Slot.ToString().Contains(TEXT("crystal"))) Weapon->SetMaterialByName(Slot,Glow);
			Rod(FVector(0,0,80),FVector(0,0,94),.05,5.1);
			Rod(FVector(0,0,94),FVector(0,0,109),5.1,.05);
		}
		Finish(1,Glow);
		auto* Light=NewObject<UPointLightComponent>(OwnerActor);
		Light->SetupAttachment(Weapon);
		Light->SetRelativeLocation(FVector(0,0,Knight?14:94));
		Light->SetLightColor(FLinearColor(.67f,.08f,1.f));
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(Knight?3.f:39.f);
		Light->SetAttenuationRadius(Knight?95.f:232.f);
		Light->SetSourceRadius(10.f);
		Light->SetCastShadows(false);
		Light->MaxDrawDistance=3000.f;
		Light->RegisterComponent();
	}
}

void ADBMonster::BuildAdversary()
{
	const bool Knight=Rules.Kind==Species::Knight;
	TargetHeight=Knight?133.f:122.f;
	Adversary=NewObject<USkeletalMeshComponent>(this);
	Adversary->SetupAttachment(Pivot);
	Adversary->SetSkeletalMeshAsset(DBAssets::Find<USkeletalMesh>(TEXT("Hero/hero")));
	Adversary->SetRelativeRotation(FRotator(0,-90,0));
	Adversary->SetRelativeScale3D(FVector(Knight?1.24:1.13));
	Adversary->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Adversary->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	Adversary->RegisterComponent();
	if (Knight)
	{
		Adversary->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Adversary->SetVisibility(false,false);
		DressKnight(Adversary);
	}
	else
	{
		DressSorcerer(Adversary);
		Spell=NewObject<UStaticMeshComponent>(this);
		Spell->SetupAttachment(RootComponent);
		Spell->SetStaticMesh(DBAssets::Shape(TEXT("Sphere")));
		Spell->SetMaterial(0,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_Blight")));
		Spell->SetCastShadow(false);
		Spell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Spell->SetVisibility(false);
		Spell->RegisterComponent();
	}
	auto* Arm=NewObject<UStaticMeshComponent>(this);
	Arm->SetupAttachment(Adversary,TEXT("hand_r"));
	Arm->SetStaticMesh(DBAssets::Mesh(Knight?TEXT("sword"):TEXT("staff")));
	Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const auto Orientation=FRotationMatrix::MakeFromZX(FVector(.3174,.8688,.3799),FVector(.7466,.018,-.665)).Rotator();
	Arm->SetRelativeLocationAndRotation(FVector(-1.83,6.65,-6.68),Orientation);
	Arm->SetRelativeScale3D(FVector(Knight?1.23:1.));
	Arm->RegisterComponent();
	EnchantArm(this,Arm,Knight);
	// Soft local reflection from the seal on the gorget, independent of swing.
	auto* Seal=NewObject<UPointLightComponent>(this);
	Seal->SetupAttachment(Adversary,TEXT("spine_03"));
	Seal->SetRelativeLocation(FVector(0,53,31));
	Seal->SetIntensityUnits(ELightUnits::Lumens);
	Seal->SetLightColor(Knight?FLinearColor(1,.21f,.46f):FLinearColor(.72f,.57f,1));
	Seal->SetIntensity(Knight?4.f:15.f);
	Seal->SetSourceRadius(24);
	Seal->SetAttenuationRadius(148);
	Seal->SetCastShadows(false);
	Seal->MaxDrawDistance=3600;
	Seal->RegisterComponent();
	for (const TCHAR* Clip:{TEXT("guard"),TEXT("jog"),TEXT("death"),TEXT("hit"),TEXT("heavy"),TEXT("cast"),TEXT("cast_loop"),TEXT("ready")})
		EnemyClips.Add(FName(Clip),DBAssets::Find<UAnimSequence>(FString(TEXT("Hero/A_"))+Clip));
}

void ADBMonster::AnimateAdversary(float DeltaSeconds)
{
	const bool Magic=Rules.Kind==Species::Sorcerer;
	const bool Charge=Rules.State==MonsterState::Windup, Strike=Rules.State==MonsterState::Strike;
	const bool Moving=Rules.State==MonsterState::Engage || Rules.State==MonsterState::Return;
	if (Spell)
	{
		Spell->SetVisibility(Charge || Strike);
		if (Charge || Strike)
		{
			float Reach=100.f*Rules.Attack().MaxRange;
			if(Strike)
				if(auto* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>())
					Reach=Mode->AttackReach(GetActorLocation()+FVector(0,0,99),Aim,Reach);
			const float Power=Charge ? FMath::Clamp(float(Rules.Frame)/Rules.WindupFrames(),0.f,1.f):1.f;
			Spell->SetWorldLocation(GetActorLocation()+Aim*(Strike?Reach*.5:70.)+FVector(0,0,Strike?99.:142.));
			Spell->SetWorldRotation(Aim.Rotation());
			Spell->SetWorldScale3D(Strike ? FVector(Reach/100,.18,.18) : FVector(.08+.37*Power));
		}
	}
	auto* Anim=Cast<UDBAnimInstance>(Adversary->GetAnimInstance());
	if (!Anim) return;
	FName Action=Magic ? TEXT("ready"):TEXT("guard");
	bool Loop=true;
	float Pin=-1.f;
	if (!Alive()) { Action=TEXT("death"); Loop=false; }
	else if (Rules.State==MonsterState::Broken) { Action=TEXT("hit"); Loop=false; }
	else if (Moving) Action=TEXT("jog");
	else if (Charge || Strike || Rules.State==MonsterState::Recover)
	{
		Action=Magic?TEXT("cast"):TEXT("heavy");
		Loop=false;
		if (auto* Clip=EnemyClips.FindRef(Action).Get())
		{
			const auto& A=Rules.Attack();
			const float Phase=Charge ? .45f*Rules.Frame/Rules.WindupFrames() :
				Strike ? .45f+.23f*Rules.Frame/A.Active : .68f+.32f*Rules.Frame/A.Recovery;
			Pin=Clip->GetPlayLength()*FMath::Clamp(Phase,0.f,1.f);
		}
	}
	Anim->Play(EnemyClips.FindRef(Action),.12f);
	Anim->Advance(Freeze>0?0.f:DeltaSeconds,1.f,Loop,Pin);
	if(!Magic && HordeSite==INDEX_NONE)
	{
		// Open the duellist's guard with the arm, keeping the gauntlet and
		// sword on the same socket. Follow the animation cross-fade.
		const auto* Guard=EnemyClips.FindRef(TEXT("guard")).Get();
		const float Alpha=FMath::SmoothStep(0.f,1.f,Anim->Blend);
		const float Weight=Anim->Current==Guard ? Alpha : Anim->Previous==Guard ? 1.f-Alpha : 0.f;
		auto& Layer=Anim->Resident.Layer;
		Layer.Active=Guard && Weight>0.f;
		if(Layer.Active)
		{
			Layer.Joints[0]={Adversary->GetBoneIndex(TEXT("upperarm_r")),FQuat(FVector::UpVector,FMath::DegreesToRadians(6.f*Weight))};
			Layer.Joints[1]={Adversary->GetBoneIndex(TEXT("hand_r")),FQuat(FVector::RightVector,FMath::DegreesToRadians(-11.f*Weight))};
		}
	}
}
