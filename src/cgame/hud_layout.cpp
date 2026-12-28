#include "hud_layout.h"
#include <cstdint>
#include <cstring>
namespace XmodHud {
static bool Finite(float v) {
    // Integer classification also rejects NaN/Inf in GNU fast-math builds.
    static_assert(sizeof(float)==sizeof(std::uint32_t), "HUD coordinates require 32-bit floats");
    std::uint32_t bits; std::memcpy(&bits,&v,sizeof(bits));
    return (bits & 0x7fffffffu) <= 0x47800000u; // abs(v) <= 65536, finite
}
static bool Point(Anchor anchor, float w, float h, float &x, float &y) {
    const int n = static_cast<int>(anchor);
    if (n < 0 || n > 8) return false;
    static const float points[9][2] = {{0,0},{.5f,0},{1,0},{1,.5f},{1,1},{.5f,1},{0,1},{0,.5f},{.5f,.5f}};
    x = points[n][0]*w; y = points[n][1]*h; return true;
}
HudScale HudScale::ForDisplay(int h,int mode,int percent,int fontPercent) {
    float size=1.f;
    if(mode==1){
        // Use the short vertical dimension, independent of ultrawide FOV.
        static const struct {int height, percent;} steps[]={
            {720,100},{768,98},{900,95},{1080,90},{1440,85},{2160,80}
        };
        for(unsigned i=1;i<sizeof(steps)/sizeof(steps[0]);++i){
            const auto &a=steps[i-1], &b=steps[i];
            if(h<=a.height)break;
            const float t=h>=b.height?1.f:float(h-a.height)/(b.height-a.height);
            size=(a.percent+(b.percent-a.percent)*t)/100.f;
        }
    }else if(mode==2)size=(percent<60?60:percent>140?140:percent)/100.f;
    return {size,(fontPercent<75?75:fontPercent>125?125:fontPercent)/100.f};
}

// Keep edge clusters attached to their corner and centre widgets centred.
// Blend between regions continuously so a drag across an anchor boundary
// never jumps. The piecewise linear map is monotonic for scales 0.6 .. 1.4.
static float ProjectCentre(float x,float extent,float s,bool inverse,bool vertical=false) {
    const bool far=x>extent*.5f;
    const float d=far?extent-x:x;
    // The top third includes two rows of meters below the compass.
    // Keep their centres in the same linear region as the parent of the
    // statistics box. Otherwise the second row slides into that box.
    // Keep (b-a) > .5*(1-1/1.4) for a strictly increasing inverse.
    const float a=extent*(vertical?.32f:.24f), b=extent*(vertical?.48f:.42f);
    const float u=a*s, v=b*s+extent*.5f*(1.f-s);
    float pos;
    if(inverse)
        pos=d<=u?d/s:d>=v?(d-extent*.5f*(1.f-s))/s:a+(d-u)*(b-a)/(v-u);
    else
        pos=d<=a?d*s:d>=b?d*s+extent*.5f*(1.f-s):u+(d-a)*(v-u)/(b-a);
    return far?extent-pos:pos;
}
Rect ContentReference(Rect r,Anchor anchor,float width,float height) {
    float dx,dy;
    if(!Point(anchor,r.w-width,r.h-height,dx,dy))return r;
    return {r.x+dx,r.y+dy,width,height};
}
Rect HudScale::Project(Rect r,float width) const {
    if(size==1.f)return r;
    const float x=ProjectCentre(r.x+r.w*.5f,width,size,false);
    const float y=ProjectCentre(r.y+r.h*.5f,480.f,size,false,true);
    return {x-r.w*size*.5f,y-r.h*size*.5f,r.w*size,r.h*size};
}
Rect HudScale::Unproject(Rect r,float width) const {
    if(size==1.f)return r;
    const float x=ProjectCentre(r.x+r.w*.5f,width,size,true);
    const float y=ProjectCentre(r.y+r.h*.5f,480.f,size,true,true);
    return {x-r.w/size*.5f,y-r.h/size*.5f,r.w/size,r.h/size};
}
Viewport Viewport::FromPixels(int w, int h) {
    if (w <= 0 || h <= 0) return {640.f, 1.f, 1.f};
    const float wide = 480.f * static_cast<float>(w) / h;
    const float width = wide > 640.f ? wide : 640.f;
    return {width, w/width, h/480.f};
}
Rect Viewport::ToPixels(Rect r) const { return {r.x*scaleX,r.y*scaleY,r.w*scaleX,r.h*scaleY}; }
Rect Viewport::FromPixels(Rect r) const { return {r.x/scaleX,r.y/scaleY,r.w/scaleX,r.h/scaleY}; }
bool Viewport::ContainsPixel(Rect r, float x, float y) const {
    r = ToPixels(r); return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < r.x+r.w && y < r.y+r.h;
}
Placement ScreenPlacement(Rect r, float width) {
    // Top-right anchoring preserves measured width: growing content expands left.
    return {-1, Anchor::TopRight, Anchor::TopRight, {r.x+r.w-width,r.y,r.w,r.h},
            WidthMode::Content, 1.f,1.f,4096.f,480.f,false,2.f,false,0.f};
}
// Match Legacy's nearest pair of points. Compare squared distances and
// retain the first pair on ties, including exact corner and centre matches.
void AnchorPlacement(Placement &p, Rect rect, Rect parent, float width,
                     bool automatic, bool parentVisible) {
    if (width<640.f) return;
    float best=-1.f;
    for(int s=0;s<9;++s) {
        if(!automatic && s!=int(p.self)) continue;
        float sx,sy; Point(Anchor(s),rect.w,rect.h,sx,sy);
        for(int t=0;t<9;++t) {
            if(!automatic && t!=int(p.target)) continue;
            float tx,ty; Point(Anchor(t),parent.w,parent.h,tx,ty);
            const float dx=rect.x+sx-parent.x-tx, dy=rect.y+sy-parent.y-ty;
            const float distance=dx*dx+dy*dy;
            if(best>=0 && distance>=best) continue;
            best=distance;
            p.self=Anchor(s); p.target=Anchor(t);
            p.offset.x=dx*(640.f/width);
            p.offset.y=p.stacked?rect.y-parent.y-(parentVisible?parent.h+p.gap:0.f):dy;
        }
    }
    p.referenceWidth=width;
}
Layout::Layout() { Reset(640.f); }
void Layout::Reset(float width) {
    screenWidth_ = Finite(width) && width >= 640.f ? width : 640.f;
    count_ = 0; computations_ = 0;
    std::memset(visible_,0,sizeof(visible_)); std::memset(computed_,0,sizeof(computed_));
    std::memset(widths_,0,sizeof(widths_)); std::memset(heights_,0,sizeof(heights_));
}
bool Layout::Valid(const Placement *p, size_t count) const {
    if (!p || !count || count > MaxComponents) return false;
    for (size_t i=0;i<count;++i) {
        const Placement &v=p[i]; float x,y;
        if (v.parent < -1 || v.parent >= static_cast<int>(count) || v.parent == static_cast<int>(i) ||
            !Point(v.self,0,0,x,y) || !Point(v.target,0,0,x,y) ||
            (v.widthMode != WidthMode::Fixed && v.widthMode != WidthMode::Content) ||
            !Finite(v.referenceWidth) || (v.referenceWidth!=0 && v.referenceWidth<640.f) ||
            !Finite(v.offset.x) || !Finite(v.offset.y) || !Finite(v.offset.w) || !Finite(v.offset.h) ||
            !Finite(v.minWidth) || !Finite(v.minHeight) || !Finite(v.maxWidth) || !Finite(v.maxHeight) ||
            !Finite(v.gap) || v.gap < 0 || v.gap > 480 || v.minWidth < 1 || v.minHeight < 1 ||
            v.maxWidth < v.minWidth || v.maxWidth > 4096 || v.maxHeight < v.minHeight || v.maxHeight > 480 ||
            v.offset.w < v.minWidth || v.offset.w > v.maxWidth || v.offset.h < v.minHeight || v.offset.h > v.maxHeight ||
            (v.stacked && v.parent < 0)) return false;
        int parent=v.parent; size_t depth=0;
        while (parent >= 0) {
            if (parent >= static_cast<int>(count) || parent == static_cast<int>(i) || ++depth > 16) return false;
            parent=p[parent].parent;
        }
        // A user profile cannot promote a world indicator above the HUD.
        size_t descriptorCount=0; const Descriptor *d=Components(descriptorCount);
        if (i<descriptorCount && v.parent>=0 && static_cast<size_t>(v.parent)<descriptorCount &&
            d[i].layer != d[v.parent].layer) return false;
    }
    return true;
}
bool Layout::Configure(const Placement *p, size_t count) {
    if (!Valid(p,count)) return false;
    for (size_t i=0;i<count;++i) {
        if (i>=count_ || widths_[i]<p[i].minWidth || widths_[i]>p[i].maxWidth ||
            heights_[i]<p[i].minHeight || heights_[i]>p[i].maxHeight) {
            widths_[i]=heights_[i]=0; visible_[i]=false;
        }
    }
    std::memcpy(placements_,p,count*sizeof(Placement)); count_=count; Invalidate(); return true;
}
void Layout::Invalidate() { std::memset(computed_,0,sizeof(computed_)); }
bool Layout::Measure(int i,float w,float h,bool visible) {
    if (i<0 || static_cast<size_t>(i)>=count_ || !Finite(w) || !Finite(h) || w<0 || h<0 ||
        (visible && (w<placements_[i].minWidth || w>placements_[i].maxWidth ||
                     h<placements_[i].minHeight || h>placements_[i].maxHeight))) return false;
    if (widths_[i]!=w || heights_[i]!=h || visible_[i]!=visible) {
        widths_[i]=w; heights_[i]=h; visible_[i]=visible; Invalidate();
    }
    return true;
}
bool Layout::Detach(int i,Rect absolute) {
    if (i<0 || static_cast<size_t>(i)>=count_) return false;
    Placement candidate[MaxComponents]; std::memcpy(candidate,placements_,count_*sizeof(Placement));
    const Placement &old=candidate[i]; Placement v=ScreenPlacement(absolute,screenWidth_);
    v.minWidth=old.minWidth; v.minHeight=old.minHeight; v.maxWidth=old.maxWidth; v.maxHeight=old.maxHeight;
    v.widthMode=old.widthMode; v.legacyFrame=old.legacyFrame;
    AnchorPlacement(v,absolute,{0,0,screenWidth_,480},screenWidth_,true);
    candidate[i]=v;
    const bool wasVisible=visible_[i];
    if (!Configure(candidate,count_)) return false;
    return Measure(i,absolute.w,absolute.h,wasVisible);
}
bool Layout::Compute(int i,unsigned depth) {
    if (i<0 || static_cast<size_t>(i)>=count_ || depth>16) return false;
    if (computed_[i]) return true;
    const Placement &p=placements_[i]; Rect parent={0,0,screenWidth_,480};
    if (p.parent>=0) {
        if (!Compute(p.parent,depth+1)) return false;
        parent=resolved_[p.parent];
    }
    float w=!p.HasFrame() && widths_[i]>0 ? widths_[i] : p.offset.w;
    float h=!p.HasFrame() && heights_[i]>0 ? heights_[i] : p.offset.h;
    // Preserve horizontal separation when a custom canvas gets narrower.
    // Vertical rows retain their height. Square widgets (e.g. compass) stay square.
    if(p.HasFrame() && p.referenceWidth>screenWidth_) {
        const float ratio=screenWidth_/p.referenceWidth;
        const float fitted=w*ratio;
        const bool square=w==h;
        w=fitted<p.minWidth?p.minWidth:fitted;
        if(square)h=w<p.minHeight?p.minHeight:w;
    }
    float sx,sy,tx,ty; Point(p.self,w,h,sx,sy); Point(p.target,parent.w,parent.h,tx,ty);
    resolved_[i]={parent.x+tx-sx+p.offset.x*(p.NormalizedX()?screenWidth_/640.f:1.f),parent.y+ty-sy+p.offset.y,w,h};
    if (p.stacked) {
        // Invisible rows collapse without leaving a gap. A parent's resolved y
        // still represents the insertion point for the next visible row.
        resolved_[i].y=parent.y+(visible_[p.parent]?parent.h+p.gap:0.f)+p.offset.y;
    }
    computed_[i]=true; ++computations_; return true;
}
bool Layout::Resolve(int i,Rect &r) { if (!Compute(i,0)) return false; r=resolved_[i]; return true; }
bool Layout::Visible(int i) const { return i>=0 && static_cast<size_t>(i)<count_ && visible_[i]; }
static Rect frameRects[MaxComponents];
static bool frameDrawn[MaxComponents];
static Viewport frameViewport = {640.f, 1.f, 1.f};
void BeginFrame(int width,int height) {
    frameViewport=Viewport::FromPixels(width,height);
    std::memset(frameDrawn,0,sizeof(frameDrawn));
}
Rect RecordDraw(const char *id,Rect r) {
    int i=FindComponent(id);
    if (i>=0 && Finite(r.x) && Finite(r.y) && Finite(r.w) && Finite(r.h) && r.w>0 && r.h>0) {
        frameRects[i]=r; frameDrawn[i]=true;
    }
    else if (i>=0) frameDrawn[i]=false;
    return r; // H1 preserves all legacy defaults exactly; profiles follow in H3.
}
bool DrawnRect(const char *id,Rect &r) {
    int i=FindComponent(id); if (i<0 || !frameDrawn[i]) return false; r=frameRects[i]; return true;
}
bool HitTestDrawn(const char *id,float x,float y) {
    Rect r; return DrawnRect(id,r) && frameViewport.ContainsPixel(r,x,y);
}

}
