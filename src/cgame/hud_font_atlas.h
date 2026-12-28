// ET 2.60b HUD bitmaps. Included after CG_LoadHudBitmap in cg_main.cpp.
#pragma once

// Keep the original advances, baselines, shadow offsets and glyphScale.
// Only the pixel density inside each glyph's UV rectangle changes.
static int CG_HudAtlasTier(int height, float scale) {
    const float pixels = height * scale;
    return pixels >= 1440.f ? 3 : pixels >= 810.f ? 2 : 1;
}

static void CG_ApplyHudFontAtlas(bool modern, float effectiveScale) {
    auto &media = cgs.media;
    const int tier = CG_HudAtlasTier(cgs.glconfig.vidHeight, effectiveScale);
    // The normal fonts have just been registered. A missing HD page leaves
    // that face intact. Avoid extra renderer font slots on the stock client.
    if (tier > 1) {
        const char *condensed = tier == 3 ? "fonts/tce2_ui/hud_c3" : "fonts/tce2_ui/hud_c2";
        const char *body = tier == 3 ? "fonts/tce2_ui/hud_s3" : "fonts/tce2_ui/hud_s2";
        if (CG_LoadHudBitmap(condensed, 27, media.roundStatsFont) && modern)
            media.limboFont1 = media.roundStatsFont;
        if (CG_LoadHudBitmap(body, 30, media.popupFont) && modern)
            media.limboFont2 = media.popupFont;
        if (modern) CG_LoadHudBitmap(condensed, 16, media.limboFont1_lo);
    }
    // Also restore 1x when a live scale change goes below the HD threshold.
    if (media.roundStatsFont.glyphs['A'].xSkip > 0) media.scoreboardFont = media.roundStatsFont;
}
