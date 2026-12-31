// Shared canvas for the seven settings pages. Each page supplies OPTIONS_PAGE,
// OPTIONS_INDEX and its own OPT_SECTION/field list. Reuse native ET controls.
#ifdef XMOD_MODERN_UI
#define OP_FRAME .045 .074 .108 .97
#define OP_LINE .21 .27 .33 1
#define OP_ROW .102 .147 .19 .94
#define OP_FOCUS .19 .29 .36 1
#define OP_ACCENT 1 .79 .35 1
#define OP_TEXT .95 .96 .98 1
#define OP_DIM .70 .78 .84 1
#define OP_FONT UI_FONT_ARIBLK_27
#define OP_TITLE .435
#define OP_TAB .285
#define OP_SUB .245
#define OP_BODY .244
#define OP_SMALL .222
#define OP_NEXT "CLASSIC VIEW"
#define OP_STYLE 0
#else
#define OP_FRAME .061 .072 .059 .97
#define OP_LINE .4 .44 .38 1
#define OP_ROW .17 .185 .16 .94
#define OP_FOCUS .325 .345 .292 1
#define OP_ACCENT 1 .85 .43 1
#define OP_TEXT .94 .94 .9 1
#define OP_DIM .79 .81 .74 1
#define OP_FONT UI_FONT_COURBD_30
#define OP_TITLE .337
#define OP_TAB .229
#define OP_SUB .196
#define OP_BODY .218
#define OP_SMALL .19
#define OP_NEXT "MODERN VIEW"
#define OP_STYLE 1
#endif

#define OP_CENTER(W) textalign ITEM_ALIGN_CENTER textalignx $evalfloat((W)*.5)
#define OP_NO_ACTION ;
#define OP_SOUND play "sound/menu/select.wav" ;
#define OP_ACTIVE(I) visible 1 cvarTest "ui_xmodSection" showCvar { I }
#define OP_BUTTON(X,Y,W,H,T,V,S,B,C,A) \
    itemDef { rect X Y W H type ITEM_TYPE_BUTTON text T textfont OP_FONT textscale S OP_CENTER(W) textaligny V \
        visible 1 style WINDOW_STYLE_FILLED backcolor B forecolor C \
        onFocus { setcolor backcolor OP_FOCUS ; setcolor forecolor 1 1 1 1 } \
        leaveFocus { setcolor backcolor B ; setcolor forecolor C } \
        action { OP_SOUND A } }
#define OP_TAB_BTN(X,T,D) OP_BUTTON(X,43,76,26,T,18,OP_TAB,OP_ROW,OP_TEXT,close OPTIONS_PAGE ; open D)
#define OP_SELECTED(X,T) \
    itemDef { rect X 43 76 26 text T textfont OP_FONT textscale OP_TAB OP_CENTER(76) textaligny 18 \
        visible 1 decoration style WINDOW_STYLE_FILLED backcolor OP_ACCENT forecolor .045 .07 .095 1 }
#define OPT_SECTION(I,L,N) \
    itemDef { rect 13 $evalfloat(82+25*(I)) 128 23 visible 1 type ITEM_TYPE_BUTTON text L textfont OP_FONT textscale OP_SUB \
        textalignx 7 textaligny 16 forecolor OP_TEXT style WINDOW_STYLE_FILLED backcolor 0 0 0 0 \
        onFocus { setcolor backcolor OP_ROW } leaveFocus { setcolor backcolor 0 0 0 0 } \
        action { OP_SOUND setcvar ui_xmodSection I } } \
    itemDef { rect 13 $evalfloat(82+25*(I)) 128 23 OP_ACTIVE(I) decoration style WINDOW_STYLE_FILLED backcolor OP_FOCUS \
        text L textfont OP_FONT textscale OP_SUB textalignx 7 textaligny 16 forecolor OP_ACCENT } \
    itemDef { rect 163 99 0 0 OP_ACTIVE(I) decoration text L textfont OP_FONT textscale OP_TAB forecolor OP_ACCENT } \
    itemDef { rect 594 98 0 0 OP_ACTIVE(I) decoration text N textfont UI_FONT_COURBD_21 textscale OP_SMALL textalign ITEM_ALIGN_RIGHT forecolor OP_DIM }

// The right edge of the label anchors the value and slider hit test in ui_shared.
#define OP_FIELD(I,R,L,T,H) \
    name "optionField" rect 162 $evalfloat(106+22*(R)) 433 20 type T OP_ACTIVE(I) \
    style WINDOW_STYLE_FILLED backcolor OP_ROW forecolor OP_TEXT \
    text L textfont UI_FONT_COURBD_21 textscale OP_BODY textalign ITEM_ALIGN_RIGHT \
    textalignx 289 textaligny 14 tooltip H
#define OPT_BIND(I,R,L,C,H) \
    itemDef { OP_FIELD(I,R,L,ITEM_TYPE_BIND,H) cvar C }
#define OPT_BOOL(I,R,L,C,A,H) \
    itemDef { OP_FIELD(I,R,L,ITEM_TYPE_YESNO,H) cvar C action { play "sound/menu/filter.wav" ; A } }
#define OPT_SLIDER(I,R,L,C,H) \
    itemDef { OP_FIELD(I,R,L,ITEM_TYPE_SLIDER,H) cvarFloat C }
