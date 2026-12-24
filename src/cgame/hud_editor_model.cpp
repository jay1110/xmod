#include "hud_editor_model.h"
#include "ui/keycodes.h"
#include <cstring>
namespace XmodHud {
Placement DetachedPlacement(int component,Rect rect,float screenWidth) {
    Placement p=ScreenPlacement(rect,screenWidth);
    size_t count;const Descriptor *descriptors=Components(count);
    if(component<0||static_cast<size_t>(component)>=count)return p;
    const Descriptor &d=descriptors[component];
    if(!std::strcmp(d.id,"killfeed")||!std::strcmp(d.id,"chat")){
        // These feeds grow upward. New text must not move their left/bottom edge.
        p.self=p.target=Anchor::BottomLeft;p.offset.x=rect.x;p.offset.y=rect.y+rect.h-480.f;
    }else{
        const char *rightAligned[]={"health","xp","ammo","timer","clock","speed","fps","snapshot","ping","spawn_shield","round_stats","pickup_feed"};
        bool right=false;for(const char *id:rightAligned)if(!std::strcmp(d.id,id))right=true;
        if(!right && (d.kind==Kind::Text || d.kind==Kind::Feed || d.kind==Kind::Panel || rect.x+rect.w*.5f<screenWidth*.5f)){
            p.self=p.target=Anchor::TopLeft;p.offset.x=rect.x;p.offset.y=rect.y;
        }
    }
    return p;
}
EditorShortcut ResolveEditorShortcut(int key,int bindingA,int bindingB,bool modal) {
    if(modal)return EditorShortcut::None;
    if(!(key&K_CHAR_FLAG))return key==bindingA||key==bindingB?EditorShortcut::Toggle:EditorShortcut::None;
    int letter=key&~K_CHAR_FLAG;if(letter>='A'&&letter<='Z')letter+='a'-'A';
    if(letter==bindingA||letter==bindingB)return EditorShortcut::None;
    return letter=='f'?EditorShortcut::Preview:EditorShortcut::None;
}
bool SameProperties(const Properties &a,const Properties &b) {
    if(a.compass.radius!=b.compass.radius || a.compass.zoom!=b.compass.zoom ||
       a.compass.ring!=b.compass.ring || a.compass.needle!=b.compass.needle || a.compass.markers!=b.compass.markers)return false;
    if(a.hideWhen!=b.hideWhen||a.style!=b.style||a.circular!=b.circular||a.positioned!=b.positioned || a.visible!=b.visible || a.secondaryTint!=b.secondaryTint || a.tint!=b.tint || a.scale!=b.scale ||
       a.background!=b.background || a.border!=b.border || a.shadow!=b.shadow || a.alignment!=b.alignment ||
       std::memcmp(&a.gauge,&b.gauge,sizeof(a.gauge)) || std::memcmp(&a.stats,&b.stats,sizeof(a.stats)) || a.barExtras!=b.barExtras || a.barFlags!=b.barFlags || a.symbols.size!=b.symbols.size || a.symbols.gap!=b.symbols.gap || a.symbols.reverse!=b.symbols.reverse || a.symbols.vertical!=b.symbols.vertical || a.rows!=b.rows || a.iconSize!=b.iconSize || a.newestFirst!=b.newestFirst || a.plainIcons!=b.plainIcons || a.feedTime!=b.feedTime || a.feedStay!=b.feedStay || a.feedFade!=b.feedFade)return false;
    for(int i=0;i<4;++i)if(a.arc[i]!=b.arc[i] || a.secondaryColor[i]!=b.secondaryColor[i] || a.mainColor[i]!=b.mainColor[i] || a.backgroundColor[i]!=b.backgroundColor[i] || a.borderColor[i]!=b.borderColor[i])return false;
    const Placement &p=a.placement,&q=b.placement;
    return !a.positioned || (p.parent==q.parent && p.self==q.self && p.target==q.target && p.legacyFrame==q.legacyFrame && p.offset.x==q.offset.x && p.offset.y==q.offset.y &&
        p.offset.w==q.offset.w && p.offset.h==q.offset.h && p.widthMode==q.widthMode && p.minWidth==q.minWidth && p.maxWidth==q.maxWidth &&
        p.minHeight==q.minHeight && p.maxHeight==q.maxHeight && p.stacked==q.stacked && p.gap==q.gap);
}
bool SameProfile(const Profile &a,const Profile &b) {
    if(std::strcmp(a.parentName,b.parentName)||a.baseLayout!=b.baseLayout || std::strcmp(a.name,b.name))return false;
    size_t count;Components(count);for(size_t i=0;i<count;++i)if(a.inherit[i]!=b.inherit[i]||!SameProperties(a.items[i],b.items[i]))return false;
    return true;
}
void EditorModel::Begin(const Profile &p){baseline_=history_[0]=p;position_=0;count_=1;}
bool EditorModel::Replace(const Profile &p) {
    if(!ValidateProfile(p))return false;if(SameProfile(Current(),p))return true;
    if(position_==32){std::memmove(history_,history_+1,32*sizeof(Profile));--position_;}
    history_[++position_]=p;count_=position_+1;return true;
}
bool EditorModel::Change(int i,const Properties &p) {
    size_t count;Components(count);if(i<0||static_cast<size_t>(i)>=count||!Editable(i))return false;
    Profile candidate=Current();candidate.items[i]=p;return Replace(candidate);
}
bool EditorModel::Undo(){if(!CanUndo())return false;--position_;return true;}
bool EditorModel::Redo(){if(!CanRedo())return false;++position_;return true;}
bool EditorModel::Dirty()const{return !SameProfile(Current(),baseline_);}
}
