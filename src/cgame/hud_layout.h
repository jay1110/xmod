// Xmod HUD layout foundation. Independent of engine and renderer types.
#pragma once
#include <stddef.h>
namespace XmodHud {
static const int MaxComponents = 96;
enum class Anchor { TopLeft, Top, TopRight, Right, BottomRight, Bottom, BottomLeft, Left, Center };
enum class Layer { World, Hud, Overlay };
enum class Kind { Text, Bar, Icon, Feed, Panel };
enum class WidthMode { Fixed, Content };
struct Rect { float x, y, w, h; };
// User scale is applied after resolving the original 480-high profile.
// Never write display-space measurements into a saved profile.
struct HudScale {
    float size, font;
    static HudScale ForDisplay(int height, int mode, int percent, int fontPercent);
    Rect Project(Rect rect, float width) const;
    Rect Unproject(Rect rect, float width) const;
};
struct Viewport {
    float width, scaleX, scaleY;
    static Viewport FromPixels(int width, int height);
    Rect ToPixels(Rect rect) const;
    Rect FromPixels(Rect rect) const;
    bool ContainsPixel(Rect rect, float x, float y) const;
};
struct Descriptor { const char *id, *source, *cvar; Kind kind; Layer layer; };
const Descriptor *Components(size_t &count);
int FindComponent(const char *id);
struct Placement {
    int parent; // -1 = screen; references are registry indexes, never raw pointers.
    Anchor self, target;
    Rect offset;
    WidthMode widthMode;
    float minWidth, minHeight, maxWidth, maxHeight;
    bool stacked;
    float gap;
    // Legacy uses 4:3 horizontal offsets. AutoAdjust fits the painted background
    // inside the stored rectangle without shrinking the editor selection.
    bool legacyFrame;
    // Width of the canvas when edited, in 480-high HUD units. Zero keeps
    // original Xmod/Legacy coordinates for unmodified or imported frames.
    float referenceWidth;
    bool NormalizedX() const { return referenceWidth>0 || legacyFrame; }
    bool HasFrame() const { return legacyFrame || widthMode==WidthMode::Fixed; }
};
// Use a stable size for the projection pivot while preserving the live anchor.
Rect ContentReference(Rect content, Anchor anchor, float width, float height);
Placement ScreenPlacement(Rect rect, float screenWidth);
void AnchorPlacement(Placement &p, Rect rect, Rect parent, float screenWidth,
                     bool automatic, bool parentVisible=true);
class Layout {
public:
    Layout();
    void Reset(float screenWidth);
    // Reject invalid transactions before replacing the current valid layout.
    bool Configure(const Placement *placements, size_t count);
    bool Measure(int index, float width, float height, bool visible);
    bool Detach(int index, Rect absolute);
    bool Resolve(int index, Rect &rect);
    bool Visible(int index) const;
    unsigned Computations() const { return computations_; }
private:
    bool Valid(const Placement *placements, size_t count) const;
    bool Compute(int index, unsigned depth);
    void Invalidate();
    Placement placements_[MaxComponents];
    Rect resolved_[MaxComponents];
    float widths_[MaxComponents], heights_[MaxComponents], screenWidth_;
    bool visible_[MaxComponents], computed_[MaxComponents];
    size_t count_;
    unsigned computations_;
};
// Runtime adapters record only rectangles actually painted this frame. No cvars,
// networking or persistence; later editor stages can consume the same geometry.
void BeginFrame(int pixelWidth, int pixelHeight);
Rect RecordDraw(const char *id, Rect actual);
bool DrawnRect(const char *id, Rect &actual);
bool HitTestDrawn(const char *id, float pixelX, float pixelY);
void CG_HudLayoutReport();
}
