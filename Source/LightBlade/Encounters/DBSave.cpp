#include "Encounters/DBSave.h"

#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	constexpr uint32 Magic = 0x3153424C; // "LBS1"

	FString FileFor(const FString& Name, int32 Copy)
	{
		return FPaths::ProjectSavedDir() / TEXT("SaveGames") / FString::Printf(TEXT("%s_%d.lbs"), *Name, Copy);
	}
}

bool DBFiles::Write(USaveGame* Object, const FString& Name, int32 Copies)
{
	TArray<uint8> Body;
	if (!UGameplayStatics::SaveGameToMemory(Object, Body)) return false;

	const uint32 Header[2] = { Magic, FCrc::MemCrc32(Body.GetData(), Body.Num()) };
	TArray<uint8> File;
	File.Append(reinterpret_cast<const uint8*>(Header), sizeof(Header));
	File.Append(Body);

	const FString Temp = FileFor(Name, 0) + TEXT(".tmp");
	if (!FFileHelper::SaveArrayToFile(File, *Temp)) return false;

	IFileManager& Files = IFileManager::Get();
	for (int32 Copy = Copies - 1; Copy > 0; --Copy)
	{
		if (Files.FileExists(*FileFor(Name, Copy - 1))) Files.Move(*FileFor(Name, Copy), *FileFor(Name, Copy - 1), true);
	}
	return Files.Move(*FileFor(Name, 0), *Temp, true);
}

USaveGame* DBFiles::Read(const FString& Name, int32 Copies)
{
	for (int32 Copy = 0; Copy < Copies; ++Copy)
	{
		TArray<uint8> File;
		if (!FFileHelper::LoadFileToArray(File, *FileFor(Name, Copy), FILEREAD_Silent) || File.Num() <= 8) continue;
		uint32 Header[2];
		FMemory::Memcpy(Header, File.GetData(), sizeof(Header));
		File.RemoveAt(0, sizeof(Header));
		if (Header[0] != Magic || Header[1] != FCrc::MemCrc32(File.GetData(), File.Num()))
		{
			UE_LOG(LogTemp, Warning, TEXT("Save %s copy %d is damaged, trying an older one"), *Name, Copy);
			continue;
		}
		if (USaveGame* Loaded = UGameplayStatics::LoadGameFromMemory(File)) return Loaded;
	}
	return nullptr;
}

void DBFiles::Remove(const FString& Name) { IFileManager::Get().Delete(*FileFor(Name, 0), false, true, true); }
