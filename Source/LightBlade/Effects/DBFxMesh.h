#pragma once

#include "CoreMinimal.h"
#include "Effects/DBFxCanvas.h"

class UProceduralMeshComponent;

/** Carries painted effect shapes into Unreal: one mesh section for each sheet in use. */
namespace DBFx
{
	/** No collision, shadows or navigation. Also assigns every sheet, so the first cast does not hitch. */
	void Prepare(UProceduralMeshComponent* Mesh);
	/** Places the camera in the mesh's space and picks the exposure for day or night. */
	void Begin(FDBFxCanvas& Canvas,const UProceduralMeshComponent* Mesh);
	void Flush(UProceduralMeshComponent* Mesh,const FDBFxCanvas& Canvas);
}
