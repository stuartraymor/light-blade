#include "Effects/DBFxMesh.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "World/DBWorld.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Emissive strength of the painted sheets. The night exposure is several
// stops higher, so the same light needs far less there.
static TAutoConsoleVariable<float> CVarFxDay(TEXT("db.FxDay"),1.1f,TEXT("Brightness of magic and sword effects by day. Above 2 their colours burn out to white."));
static TAutoConsoleVariable<float> CVarFxNight(TEXT("db.FxNight"),.75f,TEXT("Brightness of magic and sword effects by night."));

void DBFx::Prepare(UProceduralMeshComponent* Mesh)
{
	static const TCHAR* Names[]={TEXT("Shell"),TEXT("Fire"),TEXT("Water"),TEXT("Arcane"),TEXT("Lightning"),
		TEXT("Ice"),TEXT("Light"),TEXT("Runes"),TEXT("Seals"),TEXT("Sprites")};
	static_assert(UE_ARRAY_COUNT(Names)==int(EDBSheet::Count));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	for(int I=0;I<int(EDBSheet::Count);++I)
	{
		UMaterialInterface* Paint=DBAssets::Find<UMaterialInterface>(FString(TEXT("FX/MI_FX_"))+Names[I]);
		// An older checkout without the sheets still shows plain light.
		if(!Paint)
		{
			UE_LOG(LogTemp,Warning,TEXT("DBFx: missing sheet %s, run build-magic.bat"),Names[I]);
			Paint=DBAssets::Material(TEXT("slash"));
		}
		Mesh->SetMaterial(I,Paint);
	}
}

void DBFx::Begin(FDBFxCanvas& Canvas,const UProceduralMeshComponent* Mesh)
{
	const UWorld* World=Mesh->GetWorld();
	const ADBGameMode* Mode=World->GetAuthGameMode<ADBGameMode>();
	Canvas.Exposure=Mode && Mode->bNight ? CVarFxNight.GetValueOnGameThread() : CVarFxDay.GetValueOnGameThread();
	// Under storm clouds, in the wood and at dusk the eye is wider open than at noon, and the same magic would burn out white.
	if(Mode && !Mode->bNight && Mode->World) Canvas.Exposure*=FMath::Pow(2.f,-FMath::Min(2.2f,Mode->World->EyeOpening()));
	const FTransform& Space=Mesh->GetComponentTransform();
	FVector Eye=Space.GetLocation()-FVector::ForwardVector*400.;
	FRotator Look=FRotator::ZeroRotator;
	const APlayerController* Player=World->GetFirstPlayerController();
	if(Player && Player->PlayerCameraManager)
	{
		Eye=Player->PlayerCameraManager->GetCameraLocation();
		Look=Player->PlayerCameraManager->GetCameraRotation();
	}
	const FRotationMatrix Axes(Look);
	Canvas.Eye=Space.InverseTransformPosition(Eye);
	Canvas.Right=Space.InverseTransformVectorNoScale(Axes.GetScaledAxis(EAxis::Y));
	Canvas.Up=Space.InverseTransformVectorNoScale(Axes.GetScaledAxis(EAxis::Z));
}

void DBFx::Flush(UProceduralMeshComponent* Mesh,const FDBFxCanvas& Canvas)
{
	static const TArray<FVector> NoNormals;
	static const TArray<FVector2D> NoCoordinates;
	static const TArray<FProcMeshTangent> NoTangents;
	for(int I=0;I<int(EDBSheet::Count);++I)
	{
		const FDBFxCanvas::FLayer& L=Canvas.Layers[I];
		const FProcMeshSection* Old=I<Mesh->GetNumSections() ? Mesh->GetProcMeshSection(I) : nullptr;
		const bool bHad=Old && Old->ProcVertexBuffer.Num()>0;
		if(L.F.IsEmpty())
		{
			if(bHad) Mesh->ClearMeshSection(I);
			continue;
		}
		// Keep the draw data while the layout stands. Only its vertices move.
		const bool bSame=bHad && Old->ProcVertexBuffer.Num()==L.P.Num() && Old->ProcIndexBuffer.Num()==L.F.Num() &&
			FMemory::Memcmp(Old->ProcIndexBuffer.GetData(),L.F.GetData(),L.F.Num()*sizeof(int32))==0;
		if(bSame) Mesh->UpdateMeshSection(I,L.P,NoNormals,L.UV,L.Mix,L.Wear,NoCoordinates,L.C,NoTangents);
		else Mesh->CreateMeshSection(I,L.P,L.F,NoNormals,L.UV,L.Mix,L.Wear,NoCoordinates,L.C,NoTangents,false);
	}
}
