#include "RecordBattleMovesCommandlet.h"

#include "Battle/BattleContext.h"
#include "Battle/BattleRuntime.h"
#include "BattleShowRecording.h"
#include "Game/BattleGameProgram.h"
#include "Foundation/LittleEndian.h"
#include "Game/GameLoop.h"
#include "Game/GameState.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "OffscreenRender.h"
#include "RenderStaging.h"
#include "RenderingThread.h"
#include "Rendering/TextureModLibrary.h"
#include "GlobalShader.h"
#include "ShaderCompiler.h"
#include "Tests/GameLoopTestGame.h"

DEFINE_LOG_CATEGORY_STATIC(LogRecordBattleMoves, Log, All);

namespace
{
	/** The pad's button for a move's letter: the US release's Weak, Strong and Fierce attacks. */
	Weltall::FPadState MoveButton(TCHAR Letter)
	{
		const Weltall::EPadButton Button = Letter == TEXT('W') ? Weltall::EPadButton::Triangle
			: Letter == TEXT('S') ? Weltall::EPadButton::Square : Weltall::EPadButton::Cross;
		return Weltall::FPadState{Weltall::FPadState::Bit(Button)};
	}

	/** The command menu's attack mode (on foot), where the buttons strike and the cancel button ends the combo. */
	bool IsAttackMode(uint8 MenuState)
	{
		return MenuState == 5 || MenuState == 100;
	}

	/** The button that ends a combo: the US release's Circle (the game's logical Cancel). */
	Weltall::FPadState EndButton()
	{
		return Weltall::FPadState{Weltall::FPadState::Bit(Weltall::EPadButton::Circle)};
	}

	/** The battle's rules while it runs (written to by the tool alone: the enemies' HP kept up). */
	Weltall::FBattleContext* BattleContext(FGameLoopTestGame& Game)
	{
		Weltall::FGameLoop* Loop = Game.Screen->Loop();
		const Weltall::FBattleGameProgram* Battle = Loop != nullptr ? Loop->Battle() : nullptr;
		return Battle != nullptr ? const_cast<Weltall::FBattleContext*>(&Battle->Runtime().Context()) : nullptr;
	}

	/** Whether a party member's command menu waits for a press. */
	bool WaitsForCommand(const Weltall::FBattleContext& Context, uint8 Slot)
	{
		const Weltall::FBattlePartyInput& Party = Context.Party;
		return Party.Depth > 0 && Party.Actor == Slot && Party.MenuState >= 1 && Party.MenuState <= 10 && Party.ButtonCount == 0;
	}

