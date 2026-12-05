#include "RecordFieldMovesCommandlet.h"

#include "Field/FieldFrame.h"
#include "Field/FieldShowWatch.h"
#include "Game/GameLoop.h"
#include "Game/GameSession.h"
#include "Graphics/SpriteFrameKeys.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderStaging.h"
#include "SpriteCapture.h"
#include "Tests/GameLoopTestGame.h"

#include <cstdio>
#include <span>
#include <vector>

DEFINE_LOG_CATEGORY_STATIC(LogRecordFieldMoves, Log, All);

namespace
{
	using Weltall::EPadButton;
	using Weltall::FPadState;

	uint32 Bits(std::initializer_list<EPadButton> Buttons)
	{
		uint32 Out = 0;
		for (const EPadButton Button : Buttons)
		{
			Out |= FPadState::Bit(Button);
		}
		return Out;
	}

	struct FDirection
	{
		const TCHAR* Name;
		uint32 Held;
	};

	/** The d-pad's eight directions, as the player holds them. */
	const FDirection Directions[] = {
		{TEXT("up"), Bits({EPadButton::Up})},
		{TEXT("up-right"), Bits({EPadButton::Up, EPadButton::Right})},
		{TEXT("right"), Bits({EPadButton::Right})},
		{TEXT("down-right"), Bits({EPadButton::Down, EPadButton::Right})},
		{TEXT("down"), Bits({EPadButton::Down})},
		{TEXT("down-left"), Bits({EPadButton::Down, EPadButton::Left})},
		{TEXT("left"), Bits({EPadButton::Left})},
		{TEXT("up-left"), Bits({EPadButton::Up, EPadButton::Left})},
	};

	struct FFaceButton
	{
		const TCHAR* Name;
		EPadButton Button;
	};

	/** The face buttons tried with a direction and alone (one of them opens the menu: its steps record little). */
	const FFaceButton FaceButtons[] = {
		{TEXT("cross"), EPadButton::Cross},
		{TEXT("circle"), EPadButton::Circle},
		{TEXT("square"), EPadButton::Square},
		{TEXT("triangle"), EPadButton::Triangle},
	};

	struct FStep
	{
		FString Name;
		uint32 Held = 0;
		/** Held for this long (a tap: a tenth of a second), then nothing for Rest. */
		double Seconds = 0.0;
		double Rest = 0.0;
	};

	struct FRecording
	{
		FILE* File = nullptr;
		FSpriteCapture Sprites;
		int64 Tick = 0;
		FString Step = TEXT("start");
		uint32 Held = 0;
		~FRecording()
		{
			if (File != nullptr)
			{
				fclose(File);
			}
		}
	};

	/** Every character's frame of the tick, a line each. */
	void Write(FRecording& Made, const Weltall::FFieldFrame& Frame, const Weltall::FVram& Vram, const FString& Direction)
	{
		for (std::size_t Index = 0; Index < Frame.Characters.size(); ++Index)
		{
			const Weltall::FFieldCharacterView& View = Frame.Characters[Index];
			if (View.bOnFloor || View.FrameKey == 0)
			{
				continue;
			}
			Made.Sprites.Write(Vram, View.FrameKey, View.FrameShape, View.FrameLoose,
				std::span<const Weltall::FSpritePart>(View.FrameParts.data(), View.FrameParts.size()));
			fprintf(Made.File, "%lld\t%s\t%s\t%04x\t%zu\t%u\t%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%u\n",
				static_cast<long long>(Made.Tick), TCHAR_TO_UTF8(*Direction), TCHAR_TO_UTF8(*Made.Step), Made.Held, Index,
				View.BlendKey, Weltall::SpriteFrameKeyName(View.FrameKey).c_str(), Weltall::SpriteFrameShapeName(View.FrameShape).c_str(),
				Weltall::SpriteFrameLooseName(View.FrameLoose).c_str(), View.World[0], View.World[1], View.World[2],
				View.bFrameQuad ? 1 : 0, static_cast<int32>(View.FrameRefusal), static_cast<int32>(View.FrameParts.size()), View.DiagDrawFlags);
		}
		++Made.Tick;
	}