#define OPT_CHOICE(I,R,L,C,V,A,H) \
    itemDef { OP_FIELD(I,R,L,ITEM_TYPE_MULTI,H) cvar C V action { play "sound/menu/filter.wav" ; A } }
#define OPT_RATE(I,R) \
    OPT_CHOICE(I, R, "Rate", "rate", cvarFloatList { "25000 (LAN/Cable/DSL)" 25000 "50000" 50000 "75000" 75000 "90000" 90000 }, OP_NO_ACTION, "Maximum bytes per second received from the server")

itemDef { rect 0 0 608 416 style WINDOW_STYLE_FILLED backcolor OP_FRAME border WINDOW_BORDER_FULL bordercolor OP_LINE visible 1 decoration }
itemDef { rect 13 30 0 0 text "OPTIONS" textfont OP_FONT textscale OP_TITLE forecolor OP_TEXT visible 1 decoration }
#ifdef FUI
#define OP_SOURCE "/   Main menu"
#else
#define OP_SOURCE "/   Match menu"
#endif
itemDef { rect 111 27 0 0 text OP_SOURCE textfont UI_FONT_COURBD_21 textscale OP_SMALL forecolor OP_DIM visible 1 decoration }
OP_BUTTON(456,10,109,23,OP_NEXT,16,OP_SUB,0 0 0 0,OP_ACCENT,setcvar cg_uiStyle OP_STYLE)
OP_BUTTON(572,10,23,23,"X",16,OP_SUB,OP_ROW,OP_TEXT,close OPTIONS_PAGE ; open options_back)
#if OPTIONS_INDEX == 0
OP_SELECTED(13,"GAME")
#else
OP_TAB_BTN(13,"GAME",options_customise_game)
#endif
#if OPTIONS_INDEX == 1
OP_SELECTED(91,"VIEW")
#else
OP_TAB_BTN(91,"VIEW",options_customise_hud)
#endif
#if OPTIONS_INDEX == 2
OP_SELECTED(169,"CONTROLS")
#else
OP_TAB_BTN(169,"CONTROLS",options_controls)
#endif
#if OPTIONS_INDEX == 3
OP_SELECTED(247,"SYSTEM")
#else
OP_TAB_BTN(247,"SYSTEM",options_system)
#endif
itemDef { rect 323 43 40 26 text "XMOD" textfont OP_FONT textscale OP_SMALL OP_CENTER(40) textaligny 18 forecolor OP_DIM visible 1 decoration }
#if OPTIONS_INDEX == 4
OP_SELECTED(363,"DISPLAY")
#else
OP_TAB_BTN(363,"DISPLAY",xmod_display)
#endif
#if OPTIONS_INDEX == 5
OP_SELECTED(441,"SOUND")
#else
OP_TAB_BTN(441,"SOUND",xmod_sound)
#endif
#if OPTIONS_INDEX == 6
OP_SELECTED(519,"MISC")
#else
OP_TAB_BTN(519,"MISC",xmod_misc)
#endif
itemDef { rect 13 69 582 1.5 style WINDOW_STYLE_FILLED backcolor OP_ACCENT visible 1 decoration }
itemDef { rect 151 82 1 280 style WINDOW_STYLE_FILLED backcolor OP_LINE visible 1 decoration }
itemDef { rect 13 372 582 1 style WINDOW_STYLE_FILLED backcolor OP_LINE visible 1 decoration }
#if OPTIONS_INDEX == 2
itemDef { rect 18 326 0 0 text "Esc cancels." textfont UI_FONT_COURBD_21 textscale OP_SMALL forecolor OP_DIM visible 1 decoration }
itemDef { rect 18 341 0 0 text "Del clears a bind." textfont UI_FONT_COURBD_21 textscale OP_SMALL forecolor OP_DIM visible 1 decoration }
OP_BUTTON(15,346,124,20,"DEFAULT CONTROLS",14,OP_SUB,OP_ROW,OP_TEXT,close options_controls ; open options_controls_default)
#endif
OP_BUTTON(11,379,86,25,"XMOD CREDITS",17,OP_SMALL,0 0 0 0,OP_TEXT,close OPTIONS_PAGE ; open credits_xmod)
OP_BUTTON(98,379,58,25,"SUPPORT",17,OP_SMALL,0 0 0 0,OP_TEXT,close OPTIONS_PAGE ; open xmod_website)
OP_BUTTON(157,379,75,25,"DEV-SERVER",17,OP_SMALL,0 0 0 0,OP_TEXT,close OPTIONS_PAGE ; open xmod_devserver)
OP_BUTTON(233,379,62,25,"DISCORD",17,OP_SMALL,0 0 0 0,OP_TEXT,close OPTIONS_PAGE ; open xmod_discord)
#ifndef FUI
OP_BUTTON(298,379,86,25,"HUD EDITOR",17,OP_SMALL,0 0 0 0,OP_ACCENT,uiScript hudEditor)
#endif
OP_BUTTON(488,379,50,25,"BACK",17,OP_SUB,OP_ROW,OP_TEXT,close OPTIONS_PAGE ; open options_back)
OP_BUTTON(541,379,54,25,"APPLY",17,OP_SUB,OP_ACCENT,.045 .07 .095 1,close OPTIONS_PAGE ; conditionalScript vidrestartIsRequired 2 ( "open vid_restart" ) ( "uiScript vidReset ; uiScript systemCvarsApply ; open options_back" ))
