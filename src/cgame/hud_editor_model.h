#pragma once
#include "hud_runtime.h"
namespace XmodHud {
bool SameProperties(const Properties &a,const Properties &b);
bool SameProfile(const Profile &a,const Profile &b);
enum class EditorShortcut { None, Toggle, Preview };
EditorShortcut ResolveEditorShortcut(int key,int bindingA,int bindingB,bool modal);
Placement DetachedPlacement(int component,Rect rect,float screenWidth);
class EditorModel {
public:
    void Begin(const Profile &profile);
    bool Replace(const Profile &profile);
    bool Change(int index,const Properties &properties);
    bool Undo();bool Redo();bool Dirty() const;
    bool CanUndo() const{return position_>0;}bool CanRedo() const{return position_+1<count_;}
    const Profile &Current() const{return history_[position_];}
    const Profile &Baseline() const{return baseline_;}
    void MarkApplied(){baseline_=Current();}
private:
    Profile baseline_,history_[33];int position_=0,count_=0;
};
}
