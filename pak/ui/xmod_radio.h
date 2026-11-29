#include "ui/menudef.h"

#define QM_MENU_START( ID, TITLE, ROWS ) \
	menuDef { name ID visible 0 fullscreen 0 rect 12 116 216 300 \
		onOpen { setCvar cl_bypassMouseInput "1" } \
		onClose { setCvar cl_bypassMouseInput "0" } onEsc { closeAll } \
		itemDef { name "radioPanel" rect 0 0 216 $evalint(32+16*(ROWS)) \
			style WINDOW_STYLE_FILLED backcolor .025 .035 .05 .94 visible 1 decoration } \
		itemDef { name "radioTitle" rect 8 3 200 20 text TITLE textfont UI_FONT_ARIBLK_27 \
			textscale .28 textaligny 16 forecolor .94 .96 .98 1 visible 1 decoration } \
		itemDef { name "radioRule" rect 8 24 200 1 style WINDOW_STYLE_FILLED \
			backcolor .94 .75 .27 .9 visible 1 decoration }

#define QM_MENU_ITEM( LABEL, ACTION, KEY, ROW ) \
	itemDef { name "radio"##LABEL rect 10 $evalint(28+16*(ROW)) 196 16 \
		text LABEL textfont UI_FONT_COURBD_21 textscale .23 textaligny 12 \
		forecolor .90 .93 .96 1 visible 1 decoration } \
	execKey KEY { ACTION }
#define QM_MENU_END }
