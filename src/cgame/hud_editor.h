#pragma once
#include "hud_runtime.h"
namespace XmodHud {
bool EditorShows(int index);bool EditorActive();bool EditorSamples();bool IsSamplePass();
bool CompactSample(const char *id);
void EditorBeginFrame();
bool EditorConsolePaused();
Rect EditorCanvas();
void EditorImportVisibility();
void EditorToggle();
void EditorClose(bool restore);
void EditorInterrupted();
void EditorDraw();void EditorDrawBackground();
void EditorKey(int key,bool down);
void EditorMouse(int x,int y);
void EditorMouseDelta(int dx,int dy);
void EditorCommand();
void LegacyComponentCommand();
}
