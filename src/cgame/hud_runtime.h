#pragma once
#include "hud_layout.h"
namespace XmodHud {
struct StatsStyle {
    char order[6], labels[5][13]; // Empty order keeps the original Xmod box.
    int columns, size, padding, spacing, minimum, font;
};
void DrawStatsGrid(float right, float top, const int *values);
struct GaugeStyle {
    int mode, segments, gap, warning, number, icon, gradient;
};
bool SupportsGauge(int index);
struct SymbolStyle {
    int size, gap;
    bool vertical, reverse;
};
struct CompassStyle {
    int radius, zoom; // Percent of compass radius and map zoom.
    bool ring, needle, markers;
};
struct Properties {
    CompassStyle compass;
    SymbolStyle symbols;
    GaugeStyle gauge;
    StatsStyle stats;
    Placement placement;
    bool positioned, visible, tint, secondaryTint;
    float scale, mainColor[4], secondaryColor[4], backgroundColor[4], borderColor[4];
    int hideWhen; // 1 playing, 2 following, 4 free spectator, 8 down or in limbo
    int style; // Legacy component-specific flags, -1 keeps Xmod defaults.
    int background, border, shadow, alignment, barFlags, barExtras;
    bool circular;
    float arc[4]; // density, start angle, end angle, thickness
    float feedTime, feedStay, feedFade;
    int rows, iconSize; // Zero selects the client defaults.
    bool newestFirst, plainIcons;
};
constexpr int MaxPopupRows=20;
inline int PopupRows(int rows,int clientRows) {
    if(clientRows<=0)return 0;
    const int limit=rows>0?rows:clientRows;
    return limit>MaxPopupRows?MaxPopupRows:limit;
}
float PopupFrameHeight(const Properties &p,int rows);
struct Profile {
    int version, baseLayout;
    char name[48], parentName[40];
    bool inherit[MaxComponents];
    // Unchanged fields in otherwise customized components. Older snapshots
    // have no masks and keep their original all-or-nothing behavior.
    unsigned inheritFields[MaxComponents][3];
    Properties items[MaxComponents];
};
Properties DefaultProperties();
Profile DefaultProfile(int layout);
bool ValidateProfile(const Profile &profile);
bool Editable(int index);
const char *Exclusion(int index);
Profile &ActiveProfile();
void SetActiveProfile(const Profile &profile);
void InitializeRuntime();
void SyncVisibility(bool refresh=false);
void SnapshotVisibility();
void RestoreVisibility();
void RuntimeBeginFrame(int width,int height);
const char *LegacyName(int index);
bool InitialRect(int index,Rect &rect);
bool RealBaseRect(int index,Rect &rect);
bool LiveComponent(int index);
bool ResolveSceneRect(int index,Rect &rect,float minimum);
bool BaseRect(int index,Rect &rect);
bool DisplayRect(int index,Rect &rect);
bool ProfileRect(int index,Rect &rect);
bool ResolvedRect(int index,Rect &rect);
Rect ToProfileRect(int index,Rect display,int parent);
HudScale DisplayScale();
float TextFactor();
Viewport CurrentViewport();
void ObserveColor(const float *color);
bool CaptureQuad(float x,float y,float w,float h,float s,float t,float s2,float t2,int shader,
                 int type=0,float angle=0,const float *gradient=nullptr,int gradientType=0);
class ComponentScope {
public:
    explicit ComponentScope(const char *id);
    ~ComponentScope();
private: int previous_;
    ComponentScope(const ComponentScope &) = delete;
    ComponentScope &operator=(const ComponentScope &) = delete;
};
Rect MeasureComponent(const char *id,Rect rect);
void SetCaptureHint(const char *id,Rect rect);
// Draw in frame-local coordinates so changing text never rescales the frame.
bool BeginComponentFrame(const char *id,Rect &base);
int ActiveComponent();
void ObserveBar(float fraction);
void ObserveBar(float fraction, Rect rect, const float *start, const float *end,
                const float *background, int flags);
int CustomBarFlags(int original);
int DefaultBarFlags(const char *id,int original);
bool TimedFeed(const char *id);
int StyleDefault(const char *id);
int Options(const char *id,int fallback=0);
float CustomFeedTime(const char *id,int field,float original);
}
