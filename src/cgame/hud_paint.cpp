#include "hud_paint.h"

namespace XmodHud {
static PaintRole currentRole = PaintRole::Other;
PaintRole CurrentPaintRole() { return currentRole; }
PaintScope::PaintScope(PaintRole role) : previous_(currentRole) { currentRole = role; }
PaintScope::~PaintScope() { currentRole = previous_; }
}
