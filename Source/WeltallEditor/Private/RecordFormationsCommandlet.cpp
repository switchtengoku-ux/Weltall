#include "RecordFormationsCommandlet.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleRuntime.h"
#include "Battle/BattleScene.h"
#include "BattleShowRecording.h"
#include "Field/FieldMap.h"
#include "Game/BattleGameProgram.h"
#include "Game/GameLoop.h"
#include "HAL/FileManager.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderStaging.h"
#include "Tests/GameLoopTestGame.h"

#include <map>
#include <set>
#include <vector>

DEFINE_LOG_CATEGORY_STATIC(LogRecordFormations, Log, All);

namespace
{
	struct FFormationEntry
	{
		int32 Map = 0;
		int32 Formation = 0;
		Weltall::FBattleFormation Record;
		FString Enemies;
		bool bRecorded = false;
	};

	Weltall::FPadState Pressed(Weltall::EPadButton Button)
	{
		return Weltall::FPadState{Weltall::FPadState::Bit(Button)};
	}

	/** The battle's rules while it runs (written to by the tool alone: the HP kept up). */
	Weltall::FBattleContext* RunningBattle(FGameLoopTestGame& Game)
	{
		Weltall::FGameLoop* Loop = Game.Screen->Loop();
		const Weltall::FBattleGameProgram* Battle = Loop != nullptr ? Loop->Battle() : nullptr;
		return Battle != nullptr ? const_cast<Weltall::FBattleContext*>(&Battle->Runtime().Context()) : nullptr;
	}

	/** The enemy types a formation puts on its stage, sorted: the group of enemies it fights. */
	FString EnemyGroup(const Weltall::FBattleFormation& Record)
	{
		std::vector<int32> Types;
		for (const uint8 Type : Record.EnemyTypes)
		{
			if ((Type & 0x7F) != Weltall::FBattleFormation::EmptyType)
			{
				Types.push_back(Type & 0x7F);
			}
		}
		std::sort(Types.begin(), Types.end());
		Types.erase(std::unique(Types.begin(), Types.end()), Types.end());
		FString Out;
		for (const int32 Type : Types)
		{
			Out += FString::Printf(TEXT("%s%d"), Out.IsEmpty() ? TEXT("") : TEXT(","), Type);
		}
		return Out;
	}

	/** One formation fought and recorded for Seconds; whether its battle ran. */
	bool RecordBattle(const Weltall::FIso9660& Disc, const FString& Params, const FFormationEntry& Entry, double Seconds, const FString& Path)
	{
		FRenderStaging Staging;
		if (!FRenderStaging::Parse(Params, Staging))
		{
			return false;
		}
		FGameLoopTestGame Game;
		if (Game.Start(Disc, static_cast<uint16>(Entry.Map), [](Weltall::FGameSession&) {}))
		{
			return false;
		}
		Staging.Begin(*Game.Screen);
		double Elapsed = 0.0;
		double FoughtFor = 0.0;
		bool bAsked = false;
		bool bRecording = false;
		const int32 MostFrames = FMath::RoundToInt32((Seconds + 30.0) / FGameLoopTestGame::FrameSeconds);
		for (int32 Frame = 0; Frame < MostFrames; ++Frame)
		{
			Staging.Advance(*Game.Screen, Elapsed);
			if (!bAsked && Elapsed >= 2.0)
			{
				bAsked = Game.Screen->RequestBattle(static_cast<uint8>(Entry.Formation), 0);
			}
			Weltall::FPadState Held{};
			if (Weltall::FBattleContext* Context = RunningBattle(Game))
			{
				if (!bRecording)
				{
					StartBattleShowRecording(Path);
					bRecording = true;
				}
				// Nobody falls: the enemies act again and again, the party stays up.
				for (Weltall::FBattleCombatant& Combatant : Context->Combatants)
				{
					if (Combatant.MaxHp > 0 && Combatant.Hp > 0)
					{
						Combatant.Hp = Combatant.MaxHp;
					}
				}
				// A party member's turn: one Weak strike, then the combo's end.
				const Weltall::FBattlePartyInput& Party = Context->Party;
				if (Party.Depth > 0 && Party.Actor < Weltall::FBattleContext::PartySlotCount && FMath::Fmod(Elapsed, 0.5) < 0.1)
				{
					if (Party.MenuState >= 1 && Party.MenuState <= 10)
					{
						Held = Pressed(Weltall::EPadButton::Triangle);
					}
					else if (Party.MenuState == 5 || Party.MenuState == 100)
					{
						Held = Party.ButtonCount == 0 ? Pressed(Weltall::EPadButton::Triangle) : Pressed(Weltall::EPadButton::Circle);
					}
				}
				FoughtFor += FGameLoopTestGame::FrameSeconds;
				if (FoughtFor >= Seconds)
				{
					break;
				}
			}
			else if (bRecording)
			{
				// The battle ended (an escape, an event): what was seen is kept.
				break;
			}
			Game.Frame(Held);
			Elapsed += FGameLoopTestGame::FrameSeconds;
		}
		StopBattleShowRecording();
		return bRecording;
	}
}

