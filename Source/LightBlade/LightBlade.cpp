#include "Modules/ModuleManager.h"

#if !WITH_EDITOR
#include "Engine/GameEngine.h"
#include "GenericPlatform/GenericApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/TraceAuxiliary.h"
#include "Widgets/SWindow.h"
#endif

class FLightBladeModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if !WITH_EDITOR
		// A packed game opened by LightBlade.exe itself has no switches, which would show the old test path.
		// The packing script stores those of "Play Light Blade.bat" in DefaultStart.txt: use them then.
		const FString Given = FCommandLine::Get();
		FString Start;
		if (!Given.Contains(TEXT("/Game/")) && FFileHelper::LoadFileToString(Start, *(FPaths::ProjectDir() / TEXT("DefaultStart.txt"))))
		{
			FDisplayMetrics Screen;
			FDisplayMetrics::RebuildDisplayMetrics(Screen);
			Start.TrimStartAndEndInline();
			if (Screen.PrimaryDisplayWidth > 0 && Screen.PrimaryDisplayHeight > 0)
				Start += FString::Printf(TEXT(" -ResX=%d -ResY=%d"), Screen.PrimaryDisplayWidth, Screen.PrimaryDisplayHeight);
			FString Rest = Given.TrimStartAndEnd();
			if (Rest.StartsWith(TEXT("LightBlade"))) Rest.RightChopInline(10);
			FCommandLine::Set(*(Start + TEXT(" ") + Rest));
			UE_LOG(LogTemp, Display, TEXT("Started without switches: %s"), FCommandLine::Get());
		}

		// A Development build opens port 1985 for Unreal's profiler with the first frame, and Windows Firewall then
		// asks the player about it. Nobody profiles the packed game, so tracing goes off, unless -trace asks for it.
		if (!FString(FCommandLine::Get()).Contains(TEXT("-trace")))
		{
			UE_LOG(LogTemp, Display, TEXT("Profiler port stays closed. The next line about tracing is expected."));
			FTraceAuxiliary::Panic();
		}

		// Without the build type and graphics format that Unreal adds.
		FCoreDelegates::OnPostEngineInit.AddLambda([]
		{
			const UGameEngine* Game = Cast<UGameEngine>(GEngine);
			if (const TSharedPtr<SWindow> Window = Game ? Game->GameViewportWindow.Pin() : nullptr) Window->SetTitle(FText::FromString(TEXT("Light Blade")));
		});
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FLightBladeModule, LightBlade, "LightBlade");