	/** The screen's frame as it stands, at Size (640 by 448 by default), written as a PNG. */
	void SaveShot(FGameLoopScreen& Screen, const FString& Path, const FIntPoint Size = FIntPoint(640, 448))
	{
		TArray<FColor> Pixels = RenderScreenFrameOffscreen(*Screen.CaptureFrame(), Size);
		FlushRenderingCommands();
		if (Pixels.Num() != Size.X * Size.Y)
		{
			return;
		}
		for (FColor& Pixel : Pixels)
		{
			Pixel.A = 255;
		}
		IImageWrapperModule& Wrappers = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		const TSharedPtr<IImageWrapper> Png = Wrappers.CreateImageWrapper(EImageFormat::PNG);
		Png->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Size.X, Size.Y, ERGBFormat::BGRA, 8);
		FFileHelper::SaveArrayToFile(Png->GetCompressed(), *Path);
	}

	/** One move played and recorded; its line of moves.tsv. */
	FString PlayMove(const Weltall::FIso9660& Disc, const FString& Params, int32 Map, const FString& Move, const FString& Out)
	{
		FRenderStaging Staging;
		if (!FRenderStaging::Parse(Params, Staging))
		{
			return TEXT("staging\terror");
		}
		FGameLoopTestGame Game;
		if (Game.Start(Disc, static_cast<uint16>(Map), [](Weltall::FGameSession&) {}))
		{
			return TEXT("start\terror");
		}
		Staging.Begin(*Game.Screen);
		if (FParse::Param(*Params, TEXT("AllDeathblows")) && Staging.Party.Num() == 3)
		{
			// Every Deathblow learned: the character's Deathblows' word in the learned skills (0x16C0, 0x20 a character).
			if (Weltall::FGameState* State = Game.Screen->GameState())
			{
				Weltall::LittleEndian::WriteU16(State->Block(), 0x16C0 + static_cast<std::size_t>(Staging.Party[0]) * 0x20, 0xFFFF);
			}
		}
		enum class EStep { Waiting, Pressing, Playing, Done } Step = EStep::Waiting;
		double Elapsed = 0.0;
		double StepAt = 0.0;
		int32 Pressed = 0;
		const bool bShots = FParse::Param(*Params, TEXT("Shots"));
		// -ShotSize=WxH, -ShotEvery=N (display frames between shots, 3 by default) and -ShotsWhole (the whole battle, the
		// enemies' turns too, not only the move): footage of a move, taken the same way twice for a comparison.
		FIntPoint ShotSize(640, 448);
		FString SizeText, WidthText, HeightText;
		if (FParse::Value(*Params, TEXT("ShotSize="), SizeText) && SizeText.Split(TEXT("x"), &WidthText, &HeightText))
		{
			ShotSize = FIntPoint(FCString::Atoi(*WidthText), FCString::Atoi(*HeightText));
		}
		int32 ShotEvery = 3;
		FParse::Value(*Params, TEXT("ShotEvery="), ShotEvery);
		ShotEvery = FMath::Max(1, ShotEvery);
		const bool bShotsWhole = FParse::Param(*Params, TEXT("ShotsWhole"));
		int64 ShotNumber = 0;
		FString Attacks;
		FString Played;
		uint8 LastAttack = 0;
		const FString Recording = FPaths::Combine(Out, Move + TEXT(".tsv"));
		for (int32 Frame = 0; Frame < 60 * 90 && Step != EStep::Done; ++Frame)
		{
			Staging.Advance(*Game.Screen, Elapsed);
			Weltall::FPadState Held{};
			if (Weltall::FBattleContext* Context = BattleContext(Game))
			{
				for (int32 Slot = Weltall::FBattleContext::PartySlotCount; Slot < static_cast<int32>(Context->Combatants.size()); ++Slot)
				{
					Weltall::FBattleCombatant& Enemy = Context->Combatants[Slot];
					if (Enemy.MaxHp > 0 && Enemy.Hp > 0)
					{
						Enemy.Hp = Enemy.MaxHp;
					}
				}
				const Weltall::FBattlePartyInput& Party = Context->Party;
				// The attacks the move plays, in turn: the party turn's current attack each time it changes.
				if ((Step == EStep::Pressing || Step == EStep::Playing) && Party.Actor == 0 && Context->CurrentAttack != 0
					&& Context->CurrentAttack != LastAttack)
				{
					Played += FString::Printf(TEXT("%s%d"), Played.IsEmpty() ? TEXT("") : TEXT(","), Context->CurrentAttack);
				}
				LastAttack = Context->CurrentAttack;
				switch (Step)
				{
				case EStep::Waiting:
					if (WaitsForCommand(*Context, 0))
					{
						StartBattleShowRecording(Recording);
						Step = EStep::Pressing;
						StepAt = Elapsed + 0.5;
					}
					else if (Party.Depth > 0 && Party.Actor != 0 && FMath::Fmod(Elapsed, 0.5) < 0.1)
					{
						// Another member's turn: its Weak attack, then the combo's end.
						if (Party.MenuState >= 1 && Party.MenuState <= 10)
						{
							Held = MoveButton(TEXT('W'));
						}
						else if (IsAttackMode(Party.MenuState))
						{
							Held = EndButton();
						}
					}
					break;
				case EStep::Pressing:
					if (Elapsed >= StepAt)
					{
						if (Pressed == 0 && !IsAttackMode(Party.MenuState))
						{
							// The command ring: a first press opens the attack mode, where the buttons strike.
							if (Elapsed < StepAt + 0.1)
							{
								Held = MoveButton(TEXT('W'));
							}
							else if (Elapsed >= StepAt + 0.35)
							{
								StepAt = Elapsed + 0.05;
							}
						}
						else if (Pressed < Move.Len())
						{
							// Held a tenth of a second, the attack read a quarter of a second after it is let go.
							if (Elapsed < StepAt + 0.1)
							{
								Held = MoveButton(Move[Pressed]);
							}
							else if (Elapsed >= StepAt + 0.35)
							{
								Attacks += FString::Printf(TEXT("%s%c:%d:%d:%d"), Attacks.IsEmpty() ? TEXT("") : TEXT(","), Move[Pressed],
									Context->CurrentAttack, Party.Deathblow, Party.ApLeft);
								++Pressed;
								StepAt = Elapsed + 0.05;
							}
						}
						else
						{
							Step = EStep::Playing;
							StepAt = Elapsed + 1.0;
						}
					}
					break;
				case EStep::Playing:
					// AP left over: the combo is ended as the player ends it.
					if (Party.Depth > 0 && Party.Actor == 0 && IsAttackMode(Party.MenuState) && FMath::Fmod(Elapsed, 0.5) < 0.1)
					{
						Held = EndButton();
					}
					// The turn is over once another's begins or the menu has gone a second.
					if (Elapsed >= StepAt && (Party.Depth == 0 || Party.Actor != 0 || WaitsForCommand(*Context, 0)))
					{
						StopBattleShowRecording();
						Step = EStep::Done;
					}
					break;
				default:
					break;
				}
			}
			if (FParse::Param(*Params, TEXT("Trace")) && Frame % 30 == 0)
			{
				const Weltall::FBattleContext* Seen = BattleContext(Game);
				UE_LOG(LogRecordBattleMoves, Display, TEXT("%.1f s: battle %d depth %d actor %d menu %d buttons %d ap %d step %d"), Elapsed, Seen != nullptr,
					Seen ? Seen->Party.Depth : -1, Seen ? Seen->Party.Actor : -1, Seen ? Seen->Party.MenuState : -1,
					Seen ? Seen->Party.ButtonCount : -1, Seen ? Seen->Party.ApLeft : -1, static_cast<int32>(Step));
			}
			Game.Frame(Held);
			// -Shots: the screen as the game draws it, every third display frame while the move records, named by the
			// recording's frame number (what the recording is checked against).
			if (bShots && (bShotsWhole || Step == EStep::Pressing || Step == EStep::Playing) && Frame % ShotEvery == 0)
			{
				const int64 Number = bShotsWhole ? ShotNumber++ : BattleShowRecordedFrames();
				SaveShot(*Game.Screen, FPaths::Combine(Out, Move + TEXT("-shots"), FString::Printf(TEXT("%05lld.png"), Number)), ShotSize);
			}
			Elapsed += FGameLoopTestGame::FrameSeconds;
		}
		StopBattleShowRecording();
		return FString::Printf(TEXT("%s\t%s\t%s\t%s"), *Move, Step == EStep::Done ? TEXT("ok") : TEXT("timeout"), *Played, *Attacks);
	}
}