URecordFormationsCommandlet::URecordFormationsCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 URecordFormationsCommandlet::Main(const FString& Params)
{
	FString Out;
	FParse::Value(*Params, TEXT("Out="), Out);
	double Seconds = 60.0;
	FParse::Value(*Params, TEXT("Seconds="), Seconds);
	int32 First = 0;
	int32 Count = 100000;
	FParse::Value(*Params, TEXT("First="), First);
	FParse::Value(*Params, TEXT("Count="), Count);
	if (Out.IsEmpty())
	{
		UE_LOG(LogRecordFormations, Error, TEXT("Usage: -run=RecordFormations -Out=Folder [-ScanOnly] [-Seconds=60] [-First=N -Count=N] [-State=Strong -Party=0,1,2]"));
		return 1;
	}
	Out = FPaths::ConvertRelativePathToFull(Out);
	IFileManager::Get().MakeDirectory(*Out, true);
	Weltall::FGameLibrary Library;
	const Weltall::FIso9660* Disc = FindTestDisc(Library);
	const auto Executable = Disc != nullptr ? Weltall::ReadBootExecutable(*Disc) : Weltall::TResult<Weltall::FPsxExecutable>(Weltall::MakeError("Disc 1 is not in the Games folder"));
	const auto Index = Executable ? Weltall::FGameFileIndex::Read(*Executable) : Weltall::TResult<Weltall::FGameFileIndex>(Executable.Error());
	if (!Index)
	{
		UE_LOG(LogRecordFormations, Error, TEXT("%hs"), Index.Error().Message.c_str());
		return 1;
	}

	// Every map's formations; the first map of each group of enemies is the one fought.
	std::vector<FFormationEntry> Entries;
	std::set<FString> Groups;
	for (int32 Map = 0; Map < Weltall::FieldMapCount; ++Map)
	{
		if (!Weltall::HoldsFieldMap(Disc->Image(), *Index, Map))
		{
			continue;
		}
		const auto Loaded = Weltall::LoadFieldMap(Disc->Image(), *Index, Map);
		if (!Loaded)
		{
			continue;
		}
		const std::vector<uint8>& Encounters = Loaded->Encounters;
		for (std::size_t At = 0, Formation = 0; At + Weltall::FBattleFormation::RecordSize <= Encounters.size() && Formation < 16; At += Weltall::FBattleFormation::RecordSize, ++Formation)
		{
			FFormationEntry Entry;
			Entry.Map = Map;
			Entry.Formation = static_cast<int32>(Formation);
			Entry.Record = Weltall::FBattleFormation::FromRecord(std::span<const uint8, Weltall::FBattleFormation::RecordSize>(Encounters.data() + At, Weltall::FBattleFormation::RecordSize));
			Entry.Enemies = EnemyGroup(Entry.Record);
			if (Entry.Enemies.IsEmpty())
			{
				continue;
			}
			const FString Group = FString::Printf(TEXT("%d:%s"), Entry.Record.Scene, *Entry.Enemies);
			const bool bEvent = (Entry.Record.Flags & Weltall::FormationFlags::EventBattle) != 0;
			Entry.bRecorded = !bEvent && Groups.insert(Group).second;
			Entries.push_back(Entry);
		}
	}
	FString List = TEXT("map\tformation\tscene\tflags\tenemies\trecorded\n");
	int32 ToRecord = 0;
	for (const FFormationEntry& Entry : Entries)
	{
		List += FString::Printf(TEXT("%d\t%d\t%d\t%02x\t%s\t%d\n"), Entry.Map, Entry.Formation, Entry.Record.Scene, Entry.Record.Flags, *Entry.Enemies, Entry.bRecorded ? 1 : 0);
		ToRecord += Entry.bRecorded ? 1 : 0;
	}
	FFileHelper::SaveStringToFile(List, *FPaths::Combine(Out, TEXT("formations.tsv")));
	UE_LOG(LogRecordFormations, Display, TEXT("%d formations, %d groups of enemies to record"), static_cast<int32>(Entries.size()), ToRecord);
	if (FParse::Param(*Params, TEXT("ScanOnly")))
	{
		return 0;
	}

	FString Recorded = TEXT("map\tformation\tscene\tenemies\tresult\n");
	int32 Number = 0;
	for (const FFormationEntry& Entry : Entries)
	{
		if (!Entry.bRecorded)
		{
			continue;
		}
		if (Number++ < First || Number > First + Count)
		{
			continue;
		}
		const FString Name = FString::Printf(TEXT("scene-%03d-map-%03d-f%d.tsv"), Entry.Record.Scene, Entry.Map, Entry.Formation);
		const bool bRan = RecordBattle(*Disc, Params, Entry, Seconds, FPaths::Combine(Out, Name));
		UE_LOG(LogRecordFormations, Display, TEXT("%s: %s"), *Name, bRan ? TEXT("recorded") : TEXT("no battle"));
		Recorded += FString::Printf(TEXT("%d\t%d\t%d\t%s\t%s\n"), Entry.Map, Entry.Formation, Entry.Record.Scene, *Entry.Enemies, bRan ? TEXT("ok") : TEXT("none"));
		FFileHelper::SaveStringToFile(Recorded, *FPaths::Combine(Out, TEXT("recorded.tsv")));
	}
	return 0;
}
