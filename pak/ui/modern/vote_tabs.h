// VOTE_PAGE names the page to close. VOTE_INDEX is the active category.
#define VOTE_TITLE( ROLE_TITLE, ROLE ) \
    itemDef { name "roleTitle" group GROUP_NAME rect 8 2 170 22 text ROLE_TITLE \
        textfont UI_FONT_ARIBLK_27 textscale .39 textaligny 18 forecolor .94 .96 .98 1 \
        cvarTest "authLevel" showCVar { ROLE } visible 1 decoration }

#define TAB_LABEL( TITLE ) text TITLE textfont UI_FONT_ARIBLK_16 textscale .24 \
    textalign ITEM_ALIGN_CENTER textalignx 42 textaligny 14

#define CURRENT_VOTE_TAB( X, TITLE ) \
    itemDef { name "currentTab" group GROUP_NAME rect X 2 84 21 TAB_LABEL( TITLE ) \
        style WINDOW_STYLE_FILLED backcolor .19 .17 .115 1 forecolor 1 .83 .42 1 visible 1 decoration } \
    itemDef { name "currentEdge" group GROUP_NAME rect X 22 84 2 \
        style WINDOW_STYLE_FILLED backcolor .94 .75 .27 1 visible 1 decoration }

#define DISABLED_VOTE_TAB( X, TITLE ) \
    itemDef { name "disabledTab" group GROUP_NAME rect X 2 84 21 TAB_LABEL( TITLE ) \
        style WINDOW_STYLE_FILLED backcolor .05 .065 .08 1 forecolor .48 .51 .55 1 visible 1 decoration }

#define VOTE_TAB( X, TITLE, TARGET, RULES ) \
    itemDef { name TARGET group GROUP_NAME rect X 2 84 21 type ITEM_TYPE_BUTTON TAB_LABEL( TITLE ) \
        style WINDOW_STYLE_FILLED backcolor .075 .105 .14 1 forecolor .81 .86 .90 1 visible 1 RULES \
        mouseEnter { setitemcolor TARGET backcolor .16 .21 .26 1 ; } \
        mouseExit { setitemcolor TARGET backcolor .075 .105 .14 1 ; } \
        action { play "sound/menu/select.wav" ; close VOTE_PAGE ; open TARGET ; } }

#define PUBLIC_VOTE cvarTest "authLevel" showCVar { RL_NONE }
#define ADMIN_VOTE cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }

WINDOW( "", 50 )
VOTE_TITLE( "VOTE", RL_NONE )
VOTE_TITLE( "REFEREE", RL_REFEREE )
VOTE_TITLE( "RCON", RL_RCON )

#if VOTE_INDEX == 0
    CURRENT_VOTE_TAB( 212, "MISC" )
#else
    VOTE_TAB( 212, "MISC", ingame_vote_misc, PUBLIC_VOTE )
    VOTE_TAB( 212, "MISC", ingame_vote_misc_refrcon, ADMIN_VOTE )
#endif
#if VOTE_INDEX == 1
    CURRENT_VOTE_TAB( 300, "MAPS" )
#else
    DISABLED_VOTE_TAB( 300, "MAPS" )
    VOTE_TAB( 300, "MAPS", ingame_vote_map, PUBLIC_VOTE voteFlag CV_SVF_MAP )
    VOTE_TAB( 300, "MAPS", ingame_vote_map, ADMIN_VOTE )
#endif
#if VOTE_INDEX == 2
    CURRENT_VOTE_TAB( 388, "PLAYERS" )
#else
    DISABLED_VOTE_TAB( 388, "PLAYERS" )
    VOTE_TAB( 388, "PLAYERS", ingame_vote_players, PUBLIC_VOTE voteFlag $evalint(CV_SVF_KICK + CV_SVF_REFEREE + CV_SVF_MUTING) )
    VOTE_TAB( 388, "PLAYERS", ingame_vote_players, ADMIN_VOTE )
#endif
