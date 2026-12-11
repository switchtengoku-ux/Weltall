#pragma once

#include "Foundation/Types.h"

#include <functional>

namespace Weltall
{
	struct FBattleShowFrame;

	/**
	 * A tool's look at each battle frame as it is displayed, its sprites named (a recording of what the frame draws
	 * together: a body, the weapon its sub-object holds, the effects). None by default: the game never sets one.
	 */
	using FBattleShowWatcher = std::function<void(const FBattleShowFrame&)>;

	/** Sets the watcher (an empty one stops watching). */
	WELTALLCORE_API void WatchBattleShowFrames(FBattleShowWatcher Watcher);

	/** Hands the frame to the watcher, when there is one (FBattleShow::DisplayFrame). */
	void ShowBattleFrameToWatcher(const FBattleShowFrame& Frame);
}
