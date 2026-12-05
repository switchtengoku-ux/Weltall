#pragma once

#include "CoreMinimal.h"

/**
 * -RecordBattle=path.tsv: every battle frame's sprites written as the frame displays them, a line each: the frame's
 * number, the drawer's place in the frame and its blend key (the same object from frame to frame), the frame's picture
 * names (key, shape, loose: those of the studio's frame_keys.tsv) and the quad a picture of the whole frame is drawn on
 * (its four corners in view space, whole-frame margin included; quad 0 when the frame cannot be drawn whole), its
 * order-table entry and its place in the world.
 * What a performer's body, the weapon its sub-object holds and its effects draw together, frame by frame.
 */
bool StartBattleShowRecording(const FString& Path);
/** The frames recorded so far (the next frame's number); -1 when nothing records. */
int64 BattleShowRecordedFrames();
void StopBattleShowRecording();
