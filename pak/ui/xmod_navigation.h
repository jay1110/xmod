#ifndef NAV_TITLE_X
#define NAV_TITLE_X 18
#endif

#define WINDOW_FUI( WINDOW_TEXT, GRADIENT_START_OFFSET ) \
	itemDef { \
		name		"window" \
		group		GROUP_NAME \
		rect		0 0 WINDOW_WIDTH WINDOW_HEIGHT \
		style		WINDOW_STYLE_FILLED \
		backcolor	.025 .035 .05 .985 \
		border		WINDOW_BORDER_FULL \
		bordercolor	0 0 0 0 \
		visible		1 \
		decoration \
	} \
 \
	itemDef { \
		name		"titlebar" \
		group		GROUP_NAME \
		rect		2 2 GRADIENT_START_OFFSET 24 \
		style		WINDOW_STYLE_FILLED \
		backcolor	.94 .75 .27 .9 \
		visible		0 \
		decoration \
	} \
\
	itemDef { \
		name		"titlebargradient" \
		group		GROUP_NAME \
		style 		WINDOW_STYLE_FILLED \
		rect 		18 34.5 $evalint(WINDOW_WIDTH-36) 1.5 \
		visible 	1 \
		decoration \
		backcolor	.94 .75 .27 .75 \
	} \
 \
	itemDef { \
		name		"windowtitle" \
		group		GROUP_NAME \
		rect		NAV_TITLE_X 6 $evalint(WINDOW_WIDTH-NAV_TITLE_X-18) 27 \
		text		WINDOW_TEXT \
		textfont	UI_FONT_ARIBLK_27 \
		textscale	.39 \
		textalignx	0 \
		textaligny	21 \
		forecolor	.96 .97 .98 1 \
		border		WINDOW_BORDER_FULL \
		bordercolor	0 0 0 0 \
		visible		1 \
		decoration \
		textstyle	ITEM_TEXTSTYLE_NORMAL \
	}

#define BUTTON( BUTTON_X, BUTTON_Y, BUTTON_W, BUTTON_H, BUTTON_TEXT, BUTTON_TEXT_SCALE, BUTTON_TEXT_ALIGN_Y, BUTTON_ACTION ) \
	itemDef { \
		name		"bttn"##BUTTON_TEXT \
		group		GROUP_NAME \
		rect		$evalfloat(BUTTON_X) $evalfloat(BUTTON_Y) $evalfloat(BUTTON_W) $evalfloat(BUTTON_H) \
		type		ITEM_TYPE_BUTTON \
		text		BUTTON_TEXT \
		textfont	UI_FONT_ARIBLK_27 \
		textscale	BUTTON_TEXT_SCALE \
		textalign	ITEM_ALIGN_CENTER \
		textalignx	$evalfloat(0.5*(BUTTON_W)) \
		textaligny	BUTTON_TEXT_ALIGN_Y \
		style		WINDOW_STYLE_FILLED \
		backcolor	.10 .14 .19 .96 \
		forecolor	.84 .88 .92 1 \
		border		WINDOW_BORDER_FULL \
		bordercolor	.23 .29 .35 .75 \
		visible		1 \
 \
		mouseEnter { \
			setitemcolor "bttn"##BUTTON_TEXT forecolor 1 1 1 1 ; \
			setitemcolor "bttn"##BUTTON_TEXT backcolor .19 .26 .33 1	; \
			setitemcolor "bttn"##BUTTON_TEXT bordercolor .94 .75 .27 1	; \
		} \
 \
		mouseExit { \
			setitemcolor "bttn"##BUTTON_TEXT forecolor .84 .88 .92 1 ; \
			setitemcolor "bttn"##BUTTON_TEXT backcolor .10 .14 .19 .96	; \
			setitemcolor "bttn"##BUTTON_TEXT bordercolor .23 .29 .35 .75	; \
		} \
 \
		action { \
			setitemcolor "bttn"##BUTTON_TEXT forecolor 1 1 1 1 ; \
			setitemcolor "bttn"##BUTTON_TEXT backcolor .19 .26 .33 1 ; \
			setitemcolor "bttn"##BUTTON_TEXT bordercolor .94 .75 .27 1 ; \
			play "sound/menu/select.wav" ; \
			BUTTON_ACTION \
		} \
	}

#define BUTTONEXT( BUTTONEXT_X, BUTTONEXT_Y, BUTTONEXT_W, BUTTONEXT_H, BUTTONEXT_TEXT, BUTTONEXT_TEXT_SCALE, BUTTONEXT_TEXT_ALIGN_Y, BUTTONEXT_ACTION, BUTTONEXT_EXT ) \
	itemDef { \
		name		"bttnext"##BUTTONEXT_TEXT \
		group		GROUP_NAME \
		rect		$evalfloat(BUTTONEXT_X) $evalfloat(BUTTONEXT_Y) $evalfloat(BUTTONEXT_W) $evalfloat(BUTTONEXT_H) \
		type		ITEM_TYPE_BUTTON \
		text		BUTTONEXT_TEXT \
		textfont	UI_FONT_ARIBLK_27 \
		textscale	BUTTONEXT_TEXT_SCALE \
		textalign	ITEM_ALIGN_CENTER \
		textalignx	$evalfloat(0.5*(BUTTONEXT_W)) \
		textaligny	BUTTONEXT_TEXT_ALIGN_Y \
		style		WINDOW_STYLE_FILLED \
		backcolor	.10 .14 .19 .96 \
		forecolor	.84 .88 .92 1 \
		border		WINDOW_BORDER_FULL \
		bordercolor	.23 .29 .35 .75 \
		visible		1 \
 \
		mouseEnter { \
			setitemcolor "bttnext"##BUTTONEXT_TEXT forecolor 1 1 1 1 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT backcolor .19 .26 .33 1 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT bordercolor .94 .75 .27 1 ; \
		} \
 \
		mouseExit { \
			setitemcolor "bttnext"##BUTTONEXT_TEXT forecolor .84 .88 .92 1 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT backcolor .10 .14 .19 .96 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT bordercolor .23 .29 .35 .75 ; \
		} \
 \
		action { \
			setitemcolor "bttnext"##BUTTONEXT_TEXT forecolor 1 1 1 1 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT backcolor .19 .26 .33 1 ; \
			setitemcolor "bttnext"##BUTTONEXT_TEXT bordercolor .94 .75 .27 1 ; \
			play "sound/menu/select.wav" ; \
			BUTTONEXT_ACTION \
		} \
		BUTTONEXT_EXT \
	}
#define WINDOW WINDOW_FUI
