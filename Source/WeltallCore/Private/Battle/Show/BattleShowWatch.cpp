#include "Battle/Show/BattleShowWatch.h"

namespace Weltall
{
	namespace
	{
		FBattleShowWatcher BattleShowWatcher;
	}

	void WatchBattleShowFrames(FBattleShowWatcher Watcher)
	{
		BattleShowWatcher = std::move(Watcher);
	}

	void ShowBattleFrameToWatcher(const FBattleShowFrame& Frame)
	{
		if (BattleShowWatcher)
		{
			BattleShowWatcher(Frame);
		}
	}
}
