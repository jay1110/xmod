// UI and CGame each own a separate loading screen and renderer font handles.
static void registerLoadPanelFonts(bool modern) {
    static int lastStyle = -1;
    if (bg_loadscreeninited && lastStyle == int(modern)) return;
    // Original ET has ten font slots shared by both VMs and both styles.
    // Reuse the menu faces so repeated style switches fit in that cache.
    trap_R_RegisterFont(modern ? "tce2_ui/Barlow-SemiBold" : "ariblk", modern ? 30 : 27, &bg_loadscreenfont1);
    trap_R_RegisterFont(modern ? "tce2_ui/Barlow-Regular" : "courbd", modern ? 21 : 30, &bg_loadscreenfont2);
    lastStyle = int(modern);
}

// TCE2 uses an 852x480 design canvas. Map it onto Xmod's virtual viewport.
static float panelScale() { return Com_Clamp(0, 1, loadPanelWidth() / 852.f); }
static float panelX(float x) { return x * panelScale() + (loadPanelWidth() - 852 * panelScale()) * .5f; }
static float panelVerticalInset;
static float panelY(float y) { return (y + panelVerticalInset) * panelScale() + 240 * (1 - panelScale()); }
static vec4_t tceModernAmber={.96f,.73f,.27f,1}, tceModernWhite={.93f,.96f,.98f,1}, tceModernMuted={.55f,.64f,.72f,1};
static void TCE_ModernPanel(float x,float y,float w,float h,float alpha) {
    vec4_t fill={.035f,.055f,.075f,alpha};
    loadPanelContext().fillRect(panelX(x),panelY(y),w*panelScale(),h*panelScale(),fill);
    const vec4_t edge={.16f,.22f,.28f,alpha};
    loadPanelContext().fillRect(panelX(x),panelY(y),w*panelScale(),panelScale(),edge);
}
static void TCE_ModernImage(const char *name,float x,float y,float w,float h) {
    loadPanelContext().drawHandlePic(panelX(x),panelY(y),w*panelScale(),h*panelScale(),trap_R_RegisterShaderNoMip(name));
}
// Match TCE2's eight physical pixel minimum for capital letters on a small window.
static float panelReadableScale(float scale, const fontInfo_t *font, float minimumPixels = 8.f) {
    const float capital = font->glyphs['H'].top > 1 ? font->glyphs['H'].top - 1 : font->glyphs['H'].imageHeight;
    const float pixels = capital * font->glyphScale * panelScale() * loadPanelHeight() / 480.f;
    return pixels > 0 && scale * pixels < minimumPixels ? minimumPixels / pixels : scale;
}
static float panelTextScale(float scale, float width, const char *text, int strong) {
    fontInfo_t *font = strong ? &bg_loadscreenfont1 : &bg_loadscreenfont2;
    scale = panelReadableScale(scale, font) * panelScale();
    const int ink = loadPanelContext().textWidthExt(text, scale, 0, font);
    if (ink > width*panelScale() && ink > 0) scale *= width*panelScale()/ink;
    return scale;
}
struct panelTextBox_t { float ascent, descent; };
static panelTextBox_t panelTextBox(const char *text, float scale, float width, int strong) {
    const fontInfo_t *font = strong ? &bg_loadscreenfont1 : &bg_loadscreenfont2;
    const float factor = panelTextScale(scale, width, text, strong)*font->glyphScale/panelScale();
    panelTextBox_t box = {0, 0};
    for (const char *c=text; *c;) {
        if (Q_IsColorString(c)) { c+=2; continue; }
        const glyphInfo_t &glyph = font->glyphs[(unsigned char)*c++];
        box.ascent = max(box.ascent, glyph.top*factor);
        box.descent = max(box.descent, (glyph.imageHeight-glyph.top)*factor);
    }
    return box;
}
// On narrow windows the centered design leaves unused space below the cards.
static float panelLowerExtraHeight() {
    const float scale = panelScale();
    return scale > 0.f ? 240.f*(1.f-scale)/scale : 0.f;
}
static void TCE_ModernText(float x,float y,float scale,float width,float *color,const char *text,int strong) {
    fontInfo_t *font=strong?&bg_loadscreenfont1:&bg_loadscreenfont2;
    scale = panelTextScale(scale, width, text, strong);
    loadPanelContext().drawTextExt(panelX(x),panelY(y),scale,scale,color,text,0,0,0,font);
}
static float TCE_ModernParagraph(float x,float y,float scale,float width,float step,int lines,float *color,const char *text,float bottom = 0.f) {
    scale = panelReadableScale(scale,&bg_loadscreenfont2);
    const panelTextBox_t paragraphBox=panelTextBox(text, scale, 1000000.f, 0);
    step=max(step, paragraphBox.ascent+paragraphBox.descent+2.f);
    char buffer[MAX_STRING_CHARS];
    Q_strncpyz(buffer,text,sizeof(buffer));
    char *line=buffer;
    float drawnBottom=y;
    while(*line && lines-->0) {
        char *end=line,*space=NULL;
        while(*end && *end!='\n') {
            if(*end==' ') space=end;
            if(loadPanelContext().textWidthExt(line,scale*panelScale(),(int)(end-line+1),&bg_loadscreenfont2)>(width*panelScale()) && end>line) {
                if(space && space>line)end=space;
                break;
            }
            ++end;
        }
        char saved=*end; *end=0;
        const panelTextBox_t box = panelTextBox(line, scale, width, 0);
        if (bottom > 0.f && y+box.descent > bottom) break;
        TCE_ModernText(x,y,scale,width,color,line,0);
        drawnBottom=y+box.descent;
        if(!saved)break;
        *end=saved; line=end+(*end==' ' || *end=='\n');
        y+=step;
    }
    return drawnBottom;
}
static float TCE_ModernProgress(int used,int total) {
    return total>0?Com_Clamp(0,1,(float)used/total):-1;
}
static void TCE_ModernBar(float x,float y,float w,float h,float progress,int ms) {
    TCE_ModernPanel(x,y,w,h,1);
    float left=progress<0?(w*.8f)*(ms%2000)/2000.f:0;
    loadPanelContext().fillRect(panelX(x+left),panelY(y),w*(progress<0?.2f:progress)*panelScale(),h*panelScale(),tceModernAmber);
}

