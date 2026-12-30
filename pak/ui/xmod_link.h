// Both themes use the same confirmation and the same destination.
#include "ui/menudef.h"
#define GROUP_NAME "grpXmodLink"
#include "ui/menumacros.h"

menuDef {
    name LINK_MENU
    visible 0
    fullscreen 0
    rect 0 0 640 480
    popup
    onESC { close LINK_MENU ; uiScript settingsReturn }

    itemDef {
        name "background"
        rect 0 0 640 480
        style WINDOW_STYLE_FILLED
        backcolor .015 .025 .035 .65
        visible 1
        decoration
    }

    SUBWINDOWBLACK( 144, 187, 352, 106, LINK_TITLE )
    LABEL( 156, 214, 328, 16, LINK_PROMPT, .23, ITEM_ALIGN_LEFT, 0, 11 )
    LABEL( 156, 234, 328, 16, LINK_DESTINATION, .24, ITEM_ALIGN_LEFT, 0, 11 )

#ifdef LINK_CONNECT
    BUTTON( 156, 263, 160, 20, "CONNECT", .27, 14, close LINK_MENU ; exec LINK_CONNECT )
#else
    BUTTON( 156, 263, 160, 20, "OPEN", .27, 14, close LINK_MENU ; uiScript settingsReturn ; setcvar ui_finalURL LINK_DESTINATION ; uiScript validate_openURL )
#endif
    BUTTON( 324, 263, 160, 20, "CANCEL", .27, 14, close LINK_MENU ; uiScript settingsReturn )
}
