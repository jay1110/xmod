// Shared by Xmod Display in Classic and Modern. Selecting a size enables it immediately.
MULTI( LEFT_X+2, 202, (SUBWINDOW_WIDTH)-4, 10, "^7HUD Scaling:", .2, 8, "cg_hudScaleMode",
    cvarFloatList { "Original" 0 "Automatic" 1 "Custom" 2 },
    "Choose the original size, adapt to screen resolution or use a custom size." )
MULTIACTION( LEFT_X+2, 214, (SUBWINDOW_WIDTH)-4, 10, "^7Custom HUD Size:", .2, 8, "cg_hudScale",
    cvarFloatList { "60%" 60 "65%" 65 "70%" 70 "75%" 75 "80%" 80 "85%" 85 "90%" 90 "95%" 95
                    "100%" 100 "105%" 105 "110%" 110 "115%" 115 "120%" 120 "125%" 125 "130%" 130 "135%" 135 "140%" 140 },
    setcvar cg_hudScaleMode 2, "Adjust the entire HUD and switch to Custom scaling." )
MULTI( LEFT_X+2, 226, (SUBWINDOW_WIDTH)-4, 10, "^7HUD Text Size:", .2, 8, "cg_hudFontScale",
    cvarFloatList { "75%" 75 "80%" 80 "85%" 85 "90%" 90 "95%" 95 "100%" 100
                    "105%" 105 "110%" 110 "115%" 115 "120%" 120 "125%" 125 },
    "Adjust text size relative to the HUD." )
