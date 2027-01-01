#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DBTrialMode.generated.h"

UCLASS()
class ADBTrialMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADBTrialMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Trial")
    static bool Plant(UWorld* World, UStaticMesh* Mesh, UMaterialInterface* Surface, const TArray<FTransform>& Transforms);

    UFUNCTION(BlueprintCallable, Category="Trial")
    static bool BuildTerrain(UWorld* World, UMaterialInterface* Ground);
#endif
private:
    UPROPERTY()
    TObjectPtr<class ACameraActor> Shot;
    bool bCaptured = false;
    double Start = 0, Last = 0;
    TArray<double> Frames;
};