URecordBattleMovesCommandlet::URecordBattleMovesCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 URecordBattleMovesCommandlet::Main(const FString& Params)
{
	FString Out;
	FString Moves;
	int32 Map = 15;
	FParse::Value(*Params, TEXT("Out="), Out);
	FParse::Value(*Params, TEXT("Moves="), Moves);
	FParse::Value(*Params, TEXT("Map="), Map);
	if (Out.IsEmpty() || Moves.IsEmpty())
	{
		UE_LOG(LogRecordBattleMoves, Error, TEXT("Usage: -run=RecordBattleMoves -Moves=W;WS;... -Out=Folder [-Map=15 -Battle=1 -State=Strong -PartyAp=N -Party=c,a,b]"));
		return 1;
	}
	Out = FPaths::ConvertRelativePathToFull(Out);
	IFileManager::Get().MakeDirectory(*Out, true);
	Weltall::FGameLibrary Library;
	const Weltall::FIso9660* Disc = FindTestDisc(Library);
	if (Disc == nullptr)
	{
		UE_LOG(LogRecordBattleMoves, Error, TEXT("Disc 1 is not in the Games folder"));
		return 1;
	}
	// -Textures=Folder: replacement textures from a folder laid out as the game's Assets/textures (whole-frame pictures).
	FString TexturesFolder;
	if (FParse::Value(*Params, TEXT("Textures="), TexturesFolder))
	{
		FTextureModLibrary::Configure(FPaths::ConvertRelativePathToFull(TexturesFolder), true, false);
	}
	if (FParse::Param(*Params, TEXT("Shots")))
	{
		// A commandlet starts without the global shaders the screens draw with.
		CompileGlobalShaderMap(false);
		if (GShaderCompilingManager != nullptr)
		{
			GShaderCompilingManager->FinishAllCompilation();
		}
	}
	TArray<FString> List;
	Moves.ParseIntoArray(List, TEXT(";"));
	FString Summary = TEXT("move\tresult\tattacks played (8 and up: Deathblows)\tpresses (button:attack:deathblow:AP left)\n");
	for (const FString& Move : List)
	{
		const FString Line = PlayMove(*Disc, Params, Map, Move, Out);
		UE_LOG(LogRecordBattleMoves, Display, TEXT("%s"), *Line);
		Summary += Line + TEXT("\n");
		FFileHelper::SaveStringToFile(Summary, *FPaths::Combine(Out, TEXT("moves.tsv")));
	}
	return 0;
}