	/** One run of steps in a direction, a new game for it; false when the game did not start. */
	bool PlaySteps(const Weltall::FIso9660& Disc, const FString& Params, int32 Map, const FDirection& Direction,
		const std::vector<FStep>& Steps, const std::shared_ptr<FRecording>& Made)
	{
		FRenderStaging Staging;
		if (!FRenderStaging::Parse(Params, Staging))
		{
			return false;
		}
		FGameLoopTestGame Game;
		// No random battle cuts a step short; walking is the d-pad's, running the run button's.
		if (Game.Start(Disc, static_cast<uint16>(Map), [](Weltall::FGameSession& Session)
			{
				Weltall::FPlayerSettings Settings = Session.Settings();
				Settings.Balance.Encounters = Weltall::EEncounterRate::None;
				Settings.Controls.bAlwaysRun = false;
				Session.SetSettings(Settings);
			}))
		{
			return false;
		}
		Staging.Begin(*Game.Screen);
		const FString Name = Direction.Name;
		Weltall::WatchFieldFrames([Made, Name](const Weltall::FFieldFrame& Frame, const Weltall::FVram& Vram)
		{
			Write(*Made, Frame, Vram, Name);
		});
		double Elapsed = 0.0;
		for (const FStep& Step : Steps)
		{
			const double HeldUntil = Elapsed + Step.Seconds;
			const double RestUntil = HeldUntil + Step.Rest;
			const int64 TicksBefore = Made->Tick;
			while (Elapsed < RestUntil)
			{
				Staging.Advance(*Game.Screen, Elapsed);
				const bool bHeld = Elapsed < HeldUntil;
				Made->Step = bHeld ? Step.Name : Step.Name + TEXT("-rest");
				Made->Held = bHeld ? Step.Held : 0;
				Game.Frame(FPadState{static_cast<uint16>(Made->Held)});
				Elapsed += FGameLoopTestGame::FrameSeconds;
			}
			Weltall::FGameLoop* Loop = Game.Screen->Loop();
			UE_LOG(LogRecordFieldMoves, Display, TEXT("  %s %s: %lld ticks, field %d battle %d"), *Name, *Step.Name,
				static_cast<long long>(Made->Tick - TicksBefore), Loop != nullptr && Loop->Field() != nullptr, Loop != nullptr && Loop->Battle() != nullptr);
		}
		Weltall::WatchFieldFrames({});
		return true;
	}
}

URecordFieldMovesCommandlet::URecordFieldMovesCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 URecordFieldMovesCommandlet::Main(const FString& Params)
{
	FString Out;
	int32 Map = 15;
	double Seconds = 1.5;
	FParse::Value(*Params, TEXT("Out="), Out);
	FParse::Value(*Params, TEXT("Map="), Map);
	FParse::Value(*Params, TEXT("Seconds="), Seconds);
	if (Out.IsEmpty())
	{
		UE_LOG(LogRecordFieldMoves, Error, TEXT("Usage: -run=RecordFieldMoves -Out=Folder [-Map=15 -Party=c,a,b -State=Strong -LeaderAt=x,z,layer -Seconds=1.5]"));
		return 1;
	}
	Out = FPaths::ConvertRelativePathToFull(Out);
	IFileManager::Get().MakeDirectory(*Out, true);
	Weltall::FGameLibrary Library;
	const Weltall::FIso9660* Disc = FindTestDisc(Library);
	if (Disc == nullptr)
	{
		UE_LOG(LogRecordFieldMoves, Error, TEXT("Disc 1 is not in the Games folder"));
		return 1;
	}
	auto Made = std::make_shared<FRecording>();
	if (_wfopen_s(&Made->File, *FPaths::Combine(Out, TEXT("field.tsv")), L"w") != 0 || Made->File == nullptr
		|| !Made->Sprites.Open(FPaths::Combine(Out, TEXT("sprites"))))
	{
		UE_LOG(LogRecordFieldMoves, Error, TEXT("Cannot write into %s"), *Out);
		return 1;
	}
	fputs("tick\tdirection\tstep\theld\tcharacter\tblend\tkey\tshape\tloose\twx\twy\twz\tquad\trefusal\tparts\tflags\n", Made->File);
	// Each direction: standing, walking and each face button held with it in one game; each button tapped in a game of its
	// own (one of them leaves the field for a screen that would cut the rest short).
	for (const FDirection& Direction : Directions)
	{
		std::vector<std::vector<FStep>> Games(1);
		Games[0].push_back({TEXT("settle"), 0, 3.0, 0.0});
		Games[0].push_back({TEXT("stand"), 0, 2.0, 0.0});
		Games[0].push_back({TEXT("walk"), Direction.Held, Seconds, 1.5});
		for (const FFaceButton& Face : FaceButtons)
		{
			Games[0].push_back({FString(TEXT("hold-")) + Face.Name, Direction.Held | FPadState::Bit(Face.Button), Seconds, 1.5});
		}
		for (const FFaceButton& Face : FaceButtons)
		{
			std::vector<FStep>& Tap = Games.emplace_back();
			Tap.push_back({TEXT("settle"), 0, 3.0, 0.0});
			Tap.push_back({FString(TEXT("tap-")) + Face.Name, FPadState::Bit(Face.Button), 0.1, 2.5});
			Tap.push_back({FString(TEXT("walk-tap-")) + Face.Name, Direction.Held, 0.5, 0.0});
			Tap.push_back({FString(TEXT("moving-tap-")) + Face.Name, Direction.Held | FPadState::Bit(Face.Button), 0.1, 2.5});
		}
		bool bPlayed = true;
		for (const std::vector<FStep>& Steps : Games)
		{
			bPlayed = PlaySteps(*Disc, Params, Map, Direction, Steps, Made) && bPlayed;
		}
		UE_LOG(LogRecordFieldMoves, Display, TEXT("%s: %s, %lld ticks so far"), Direction.Name, bPlayed ? TEXT("ok") : TEXT("error"),
			static_cast<long long>(Made->Tick));
		fflush(Made->File);
	}
	return 0;
}
