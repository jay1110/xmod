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
static float panelReadableScale(float scale, const fontInfo_t *font) {
    const float capital = font->glyphs['H'].top > 1 ? font->glyphs['H'].top - 1 : font->glyphs['H'].imageHeight;
    const float pixels = capital * font->glyphScale * panelScale() * loadPanelHeight() / 480.f;
    return pixels > 0 && scale * pixels < 8 ? 8.f / pixels : scale;
}
static void TCE_ModernText(float x,float y,float scale,float width,float *color,const char *text,int strong) {
    fontInfo_t *font=strong?&bg_loadscreenfont1:&bg_loadscreenfont2;
    scale = panelReadableScale(scale,font) * panelScale();
    int ink=loadPanelContext().textWidthExt(text,scale,0,font);
    if(ink>(width*panelScale())) scale*=(width*panelScale())/ink;
    loadPanelContext().drawTextExt(panelX(x),panelY(y),scale,scale,color,text,0,0,0,font);
}
static void TCE_ModernParagraph(float x,float y,float scale,float width,float step,int lines,float *color,const char *text) {
    scale = panelReadableScale(scale,&bg_loadscreenfont2);
    char buffer[MAX_STRING_CHARS];
    Q_strncpyz(buffer,text,sizeof(buffer));
    char *line=buffer;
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
        TCE_ModernText(x,y,scale,width,color,line,0);
        if(!saved)break;
        *end=saved; line=end+(*end==' ' || *end=='\n');y+=step;
    }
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

static void TCE_LoadMeter(const char *stage, float progress, const char *detail)
{
    TCE_ModernText(526, 432, .22f, 282, tceModernWhite, stage, 1);
    TCE_ModernBar(526, 440, 286, 4, progress, trap_Milliseconds());
    TCE_ModernText(526, 457, .16f, 286, tceModernMuted, detail, 0);
}
