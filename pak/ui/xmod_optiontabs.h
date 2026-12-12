// Include inside a settings menu after defining OPTIONS_PAGE and OPTIONS_INDEX.

#define SETTINGS_TAB( X, W, TITLE, TARGET ) \
    itemDef { name TARGET group GROUP_NAME rect X 2 W 21 type ITEM_TYPE_BUTTON \
        text TITLE textfont UI_FONT_ARIBLK_16 textscale .235 \
        textalign ITEM_ALIGN_CENTER textalignx $evalfloat((W)*.5) textaligny 14 \
        style WINDOW_STYLE_FILLED backcolor .075 .105 .14 1 forecolor .81 .86 .90 1 visible 1 \
        mouseEnter { setitemcolor TARGET backcolor .16 .21 .26 1 ; } \
        mouseExit { setitemcolor TARGET backcolor .075 .105 .14 1 ; } \
        action { play "sound/menu/select.wav" ; close OPTIONS_PAGE ; open TARGET ; } }
#define SETTINGS_CURRENT( X, W, TITLE ) \
    itemDef { name "activeTab" group GROUP_NAME rect X 2 W 21 \
        text TITLE textfont UI_FONT_ARIBLK_16 textscale .235 \
        textalign ITEM_ALIGN_CENTER textalignx $evalfloat((W)*.5) textaligny 14 \
        style WINDOW_STYLE_FILLED backcolor .19 .17 .115 1 forecolor 1 .83 .42 1 visible 1 decoration } \
    itemDef { name "activeTabEdge" group GROUP_NAME rect X 22 W 2 \
        style WINDOW_STYLE_FILLED backcolor .94 .75 .27 1 visible 1 decoration }

itemDef { name "settingsDivider" group GROUP_NAME rect 352 7 1 12
    style WINDOW_STYLE_FILLED backcolor .36 .39 .40 .8 visible 1 decoration }
itemDef { name "xmodSettingsGroup" group GROUP_NAME rect 357 2 46 21
    text "XMOD" textfont UI_FONT_ARIBLK_16 textscale .17 textalign ITEM_ALIGN_CENTER textalignx 23 textaligny 14
    forecolor .58 .62 .65 1 visible 1 decoration }

#if OPTIONS_INDEX == 0
    SETTINGS_CURRENT( 86, 57, "GAME" )
#else
    SETTINGS_TAB( 86, 57, "GAME", options_customise_game )
#endif

#if OPTIONS_INDEX == 1
    SETTINGS_CURRENT( 145, 55, "VIEW" )
#else
    SETTINGS_TAB( 145, 55, "VIEW", options_customise_hud )
#endif

#if OPTIONS_INDEX == 2
    SETTINGS_CURRENT( 202, 76, "CONTROLS" )
#else
    SETTINGS_TAB( 202, 76, "CONTROLS", options_controls )
#endif

#if OPTIONS_INDEX == 3
    SETTINGS_CURRENT( 280, 65, "SYSTEM" )
#else
    SETTINGS_TAB( 280, 65, "SYSTEM", options_system )
#endif

#if OPTIONS_INDEX == 4
    SETTINGS_CURRENT( 407, 73, "DISPLAY" )
#else
    SETTINGS_TAB( 407, 73, "DISPLAY", xmod_display )
#endif

#if OPTIONS_INDEX == 5
    SETTINGS_CURRENT( 482, 65, "SOUND" )
#else
    SETTINGS_TAB( 482, 65, "SOUND", xmod_sound )
#endif

#if OPTIONS_INDEX == 6
    SETTINGS_CURRENT( 549, 67, "MISC" )
#else
    SETTINGS_TAB( 549, 67, "MISC", xmod_misc )
#endif