static const float theaterX = 364.f;
static const float theaterY = 78.f;
static const float theaterSize = 208.f;

static void TCE_LoadHeader(const char *brand, const char *title)
{
    const float width = loadPanelWidth();
    loadPanelContext().drawHandlePic(0, 0, width, 480, trap_R_RegisterShaderNoMip("gfx/xmod_ui/background"));
    const vec4_t shade = { .035f, .055f, .075f, .52f };
    loadPanelContext().fillRect(0, 0, width, 480, shade);
    TCE_ModernText(26, 29, .22f, 800, tceModernAmber, brand, 1);
    TCE_ModernText(24, 61, .46f, 800, tceModernWhite, title, 1);
}

static void TCE_LoadMaps(qhandle_t levelshot)
{
    TCE_ModernPanel(24, 74, 326, 216, .96f);
    if (!levelshot) levelshot = trap_R_RegisterShaderNoMip("levelshots/unknownmap");
    loadPanelContext().drawHandlePic(panelX(28), panelY(78), 318 * panelScale(), 208 * panelScale(), levelshot);
    TCE_ModernPanel(360, 74, 468, 216, .96f);
    TCE_ModernImage("gfx/loading/camp_map", theaterX, theaterY, theaterSize, theaterSize);
}

struct panelLoadMeterLayout_t { float stage, bar, detail, top; };
static panelLoadMeterLayout_t panelLoadMeterLayout(const char *stage, const char *detail, float offset) {
    const panelTextBox_t stageBox=panelTextBox(stage, .22f, 282, 1);
    const panelTextBox_t detailBox=panelTextBox(detail, .16f, 286, 0);
    panelLoadMeterLayout_t layout;
    layout.detail=min(457+offset, 467+offset-detailBox.descent-2);
    layout.bar=min(440+offset, layout.detail-detailBox.ascent-7);
    layout.stage=min(432+offset, layout.bar-stageBox.descent-3);
    layout.top=layout.stage-stageBox.ascent;
    return layout;
}
static void TCE_LoadMeter(const char *stage, float progress, const char *detail, float offset = 0.f)
{
    const panelLoadMeterLayout_t layout=panelLoadMeterLayout(stage, detail, offset);
    TCE_ModernText(526, layout.stage, .22f, 282, tceModernWhite, stage, 1);
    TCE_ModernBar(526, layout.bar, 286, 4, progress, trap_Milliseconds());
    TCE_ModernText(526, layout.detail, .16f, 286, tceModernMuted, detail, 0);
}
