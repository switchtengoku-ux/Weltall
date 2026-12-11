#pragma once

#include "Foundation/Types.h"

#include <functional>

namespace Weltall
{
	class FVram;
	struct FFieldFrame;

	/**
	 * A tool's look at each field frame as its characters' frames are named (a recording of which frame each character
	 * shows, where, with its parts). None by default: the game never sets one.
	 */
	using FFieldShowWatcher = std::function<void(const FFieldFrame&, const FVram&)>;

	/** Sets the watcher (an empty one stops watching). */
	WELTALLCORE_API void WatchFieldFrames(FFieldShowWatcher Watcher);

	/** Hands the frame to the watcher, when there is one (FFieldPresenter::NameFrames). */
	void ShowFieldFrameToWatcher(const FFieldFrame& Frame, const FVram& Vram);
}
