#pragma once

#include "CoreMinimal.h"
#include "World/DBMarchPlan.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** Everything the marching host keeps between two frames. The components belong to the world actor. */
class FDBNightMarch
{
public:
	static constexpr int32 Details = 3, Notes = 5;
	std::vector<DBMarch::FMarcher> Host;
	std::vector<DBMarch::FStone> Stones;
	TArray<DBMarch::FPlace> Places;
	/** Out of the ranks: a real monster stands there. */
	TArray<bool> Taken;
	TArray<int32> Slot;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Ranks[DBMarch::KindCount][Details];
	TArray<TWeakObjectPtr<UPointLightComponent>> Pools;
	double Walked = 0.;
	float Shown = 0.f;
	bool bReady = false, bVisible = false;
};
