#include "Field/FieldShowWatch.h"

namespace Weltall
{
	namespace
	{
		FFieldShowWatcher FieldShowWatcher;
	}

	void WatchFieldFrames(FFieldShowWatcher Watcher)
	{
		FieldShowWatcher = std::move(Watcher);
	}

	void ShowFieldFrameToWatcher(const FFieldFrame& Frame, const FVram& Vram)
	{
		if (FieldShowWatcher)
		{
			FieldShowWatcher(Frame, Vram);
		}
	}
}
