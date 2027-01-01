#include "Diagnostics/DBTrialMode.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "TimerManager.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "Landscape.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ImageUtils.h"
#include "ImageCore.h"

bool ADBTrialMode::Plant(UWorld* World, UStaticMesh* Mesh, UMaterialInterface* Surface, const TArray<FTransform>& Transforms)
{
    if (!World || !Mesh || !Surface || Transforms.IsEmpty()) return false;
    AActor* Group = World->SpawnActor<AActor>();
    Group->SetActorLabel(TEXT("Planting_") + Mesh->GetName());
    auto* Plants = NewObject<UHierarchicalInstancedStaticMeshComponent>(Group);
    Group->AddInstanceComponent(Plants);
    Group->SetRootComponent(Plants);
    Plants->SetMobility(EComponentMobility::Static);
    Plants->SetStaticMesh(Mesh);
    Plants->SetMaterial(0, Surface);
    Plants->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plants->SetCastShadow(false);
    Plants->SetCullDistances(3500, 5800);
    Plants->RegisterComponent();
    Plants->AddInstances(Transforms, false, true);
    return Plants->GetInstanceCount() == Transforms.Num();
}

bool ADBTrialMode::BuildTerrain(UWorld* World, UMaterialInterface* Ground)
{
    const FString File = FPaths::ProjectDir() / TEXT("SourceAssets/world/height.png");
    FImage Image;
    constexpr int32 N = 4033;
    if (!World || !Ground || !FImageUtils::LoadImage(*File, Image) ||
        Image.Format != ERawImageFormat::G16 || Image.SizeX != N || Image.SizeY != N)
        return false;

    TMap<FGuid, TArray<uint16>> Heights;
    Heights.Add(FGuid()).Append(Image.AsG16().GetData(), N*N);
    TMap<FGuid, TArray<FLandscapeImportLayerInfo>> Layers;
    Layers.Add(FGuid());
    ALandscape* Land = World->SpawnActor<ALandscape>();
    Land->SetActorLocation(FVector(-403200, -403200, 0));
    Land->SetActorScale3D(FVector(200, 200, 400));
    Land->LandscapeMaterial = Ground;
    Land->Import(FGuid::NewGuid(), 0, 0, N-1, N-1, 2, 63, Heights, *File,
        Layers, ELandscapeImportAlphamapType::Additive, {});
    Land->PostEditChange();
    return Land->LandscapeComponents.Num() == 1024;
}
#endif

ADBTrialMode::ADBTrialMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ASpectatorPawn::StaticClass();
}

void ADBTrialMode::BeginPlay()
{
    Super::BeginPlay();
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    if (!FParse::Param(FCommandLine::Get(), TEXT("TrialBench")))
    {
        if (APawn* Pilot = PC->GetPawn())
        {
            Pilot->SetActorLocation(FVector(222024, 23268, 8016));
            PC->SetControlRotation(FRotator(-14.7, 9.3, 0));
            UE_LOG(LogTemp, Display, TEXT("Trial flight ready %s"), *Pilot->GetName());
            if (FParse::Param(FCommandLine::Get(), TEXT("TrialCheck")))
            {
                FTimerHandle Capture;
                GetWorldTimerManager().SetTimer(Capture, [] { FScreenshotRequest::RequestScreenshot(false); }, 7.f, false);
            }
        }
        return;
    }
    Shot = GetWorld()->SpawnActor<ACameraActor>();
    PC->SetViewTarget(Shot);
    Start = FPlatformTime::Seconds();
}

void ADBTrialMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Shot) return;
    const double Now = FPlatformTime::Seconds();
    const double T = Now - Start;
    const FVector Hall(225474, 23718, 6866);
    const FVector Eye = Hall + FVector(-3300, 1400 * FMath::Sin(T * PI / 10), 360);
    Shot->SetActorLocationAndRotation(Eye, (Hall + FVector(0, 0, 460) - Eye).Rotation());
    if (!bCaptured && T >= 7)
    {
        bCaptured = true;
        FScreenshotRequest::RequestScreenshot(false);
    }
    if (T < 10) return;
    if (Last > 0) Frames.Add((Now - Last)*1000);
    Last = Now;
    if (T >= 30 && !Frames.IsEmpty())
    {
        Frames.Sort();
        double Sum = 0;
        for (double Frame : Frames) Sum += Frame;
        UE_LOG(LogTemp, Display, TEXT("TrialResult %d frames %.2f FPS p95 %.2f ms p99 %.2f ms"),
            Frames.Num(), Frames.Num()*1000/Sum, Frames[Frames.Num()*95/100], Frames[Frames.Num()*99/100]);
        FPlatformMisc::RequestExit(false);
    }
}
