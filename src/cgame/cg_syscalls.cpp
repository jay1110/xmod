// cg_syscalls.c -- this file is only included when building a dll
// cg_syscalls.asm is included instead when building a qvm

#include "hud_runtime.h"
#include "hud_editor.h"
#include "hud_render_budget.h"
#include <algorithm>
#include "hud_paint.h"
#include <bgame/impl.h>
#include <bgame/automatic_commands.h>
#include <cgame/client_command_transport.h>
#include <cgame/jxac/jxac_antitamper.h>
#include <cmath>
#include <cstring>
#include <vector>

namespace { void FlushBeforeRendererCall(); }

extern "C" LF_PUBLIC void
dllEntry( Engine::Ptr ptr ) {
	Engine::ptr = ptr;
}

/*int PASSFLOAT( float x ) {
	float	floatTemp;
	floatTemp = x;
	return *(int *)&floatTemp;
}*/


#define PASSFLOAT( x ) (*(int*)&x)

void trap_PumpEventLoop( void ) {
	if( !cgs.initing ) {
		return;
	}
	Engine::ptr( CG_PUMPEVENTLOOP );
}


void	trap_Print( const char *fmt ) {
    console.print( fmt );
	Engine::ptr( CG_PRINT, fmt );
}

void	trap_Error( const char *fmt ) {
	Engine::ptr( CG_ERROR, fmt );
}

int		trap_Milliseconds( void ) {
	return Engine::ptr( CG_MILLISECONDS ); 
}

void	trap_Cvar_Register( vmCvar_t *vmCvar, const char *varName, const char *defaultValue, int flags ) {
	// Bits 14-16 are internal to Xmod and have different meanings in ET Legacy.
	Engine::ptr( CG_CVAR_REGISTER, vmCvar, varName, defaultValue, flags & ~(CVAR_XMODINFO | CVAR_DELAYED | CVAR_XMODCB_INIT) );
}

void	trap_Cvar_Update( vmCvar_t *vmCvar ) {
	Engine::ptr( CG_CVAR_UPDATE, vmCvar );
}

void	trap_Cvar_Set( const char *var_name, const char *value ) {
	Engine::ptr( CG_CVAR_SET, var_name, value );
}

void trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize ) {
	Engine::ptr( CG_CVAR_VARIABLESTRINGBUFFER, var_name, buffer, bufsize );
}

void trap_Cvar_LatchedVariableStringBuffer( const char *var_name, char *buffer, int bufsize ) {
	Engine::ptr( CG_CVAR_LATCHEDVARIABLESTRINGBUFFER, var_name, buffer, bufsize );
}

int	trap_Argc( void ) {
	return Engine::ptr( CG_ARGC );
}

void	trap_Argv( int n, char *buffer, int bufferLength ) {
	Engine::ptr( CG_ARGV, n, buffer, bufferLength );
}

void	trap_Args( char *buffer, int bufferLength ) {
	Engine::ptr( CG_ARGS, buffer, bufferLength );
}

int		trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode ) {
	return Engine::ptr( CG_FS_FOPENFILE, qpath, f, mode );
}

void	trap_FS_Read( void *buffer, int len, fileHandle_t f ) {
	Engine::ptr( CG_FS_READ, buffer, len, f );
}

void	trap_FS_Write( const void *buffer, int len, fileHandle_t f ) {
	Engine::ptr( CG_FS_WRITE, buffer, len, f );
}

void	trap_FS_FCloseFile( fileHandle_t f ) {
	Engine::ptr( CG_FS_FCLOSEFILE, f );
}

int trap_FS_GetFileList(  const char *path, const char *extension, char *listbuf, int bufsize ) {
	return Engine::ptr( CG_FS_GETFILELIST, path, extension, listbuf, bufsize );
}

int trap_FS_Delete( const char *filename ) {
	return Engine::ptr( CG_FS_DELETEFILE, filename);
}

void	trap_SendConsoleCommand( const char *text ) {
	Engine::ptr( CG_SENDCONSOLECOMMAND, text );
}

void	trap_AddCommand( const char *cmdName ) {
	Engine::ptr( CG_ADDCOMMAND, cmdName );
}

static XmodAutomaticCommands automaticCommands;
static bool automaticQueueWarning = false;
void CG_ResetAutomaticCommands() {
    automaticCommands.reset(static_cast<unsigned>(trap_Milliseconds()));
    automaticQueueWarning = false;
}
void CG_PumpAutomaticCommands() {
    if (cg.demoPlayback) return;
    int number, time;
    trap_GetCurrentSnapshotNumber(&number, &time);
    const bool acknowledged = !Q_stricmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "xmod_cmdAck"), "1");
    automaticCommands.pump(static_cast<unsigned>(trap_Milliseconds()), number, acknowledged,
        [](const char* command) { Engine::ptr(CG_SENDCLIENTCOMMAND, command); });
}
bool CG_AutomaticCommandsReady() { return automaticCommands.canProduce(); }
void CG_ConfirmAutomaticCommands(unsigned epoch, unsigned sequence) {
    automaticCommands.confirm(epoch, sequence);
}
void trap_SendClientCommand(const char *s) {
    if (XmodAutomaticCommands::automatic(s)) {
        if (!automaticCommands.enqueue(s) && !automaticQueueWarning) {
            automaticQueueWarning = true;
            trap_Print("[skipnotify]Xmod: automatic command queue full; excess command discarded.\n");
        }
        return;
    }
    Engine::ptr(CG_SENDCLIENTCOMMAND, s);
}

void	trap_UpdateScreen( void ) {
	FlushBeforeRendererCall();
	Engine::ptr( CG_UPDATESCREEN );
}

/*void	trap_CM_LoadMap( const char *mapname ) {
	CG_DrawInformation();
	Engine::ptr( CG_CM_LOADMAP, mapname );
}*/

int		trap_CM_NumInlineModels( void ) {
	return Engine::ptr( CG_CM_NUMINLINEMODELS );
}

clipHandle_t trap_CM_InlineModel( int index ) {
	return Engine::ptr( CG_CM_INLINEMODEL, index );
}

clipHandle_t trap_CM_TempBoxModel( const vec3_t mins, const vec3_t maxs ) {
	return Engine::ptr( CG_CM_TEMPBOXMODEL, mins, maxs );
}

clipHandle_t trap_CM_TempCapsuleModel( const vec3_t mins, const vec3_t maxs ) {
	return Engine::ptr( CG_CM_TEMPCAPSULEMODEL, mins, maxs );
}

int		trap_CM_PointContents( const vec3_t p, clipHandle_t model ) {
	return Engine::ptr( CG_CM_POINTCONTENTS, p, model );
}

int		trap_CM_TransformedPointContents( const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles ) {
	return Engine::ptr( CG_CM_TRANSFORMEDPOINTCONTENTS, p, model, origin, angles );
}

void	trap_CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
						  const vec3_t mins, const vec3_t maxs,
						  clipHandle_t model, int brushmask ) {
	Engine::ptr( CG_CM_BOXTRACE, results, start, end, mins, maxs, model, brushmask );
}

void	trap_CM_TransformedBoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
						  const vec3_t mins, const vec3_t maxs,
						  clipHandle_t model, int brushmask,
						  const vec3_t origin, const vec3_t angles ) {
	Engine::ptr( CG_CM_TRANSFORMEDBOXTRACE, results, start, end, mins, maxs, model, brushmask, origin, angles );
}

void	trap_CM_CapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end,
						  const vec3_t mins, const vec3_t maxs,
						  clipHandle_t model, int brushmask ) {
	Engine::ptr( CG_CM_CAPSULETRACE, results, start, end, mins, maxs, model, brushmask );
}

void	trap_CM_TransformedCapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end,
						  const vec3_t mins, const vec3_t maxs,
						  clipHandle_t model, int brushmask,
						  const vec3_t origin, const vec3_t angles ) {
	Engine::ptr( CG_CM_TRANSFORMEDCAPSULETRACE, results, start, end, mins, maxs, model, brushmask, origin, angles );
}

int		trap_CM_MarkFragments( int numPoints, const vec3_t *points, 
				const vec3_t projection,
				int maxPoints, vec3_t pointBuffer,
				int maxFragments, markFragment_t *fragmentBuffer ) {
	return Engine::ptr( CG_CM_MARKFRAGMENTS, numPoints, points, projection, maxPoints, pointBuffer, maxFragments, fragmentBuffer );
}

// ydnar
void		trap_R_ProjectDecal( qhandle_t hShader, int numPoints, vec3_t *points, vec4_t projection, vec4_t color, int lifeTime, int fadeTime )
{
	Engine::ptr( CG_R_PROJECTDECAL, hShader, numPoints, points, projection, color, lifeTime, fadeTime );
}

void		trap_R_ClearDecals( void )
{
	Engine::ptr( CG_R_CLEARDECALS );
}


void	trap_S_StartSound( vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx ) {
	Engine::ptr( CG_S_STARTSOUND, origin, entityNum, entchannel, sfx, 127 /* Gordon: default volume always for the moment*/ );
}

void	trap_S_StartSoundVControl( vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx, int volume ) {
	Engine::ptr( CG_S_STARTSOUND, origin, entityNum, entchannel, sfx, volume );
}

//----(SA)	added
void	trap_S_StartSoundEx( vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx, int flags ) {
	Engine::ptr( CG_S_STARTSOUNDEX, origin, entityNum, entchannel, sfx, flags, 127 /* Gordon: default volume always for the moment*/ );
}
//----(SA)	end

void	trap_S_StartSoundExVControl( vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx, int flags, int volume ) {
	Engine::ptr( CG_S_STARTSOUNDEX, origin, entityNum, entchannel, sfx, flags, volume );
}

void	trap_S_StartLocalSound( sfxHandle_t sfx, int channelNum ) {
	Engine::ptr( CG_S_STARTLOCALSOUND, sfx, channelNum, 127 /* Gordon: default volume always for the moment*/ );
}

void	trap_S_ClearLoopingSounds( void ) {
	Engine::ptr( CG_S_CLEARLOOPINGSOUNDS );
}

void	trap_S_ClearSounds( qboolean killmusic ) {
	Engine::ptr( CG_S_CLEARSOUNDS, killmusic );
}

void	trap_S_AddLoopingSound( const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx, int volume, int soundTime ) {
	Engine::ptr( CG_S_ADDLOOPINGSOUND, origin, velocity, 1250, sfx, volume, soundTime );		// volume was previously removed from CG_S_ADDLOOPINGSOUND.  I added 'range'
}

void	trap_S_AddRealLoopingSound( const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx, int range, int volume, int soundTime ) {
	Engine::ptr( CG_S_ADDREALLOOPINGSOUND, origin, velocity, range, sfx, volume, soundTime );
}

void	trap_S_StopStreamingSound(int entityNum) {
	Engine::ptr( CG_S_STOPSTREAMINGSOUND, entityNum );
}

void	trap_S_UpdateEntityPosition( int entityNum, const vec3_t origin ) {
	Engine::ptr( CG_S_UPDATEENTITYPOSITION, entityNum, origin );
}

// Ridah, talking animations
int		trap_S_GetVoiceAmplitude( int entityNum ) {
	return Engine::ptr( CG_S_GETVOICEAMPLITUDE, entityNum );
}
// done.

void	trap_S_Respatialize( int entityNum, const vec3_t origin, vec3_t axis[3], int inwater ) {
	Engine::ptr( CG_S_RESPATIALIZE, entityNum, origin, axis, inwater );
}

/*sfxHandle_t	trap_S_RegisterSound( const char *sample, qboolean compressed ) {
	CG_DrawInformation();
	return Engine::ptr( CG_S_REGISTERSOUND, sample, compressed );
}*/

int trap_S_GetSoundLength(sfxHandle_t sfx)
{
	return Engine::ptr( CG_S_GETSOUNDLENGTH, sfx );
}

// ydnar: for timing looped sounds
int trap_S_GetCurrentSoundTime( void )
{
	return Engine::ptr( CG_S_GETCURRENTSOUNDTIME );
}

void	trap_S_StartBackgroundTrack( const char *intro, const char *loop, int fadeupTime ) {
	Engine::ptr( CG_S_STARTBACKGROUNDTRACK, intro, loop, fadeupTime );
}

void	trap_S_FadeBackgroundTrack( float targetvol, int time, int num){	// yes, i know.  fadebackground coming in, fadestreaming going out.  will have to see where functionality leads...
	Engine::ptr( CG_S_FADESTREAMINGSOUND, PASSFLOAT(targetvol), time, num);	// 'num' is '0' if it's music, '1' if it's "all streaming sounds"
}

void	trap_S_FadeAllSound( float targetvol, int time, qboolean stopsounds) {
	Engine::ptr( CG_S_FADEALLSOUNDS, PASSFLOAT(targetvol), time, stopsounds);
}

int	trap_S_StartStreamingSound( const char *intro, const char *loop, int entnum, int channel, int attenuation ) {
	return Engine::ptr( CG_S_STARTSTREAMINGSOUND, intro, loop, entnum, channel, attenuation );
}

/*void	trap_R_LoadWorldMap( const char *mapname ) {
	CG_DrawInformation();
	Engine::ptr( CG_R_LOADWORLDMAP, mapname );
}

qhandle_t trap_R_RegisterModel( const char *name ) {
	CG_DrawInformation();
	return Engine::ptr( CG_R_REGISTERMODEL, name );
}*/

//----(SA)	added
qboolean trap_R_GetSkinModel( qhandle_t skinid, const char *type, char *name ) {
	return (qboolean)Engine::ptr( CG_R_GETSKINMODEL, skinid, type, name);
}

qhandle_t trap_R_GetShaderFromModel( qhandle_t modelid, int surfnum, int withlightmap) {
	return Engine::ptr( CG_R_GETMODELSHADER, modelid, surfnum, withlightmap);
}
//----(SA)	end

/*qhandle_t trap_R_RegisterSkin( const char *name ) {
	CG_DrawInformation();
	return Engine::ptr( CG_R_REGISTERSKIN, name );
}

qhandle_t trap_R_RegisterShader( const char *name ) {
	CG_DrawInformation();
	return Engine::ptr( CG_R_REGISTERSHADER, name );
}

qhandle_t trap_R_RegisterShaderNoMip( const char *name ) {
	CG_DrawInformation();
	return Engine::ptr( CG_R_REGISTERSHADERNOMIP, name );
}

void trap_R_RegisterFont(const char *fontName, int pointSize, fontInfo_t *font) {
	Engine::ptr(CG_R_REGISTERFONT, fontName, pointSize, font );
}*/

void	trap_R_ClearScene( void ) {
	// A discarded scene loses its pending lights. Already submitted lights
	// still occupy slots in the renderer until the end of the frame.
	cgRenderBudget.lightsPending = 0;
	cgRenderBudget.flamesPending = 0;
	Engine::ptr( CG_R_CLEARSCENE );
}

void trap_R_AddRefEntityToScene(const refEntity_t *re) {
	// A missing model normally draws the renderer's debug axes. A sprite
	// with a zero model is valid and must still be submitted.
	if (re->reType == RT_MODEL && re->hModel <= 0) {
		++cgRenderBudget.invalidModels;
		if (cg_debugRenderBudget.integer) {
			const entityState_t *s = cgRenderBudget.source;
			const int model = s ? s->modelindex : -1;
			const bool isItem = s && s->eType == ET_ITEM && model > 0 && model < bg_numItems;
			static unsigned next[64];
			const unsigned now = trap_Milliseconds();
			unsigned &due = next[(13u * model + (s ? s->eType : 0)) % 64];
			if (!due || static_cast<int>(now - due) >= 0) {
				due = now + 2500;
				trap_Print(va("[skipnotify]XMOD_MODEL ent=%d type=%d index=%d alt=%d weapon=%d item=%s shader=%d origin=%.0f,%.0f,%.0f\n",
					s ? s->number : -1, s ? s->eType : -1, model,
					s ? s->modelindex2 : -1, s ? s->weapon : -1,
					isItem && bg_itemlist[model].classname ? bg_itemlist[model].classname : "-",
					re->customShader, re->origin[0], re->origin[1], re->origin[2]));
			}
		}
		return;
	}

	// A sprite in slot ENTITYNUM_WORLD is drawn as axes at (0,0,0).
	// This is the last safety net after prioritising world and local effects.
	if (cgRenderBudget.refs >= CG_RENDER_REF_LIMIT) {
		++cgRenderBudget.refsSkipped;
		return;
	}
	++cgRenderBudget.refs;
	const int originalRenderfx = re->renderfx;
	Engine::ptr( CG_R_ADDREFENTITYTOSCENE, re );
	jxac::AntiTamper::observeRenderSubmission(originalRenderfx, re->renderfx);
}

void	trap_R_AddPolyToScene( qhandle_t hShader , int numVerts, const polyVert_t *verts ) {
	Engine::ptr( CG_R_ADDPOLYTOSCENE, hShader, numVerts, verts );
}

void	trap_R_AddPolyBufferToScene( polyBuffer_t* pPolyBuffer ) {
	Engine::ptr( CG_R_ADDPOLYBUFFERTOSCENE, pPolyBuffer );
}

// Ridah
void	trap_R_AddPolysToScene( qhandle_t hShader , int numVerts, const polyVert_t *verts, int numPolys ) {
	Engine::ptr( CG_R_ADDPOLYSTOSCENE, hShader, numVerts, verts, numPolys );
}
// done.

namespace {
struct SceneLight {
	vec3_t origin;
	float radius, intensity, r, g, b;
	qhandle_t shader;
	int flags;
	float influence;
	bool playerGlow;
};

SceneLight sceneLights[MAX_DLIGHTS];

bool PreferLight(const SceneLight &a, const SceneLight &b) {
	// Never let a whole team of glow lights displace dynamite or sunlight.
	const auto important = [](const SceneLight &l) {
		return !l.playerGlow && (l.flags & (REF_FORCE_DLIGHT | REF_DIRECTED_DLIGHT));
	};
	if (important(a) != important(b)) return important(a);
	return a.influence > b.influence;
}

// g_glow uses RGB weights up to 4. Nearest-light selection can concentrate
// dozens of those lights around one spawn. Share brightness only where
// player lights overlap, keeping isolated lights and other effects intact.
float PlayerGlowIntensity(const SceneLight &light) {
	float weight = 1.f;
	const float radiusSq = light.radius * light.radius;
	for (int i = 0; i < cgRenderBudget.lightsPending; ++i) {
		const auto &other = sceneLights[i];
		if (!other.playerGlow || &other == &light) continue;
		const float d = DistanceSquared(light.origin, other.origin);
		if (d >= radiusSq) continue;
		const float peak = fmaxf(other.r, fmaxf(other.g, other.b));
		weight += peak * (1.f - d / radiusSq);
	}
	return light.intensity / weight;
}
}

void trap_R_AddLightToScene(const vec3_t org, float radius, float intensity, float r, float g, float b, qhandle_t hShader, int flags, bool playerGlow) {
	if (radius <= 0.f || intensity <= 0.f || !std::isfinite(radius) || !std::isfinite(intensity)) return;
	if (!hShader && r == 0.f && g == 0.f && b == 0.f) return;

	// Buffer just the remaining slots. Under normal load all lights keep
	// their submission order. Only overflow requires comparing candidates.
	const int capacity = MAX_DLIGHTS - cgRenderBudget.lights;
	if (capacity <= 0) {
		++cgRenderBudget.lightsSkipped;
		return;
	}
	const float radiusSq = radius * radius;
	const refdef_t &view = cg.refdef_current ? *cg.refdef_current : cg.refdef;
	const float distanceSq = DistanceSquared(org, view.vieworg);
	const float influence = intensity * radiusSq / (radiusSq + distanceSq);
	SceneLight light = { { org[0], org[1], org[2] }, radius, intensity, r, g, b, hShader, flags, influence, playerGlow };
	if (cgRenderBudget.lightsPending < capacity) {
		sceneLights[cgRenderBudget.lightsPending++] = light;
		return;
	}

	++cgRenderBudget.lightsSkipped;
	int weakest = 0;
	for (int i = 1; i < capacity; ++i) {
		if (PreferLight(sceneLights[weakest], sceneLights[i])) weakest = i;
	}
	if (PreferLight(light, sceneLights[weakest])) sceneLights[weakest] = light;
}

//----(SA)	
void	trap_R_AddCoronaToScene( const vec3_t org, float r, float g, float b, float scale, int id, qboolean visible) {
	Engine::ptr( CG_R_ADDCORONATOSCENE, org, PASSFLOAT(r), PASSFLOAT(g), PASSFLOAT(b), PASSFLOAT(scale), id, visible);
}
//----(SA)	

//----(SA)
void	trap_R_SetFog( int fogvar, int var1, int var2, float r, float g, float b, float density ) {
	Engine::ptr( CG_R_SETFOG, fogvar, var1, var2, PASSFLOAT(r), PASSFLOAT(g), PASSFLOAT(b), PASSFLOAT(density) );
}
//----(SA)	

void	trap_R_SetGlobalFog( qboolean restore, int duration, float r, float g, float b, float depthForOpaque ) {
	Engine::ptr( CG_R_SETGLOBALFOG, restore, duration, PASSFLOAT(r), PASSFLOAT(g), PASSFLOAT(b), PASSFLOAT(depthForOpaque) );
}

void	trap_R_RenderScene( const refdef_t *fd ) {
	FlushBeforeRendererCall();
	for (int i = 0; i < cgRenderBudget.lightsPending; ++i) {
		SceneLight &light = sceneLights[i];
		const float intensity = light.playerGlow ? PlayerGlowIntensity(light) : light.intensity;
		Engine::ptr(CG_R_ADDLIGHTTOSCENE, light.origin, PASSFLOAT(light.radius), PASSFLOAT(intensity),
			PASSFLOAT(light.r), PASSFLOAT(light.g), PASSFLOAT(light.b), light.shader, light.flags);
	}
	cgRenderBudget.lights += cgRenderBudget.lightsPending;
	cgRenderBudget.lightsPending = 0;
	Engine::ptr( CG_R_RENDERSCENE, fd );
}

// Mad Doctor I, 11/4/2002.	
void	trap_R_SaveViewParms(  ) 
{
	Engine::ptr( CG_R_SAVEVIEWPARMS );
}

// Mad Doctor I, 11/4/2002.	
void	trap_R_RestoreViewParms(  ) 
{
	Engine::ptr( CG_R_RESTOREVIEWPARMS );
}

namespace {
struct DrawColor {
	float rgba[4];
	bool operator==(const DrawColor &other) const {
		return std::memcmp(rgba, other.rgba, sizeof(rgba)) == 0;
	}
};
constexpr DrawColor white = {{1,1,1,1}};
struct DrawFrame {
	DrawColor desired, sent;
	bool active, known, pending, collecting;
	int colors, pictures, polygons, droppedEffects, skipped, capacity;
	int beforeSamples, beforeControls, selected, component, reserve;
	int bytes() const {
		return colors * XmodHud::ColorBytes + pictures * XmodHud::PictureBytes + polygons * XmodHud::PolyBytes;
	}
};
DrawFrame drawFrame;
int commandCapacity, lastReport;

// Keep draw order. Only queue the editor's example and control passes.
// Gameplay never allocates here and never loses a draw to this budget.
struct EditorPicture {
	float x,y,w,h,s,t,s2,t2,angle;
	int shader, kind, gradientType, component;
	DrawColor color, gradient;
	bool effect, hasGradient;
};
std::vector<EditorPicture> editorPictures;

void SendColor(const DrawColor &color) {
	if (drawFrame.known && color == drawFrame.sent) return;
	Engine::ptr(CG_R_SETCOLOR, color.rgba);
	drawFrame.sent = color;
	drawFrame.known = true;
	++drawFrame.colors;
}

void ApplyColor() {
	if (!drawFrame.pending) return;
	SendColor(drawFrame.desired);
	drawFrame.pending = false;
}

void IssuePicture(float x,float y,float w,float h,float s,float t,float s2,float t2,
                  int shader,int kind,float angle,const float *gradient,int gradientType) {
	++drawFrame.pictures;
	if (kind == CG_R_DRAWROTATEDPIC)
		Engine::ptr(kind, PASSFLOAT(x), PASSFLOAT(y), PASSFLOAT(w), PASSFLOAT(h), PASSFLOAT(s), PASSFLOAT(t), PASSFLOAT(s2), PASSFLOAT(t2), shader, PASSFLOAT(angle));
	else if (kind == CG_R_DRAWSTRETCHPIC_GRADIENT)
		Engine::ptr(kind, PASSFLOAT(x), PASSFLOAT(y), PASSFLOAT(w), PASSFLOAT(h), PASSFLOAT(s), PASSFLOAT(t), PASSFLOAT(s2), PASSFLOAT(t2), shader, gradient, gradientType);
	else
		Engine::ptr(kind, PASSFLOAT(x), PASSFLOAT(y), PASSFLOAT(w), PASSFLOAT(h), PASSFLOAT(s), PASSFLOAT(t), PASSFLOAT(s2), PASSFLOAT(t2), shader);
}

void DrawPicture(float x,float y,float w,float h,float s,float t,float s2,float t2,
                 int shader,int kind,float angle=0,const float *gradient=nullptr,int gradientType=0) {
	if (!drawFrame.collecting) {
		ApplyColor();
		IssuePicture(x,y,w,h,s,t,s2,t2,shader,kind,angle,gradient,gradientType);
		return;
	}
	EditorPicture pic = {x,y,w,h,s,t,s2,t2,angle,shader,kind,gradientType,drawFrame.component,
		drawFrame.desired,{},XmodHud::CurrentPaintRole() == XmodHud::PaintRole::Shadow,gradient != nullptr};
	if (gradient) std::memcpy(pic.gradient.rgba, gradient, sizeof(pic.gradient.rgba));
	editorPictures.push_back(pic);
}

void SubmitEditorPictures() {
	using namespace XmodHud;
	if (editorPictures.empty()) return;
	PreviewCost costs[MaxComponents] = {};
	const EditorPicture *last = nullptr, *lastPlain = nullptr;
	int controls = 0;
	for (const auto &pic : editorPictures) {
		if (!last || last->component != pic.component) last = lastPlain = nullptr;
		const int cost = PictureBytes + (last && last->color == pic.color ? 0 : ColorBytes);
		if (pic.component < 0) controls += cost;
		else {
			auto &group = costs[pic.component];
			group.full += cost;
			if (!pic.effect) {
				group.plain += PictureBytes + (lastPlain && lastPlain->color == pic.color ? 0 : ColorBytes);
				lastPlain = &pic;
			}
		}
		last = &pic;
	}
	// Reserve space for scenes, swap, engine overlays and the color reset.
	// Across a 3D barrier the panel has not been submitted yet.
	const int reserved = controls ? controls : drawFrame.reserve;
	FitPreviews(costs, drawFrame.selected, drawFrame.capacity - 16*1024 - drawFrame.bytes() - reserved);
	for (const auto &pic : editorPictures) {
		if (pic.component < 0) {
			if (drawFrame.beforeControls < 0) drawFrame.beforeControls = drawFrame.bytes();
		} else {
			const auto quality = costs[pic.component].quality;
			if (quality == PreviewCost::Hidden) { ++drawFrame.skipped; continue; }
			if (quality == PreviewCost::Plain && pic.effect) { ++drawFrame.droppedEffects; continue; }
		}
		SendColor(pic.color);
		IssuePicture(pic.x,pic.y,pic.w,pic.h,pic.s,pic.t,pic.s2,pic.t2,
		             pic.shader,pic.kind,pic.angle,pic.hasGradient ? pic.gradient.rgba : nullptr,pic.gradientType);
	}
	editorPictures.clear();
	drawFrame.pending = true;
}

void FlushBeforeRendererCall() {
	SubmitEditorPictures();
	ApplyColor();
	drawFrame.known = false;
}
}

namespace XmodHud {
void Init2DBudget() {
	char version[128], renderer[64];
	trap_Cvar_VariableStringBuffer("etVersion", version, sizeof(version));
	trap_Cvar_VariableStringBuffer("cl_renderer", renderer, sizeof(renderer));
	const bool legacy = !Q_stricmpn(version, "ET Legacy", 9);
	commandCapacity = !legacy ? 256 * 1024 : (!Q_stricmp(renderer, "opengl2") ? 2048 : 1024) * 1024;
	lastReport = -1000;
	drawFrame = {};
	editorPictures.clear();
}
void Begin2DFrame(bool stereo) {
	drawFrame = {};
	// Both eye passes use the same command buffer until EndFrame.
	drawFrame.capacity = stereo ? commandCapacity / 2 : commandCapacity;
	drawFrame.beforeSamples = -1;
	drawFrame.active = true;
	drawFrame.desired = white;
	editorPictures.clear();
}
void BeginEditorSamples(int selected, int reserve) {
	drawFrame.beforeSamples = drawFrame.bytes();
	drawFrame.selected = selected;
	drawFrame.reserve = reserve;
	drawFrame.collecting = EditorSamples();
}
void BeginEditorSample(int component) {
	drawFrame.component = component >= 0 && component < MaxComponents ? component : -1;
}
void BeginEditorControls() {
	drawFrame.component = -1;
	drawFrame.beforeControls = drawFrame.collecting ? -1 : drawFrame.bytes();
}
void CoverEditorControls(Rect panel) {
	if (!drawFrame.collecting) return;
	// Only the opaque drop-downs may discard controls underneath them.
	// Leave clipped edges, rotated pictures and the sample layers alone.
	CG_AdjustFrom640(&panel.x, &panel.y, &panel.w, &panel.h);
	editorPictures.erase(std::remove_if(editorPictures.begin(), editorPictures.end(),
		[panel](const EditorPicture &pic) {
			return pic.component < 0 && pic.kind == CG_R_DRAWSTRETCHPIC &&
			       pic.w >= 0 && pic.h >= 0 && pic.x >= panel.x && pic.y >= panel.y &&
			       pic.x + pic.w <= panel.x + panel.w && pic.y + pic.h <= panel.y + panel.h;
		}), editorPictures.end());
}
void End2DFrame(int debug) {
	SubmitEditorPictures();
	ApplyColor();
	drawFrame.active = drawFrame.collecting = false;
	if (!debug || (debug == 1 && cg.time >= lastReport && cg.time - lastReport < 1000)) return;
	lastReport = cg.time;
	// Demand at the cgame boundary. Scene, UI and engine-owned commands
	// are not visible to cgame, nor are commands dropped by the engine.
	const int total = drawFrame.bytes();
	if (drawFrame.beforeSamples < 0) drawFrame.beforeSamples = drawFrame.beforeControls = total;
	if (drawFrame.beforeControls < 0) drawFrame.beforeControls = total;
	CG_Printf("[skipnotify]2DBudget bytes=%d capacity=%d colors=%d pics=%d polys=%d samples=%d controls=%d editor=%d examples=%d ui=%d hud=%s effectsOmitted=%d skipped=%d consolePause=%d\n",
		total, drawFrame.capacity, drawFrame.colors, drawFrame.pictures, drawFrame.polygons,
		drawFrame.beforeControls - drawFrame.beforeSamples,
		EditorActive() ? total - drawFrame.beforeControls : 0,
		EditorActive(), EditorSamples(), cg_uiStyle.integer, ActiveProfile().name, drawFrame.droppedEffects, drawFrame.skipped, EditorConsolePaused());
}
}

void	trap_R_SetColor( const float *rgba ) {
	XmodHud::ObserveColor(rgba);
	if (!drawFrame.active) {
		Engine::ptr(CG_R_SETCOLOR, rgba);
		return;
	}
	// Capture must see every transition (including NULL), but the renderer
	// only needs the last value before an actual, non-captured draw.
	if (rgba) std::memcpy(drawFrame.desired.rgba, rgba, sizeof(drawFrame.desired.rgba));
	else drawFrame.desired = white;
	drawFrame.pending = true;
}

void trap_R_DrawStretchPic(float x,float y,float w,float h,float s1,float t1,float s2,float t2,qhandle_t hShader) {
	if(XmodHud::CaptureQuad(x,y,w,h,s1,t1,s2,t2,hShader))return;
	DrawPicture(x,y,w,h,s1,t1,s2,t2,hShader,CG_R_DRAWSTRETCHPIC);
}

void trap_R_DrawRotatedPic(float x,float y,float w,float h,float s1,float t1,float s2,float t2,qhandle_t hShader,float angle) {
	if(XmodHud::CaptureQuad(x,y,w,h,s1,t1,s2,t2,hShader,1,angle))return;
	DrawPicture(x,y,w,h,s1,t1,s2,t2,hShader,CG_R_DRAWROTATEDPIC,angle);
}

void trap_R_DrawStretchPicGradient(float x,float y,float w,float h,float s1,float t1,float s2,float t2,qhandle_t hShader,
                                   const float *gradientColor,int gradientType) {
	if(XmodHud::CaptureQuad(x,y,w,h,s1,t1,s2,t2,hShader,2,0,gradientColor,gradientType))return;
	DrawPicture(x,y,w,h,s1,t1,s2,t2,hShader,CG_R_DRAWSTRETCHPIC_GRADIENT,0,gradientColor,gradientType);
}

void trap_R_Add2dPolys( polyVert_t* verts, int numverts, qhandle_t hShader ) {
	FlushBeforeRendererCall();
	++drawFrame.polygons;
	Engine::ptr( CG_R_DRAW2DPOLYS, verts, numverts, hShader );
}


void	trap_R_ModelBounds( clipHandle_t model, vec3_t mins, vec3_t maxs ) {
	Engine::ptr( CG_R_MODELBOUNDS, model, mins, maxs );
}

int		trap_R_LerpTag( orientation_t *tag, const refEntity_t *refent, const char *tagName, int startIndex ) {
	return Engine::ptr( CG_R_LERPTAG, tag, refent, tagName, startIndex );
}

void	trap_R_RemapShader( const char *oldShader, const char *newShader, const char *timeOffset ) {
	Engine::ptr( CG_R_REMAP_SHADER, oldShader, newShader, timeOffset );
}

void		trap_GetGlconfig( glconfig_t *glconfig ) {
	Engine::ptr( CG_GETGLCONFIG, glconfig );
}

void		trap_GetGameState( gameState_t *gamestate ) {
	Engine::ptr( CG_GETGAMESTATE, gamestate );
}

#ifdef _DEBUG
//#define FAKELAG
#ifdef FAKELAG
#define	MAX_SNAPSHOT_BACKUP	256
#define	MAX_SNAPSHOT_MASK	(MAX_SNAPSHOT_BACKUP - 1)

static snapshot_t snaps[MAX_SNAPSHOT_BACKUP];
static int curSnapshotNumber;
int snapshotDelayTime;
static qboolean skiponeget;
#endif // FAKELAG
#endif // _DEBUG

void		trap_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime ) {
	Engine::ptr( CG_GETCURRENTSNAPSHOTNUMBER, snapshotNumber, serverTime );

#ifdef FAKELAG
	{
		char s[MAX_STRING_CHARS];
		int fakeLag;

		trap_Cvar_VariableStringBuffer( "g_fakelag", s, sizeof(s) );
		fakeLag = atoi(s);
		if( fakeLag < 0 )
			fakeLag = 0;

		if( fakeLag ) {
			if( curSnapshotNumber < cg.latestSnapshotNum ) {
				*snapshotNumber = cg.latestSnapshotNum + 1;
				curSnapshotNumber = cg.latestSnapshotNum + 2;	// skip one ahead and we're good to go on the next frame
				skiponeget = qtrue;
			} else
				*snapshotNumber = curSnapshotNumber;
		}
	}
#endif // FAKELAG
}

qboolean	trap_GetSnapshot( int snapshotNumber, snapshot_t *snapshot ) {
#ifndef FAKELAG
	return (qboolean)Engine::ptr( CG_GETSNAPSHOT, snapshotNumber, snapshot );
#else
	{
		char s[MAX_STRING_CHARS];
		int fakeLag;

		if( skiponeget) 
		Engine::ptr( CG_GETSNAPSHOT, snapshotNumber, snapshot );

		trap_Cvar_VariableStringBuffer( "g_fakelag", s, sizeof(s) );
		fakeLag = atoi(s);
		if( fakeLag < 0 )
			fakeLag = 0;

		if( fakeLag ) {
			int i;
			int realsnaptime, thissnaptime;

			// store our newest usercmd
			curSnapshotNumber++;
			memcpy( &snaps[curSnapshotNumber & MAX_SNAPSHOT_MASK], snapshot, sizeof(snapshot_t) );

			// find a usercmd that is fakeLag msec behind
			i = curSnapshotNumber & MAX_SNAPSHOT_MASK;
			realsnaptime = snaps[i].serverTime;
			i--;
			do {
				thissnaptime = snaps[i & MAX_SNAPSHOT_MASK].serverTime;

				if( realsnaptime - thissnaptime > fakeLag ) {
					// found the right one
					snapshotDelayTime = realsnaptime - thissnaptime; 
                    snapshot = &snaps[i & MAX_SNAPSHOT_MASK];
					//*snapshotNumber = i & MAX_SNAPSHOT_MASK;
					return qtrue;
				}

				i--;
			} while ( (i & MAX_SNAPSHOT_MASK) != (curSnapshotNumber & MAX_SNAPSHOT_MASK) );

			// didn't find a proper one, just use the oldest one we have
			snapshotDelayTime = realsnaptime - thissnaptime; 
			snapshot = &snaps[(curSnapshotNumber - 1) & MAX_SNAPSHOT_MASK];
			//*snapshotNumber = (curSnapshotNumber - 1) & MAX_SNAPSHOT_MASK;
			return qtrue;
		} else
			return Engine::ptr( CG_GETSNAPSHOT, snapshotNumber, snapshot );
	}
#endif // FAKELAG
}

qboolean	trap_GetServerCommand( int serverCommandNumber ) {
#if defined(_WIN64)
	cg.readingServerCommand = true;
#endif
	const auto result = (qboolean)Engine::ptr( CG_GETSERVERCOMMAND, serverCommandNumber );
#if defined(_WIN64)
	cg.readingServerCommand = false;
#endif
	return result;
}

int			trap_GetCurrentCmdNumber( void ) {
	return Engine::ptr( CG_GETCURRENTCMDNUMBER );
}

qboolean	trap_GetUserCmd( int cmdNumber, usercmd_t *ucmd ) {
	return (qboolean)Engine::ptr( CG_GETUSERCMD, cmdNumber, ucmd );
}

void		trap_SetUserCmdValue( int stateValue, int flags, float sensitivityScale, int mpIdentClient ) {
	Engine::ptr( CG_SETUSERCMDVALUE, stateValue, flags, PASSFLOAT(sensitivityScale), mpIdentClient );
}

void		trap_SetClientLerpOrigin( float x, float y, float z ) {
	Engine::ptr( CG_SETCLIENTLERPORIGIN, PASSFLOAT(x), PASSFLOAT(y), PASSFLOAT(z) );
}

void		testPrintInt( char *string, int i ) {
	Engine::ptr( CG_TESTPRINTINT, string, i );
}

void		testPrintFloat( char *string, float f ) {
	Engine::ptr( CG_TESTPRINTFLOAT, string, PASSFLOAT(f) );
}

int trap_MemoryRemaining( void ) {
	return Engine::ptr( CG_MEMORY_REMAINING );
}

qboolean trap_loadCamera( int camNum, const char *name ) {
	return (qboolean)Engine::ptr( CG_LOADCAMERA, camNum, name );
}

void trap_startCamera(int camNum, int time) {
	Engine::ptr(CG_STARTCAMERA, camNum, time);
}

void trap_stopCamera(int camNum) {
	Engine::ptr(CG_STOPCAMERA, camNum);
}

qboolean trap_getCameraInfo( int camNum, int time, vec3_t *origin, vec3_t *angles, float *fov) {
	return (qboolean)Engine::ptr( CG_GETCAMERAINFO, camNum, time, origin, angles, fov );
}


qboolean trap_Key_IsDown( int keynum ) {
	return (qboolean)Engine::ptr( CG_KEY_ISDOWN, keynum );
}

int trap_Key_GetCatcher( void ) {
	return Engine::ptr( CG_KEY_GETCATCHER );
}

qboolean trap_Key_GetOverstrikeMode( void ) {
	return (qboolean)Engine::ptr( CG_KEY_GETOVERSTRIKEMODE );
}

void trap_Key_SetOverstrikeMode( qboolean state ) {
	Engine::ptr( CG_KEY_SETOVERSTRIKEMODE, state );
}

// binding MUST be lower case
void trap_Key_KeysForBinding( const char* binding, int* key1, int* key2 ) {
	Engine::ptr( CG_KEY_BINDINGTOKEYS, binding, key1, key2 );
}

void trap_Key_SetCatcher( int catcher ) {
	Engine::ptr( CG_KEY_SETCATCHER, catcher );
}

int trap_Key_GetKey( const char *binding ) {
	return Engine::ptr( CG_KEY_GETKEY, binding );
}


int trap_PC_AddGlobalDefine( char *define ) {
	return Engine::ptr( CG_PC_ADD_GLOBAL_DEFINE, define );
}

int trap_PC_LoadSource( const char *filename ) {
	return Engine::ptr( CG_PC_LOAD_SOURCE, filename );
}

int trap_PC_FreeSource( int handle ) {
	return Engine::ptr( CG_PC_FREE_SOURCE, handle );
}

int trap_PC_ReadToken( int handle, pc_token_t *pc_token ) {
	return Engine::ptr( CG_PC_READ_TOKEN, handle, pc_token );
}

int trap_PC_SourceFileAndLine( int handle, char *filename, int *line ) {
	return Engine::ptr( CG_PC_SOURCE_FILE_AND_LINE, handle, filename, line );
}

int trap_PC_UnReadToken( int handle ) {
	return Engine::ptr( CG_PC_UNREAD_TOKEN, handle );
}

void	trap_S_StopBackgroundTrack( void ) {
	Engine::ptr( CG_S_STOPBACKGROUNDTRACK );
}

int trap_RealTime(qtime_t *qtime) {
	return Engine::ptr( CG_REAL_TIME, qtime );
}

void trap_SnapVector( float *v ) {
	Engine::ptr( CG_SNAPVECTOR, v );
}

// this returns a handle.  arg0 is the name in the format "idlogo.roq", set arg1 to NULL, alteredstates to qfalse (do not alter gamestate)
int trap_CIN_PlayCinematic( const char *arg0, int xpos, int ypos, int width, int height, int bits) {
  return Engine::ptr(CG_CIN_PLAYCINEMATIC, arg0, xpos, ypos, width, height, bits);
}
 
// stops playing the cinematic and ends it.  should always return FMV_EOF
// cinematics must be stopped in reverse order of when they are started
e_status trap_CIN_StopCinematic(int handle) {
  return (e_status)Engine::ptr(CG_CIN_STOPCINEMATIC, handle);
}


// will run a frame of the cinematic but will not draw it.  Will return FMV_EOF if the end of the cinematic has been reached.
e_status trap_CIN_RunCinematic (int handle) {
  return (e_status)Engine::ptr(CG_CIN_RUNCINEMATIC, handle);
}
 

// draws the current frame
void trap_CIN_DrawCinematic (int handle) {
	FlushBeforeRendererCall();
  Engine::ptr(CG_CIN_DRAWCINEMATIC, handle);
}
 

// allows you to resize the animation dynamically
void trap_CIN_SetExtents (int handle, int x, int y, int w, int h) {
  Engine::ptr(CG_CIN_SETEXTENTS, handle, x, y, w, h);
}

qboolean trap_GetEntityToken( char *buffer, int bufferSize ) {
	return (qboolean)Engine::ptr( CG_GET_ENTITY_TOKEN, buffer, bufferSize );
}

//----(SA)	added
// bring up a popup menu
extern void	Menus_OpenByName(const char *p);

//void trap_UI_Popup( const char *arg0) {
void trap_UI_Popup( int arg0 ) {
	Engine::ptr(CG_INGAME_POPUP, arg0);
}

void trap_UI_ClosePopup( const char *arg0) {
	Engine::ptr(CG_INGAME_CLOSEPOPUP, arg0);
}

void trap_Key_GetBindingBuf( int keynum, char *buf, int buflen ) {
	Engine::ptr( CG_KEY_GETBINDINGBUF, keynum, buf, buflen );
}

void trap_Key_SetBinding( int keynum, const char *binding ) {
	Engine::ptr( CG_KEY_SETBINDING, keynum, binding );
}

void trap_Key_KeynumToStringBuf( int keynum, char *buf, int buflen ) {
	Engine::ptr( CG_KEY_KEYNUMTOSTRINGBUF, keynum, buf, buflen );
}

void trap_TranslateString( const char *string, char *buf ) {
	Engine::ptr( CG_TRANSLATE_STRING, string, buf );
}
// -NERVE - SMF

// Media register functions
#ifdef _DEBUG
#define DEBUG_REGISTERPROFILE_INIT int dbgTime = trap_Milliseconds();
#define DEBUG_REGISTERPROFILE_EXEC(f,n) if( developer.integer ) CG_Printf("%s : loaded %s in %i msec\n", f, n, trap_Milliseconds()-dbgTime ); 
sfxHandle_t	trap_S_RegisterSound( const char *sample, qboolean compressed ) {
	if (CG_SoundRestartQueued()) return 0;
	sfxHandle_t snd;
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	snd = Engine::ptr( CG_S_REGISTERSOUND, sample, qfalse /* compressed */ );
	if(!*sample) {
		Com_Printf("^1Warning: Null Sample filename\n");
	}
	if(snd == 0) {
		Com_Printf("^1Warning: Failed to load sound: %s\n", sample);
	}
	DEBUG_REGISTERPROFILE_EXEC("trap_S_RegisterSound",sample)
	//trap_PumpEventLoop();
	return snd;
}

qhandle_t trap_R_RegisterModel( const char *name ) {
	qhandle_t handle;
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	handle = Engine::ptr( CG_R_REGISTERMODEL, name );
	DEBUG_REGISTERPROFILE_EXEC("trap_R_RegisterModel",name)
	//trap_PumpEventLoop();
	return handle;
}

qhandle_t trap_R_RegisterSkin( const char *name ) {
	qhandle_t handle;
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	handle = Engine::ptr( CG_R_REGISTERSKIN, name );
	DEBUG_REGISTERPROFILE_EXEC("trap_R_RegisterSkin",name)
	//trap_PumpEventLoop();
	return handle;
}

qhandle_t trap_R_RegisterShader( const char *name ) {
	qhandle_t handle;
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	handle = Engine::ptr( CG_R_REGISTERSHADER, name );
	DEBUG_REGISTERPROFILE_EXEC("trap_R_RegisterShader",name)
	//trap_PumpEventLoop();
	return handle;
}

qhandle_t trap_R_RegisterShaderNoMip( const char *name ) {
	qhandle_t handle;
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	handle = Engine::ptr( CG_R_REGISTERSHADERNOMIP, name );
	//trap_PumpEventLoop();
	DEBUG_REGISTERPROFILE_EXEC("trap_R_RegisterShaderNpMip", name);
	return handle;
}

void trap_R_RegisterFont(const char *fontName, int pointSize, fontInfo_t *font) {
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	Engine::ptr(CG_R_REGISTERFONT, fontName, pointSize, font );
	DEBUG_REGISTERPROFILE_EXEC("trap_R_RegisterFont",fontName)
	//trap_PumpEventLoop();
}

void	trap_CM_LoadMap( const char *mapname ) {
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	Engine::ptr( CG_CM_LOADMAP, mapname );
	DEBUG_REGISTERPROFILE_EXEC("trap_CM_LoadMap",mapname)
	//trap_PumpEventLoop();
}

void	trap_R_LoadWorldMap( const char *mapname ) {
	DEBUG_REGISTERPROFILE_INIT
	CG_DrawInformation( qtrue );
	Engine::ptr( CG_R_LOADWORLDMAP, mapname );
	DEBUG_REGISTERPROFILE_EXEC("trap_R_LoadWorldMap",mapname)
	//trap_PumpEventLoop();
}
#else
sfxHandle_t	trap_S_RegisterSound( const char *sample, qboolean compressed ) {
	if (CG_SoundRestartQueued()) return 0;
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	return Engine::ptr( CG_S_REGISTERSOUND, sample, qfalse /* compressed */ );
}

qhandle_t trap_R_RegisterModel( const char *name ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	return Engine::ptr( CG_R_REGISTERMODEL, name );
}

qhandle_t trap_R_RegisterSkin( const char *name ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	return Engine::ptr( CG_R_REGISTERSKIN, name );
}

qhandle_t trap_R_RegisterShader( const char *name ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	return Engine::ptr( CG_R_REGISTERSHADER, name );
}

qhandle_t trap_R_RegisterShaderNoMip( const char *name ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	return Engine::ptr( CG_R_REGISTERSHADERNOMIP, name );
}

void trap_R_RegisterFont(const char *fontName, int pointSize, fontInfo_t *font) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	Engine::ptr(CG_R_REGISTERFONT, fontName, pointSize, font );
}

void	trap_CM_LoadMap( const char *mapname ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	Engine::ptr( CG_CM_LOADMAP, mapname );
}

void	trap_R_LoadWorldMap( const char *mapname ) {
	CG_DrawInformation( qtrue );
	//trap_PumpEventLoop();
	Engine::ptr( CG_R_LOADWORLDMAP, mapname );
}
#endif // _DEBUG

qboolean trap_R_inPVS( const vec3_t p1, const vec3_t p2 ) {
	return (qboolean)Engine::ptr( CG_R_INPVS, p1, p2 );
}

void trap_GetHunkData( int* hunkused, int* hunkexpected ) {
	Engine::ptr( CG_GETHUNKDATA, hunkused, hunkexpected );
}

//bani - dynamic shaders
qboolean trap_R_LoadDynamicShader( const char *shadername, const char *shadertext ) {
	return (qboolean)Engine::ptr( CG_R_LOADDYNAMICSHADER, shadername, shadertext );
}

// fretn - render to texture
void trap_R_RenderToTexture( int textureid, int x, int y, int w, int h ) {
	FlushBeforeRendererCall();
	Engine::ptr( CG_R_RENDERTOTEXTURE, textureid, x, y, w, h );
}

int trap_R_GetTextureId( const char *name ) {
	return Engine::ptr( CG_R_GETTEXTUREID, name );
}

// bani - sync rendering
void trap_R_Finish( void ) {
	FlushBeforeRendererCall();
	Engine::ptr( CG_R_FINISH );
}

// JXAC - screenshot capture
void trap_R_ReadPixels( int x, int y, int width, int height, unsigned char *buffer ) {
	FlushBeforeRendererCall();
	Engine::ptr( CG_R_READPIXELS, x, y, width, height, buffer );
}

// zinx - binary message channel
void trap_SendMessage( char *buf, int buflen ) {
	Engine::ptr( CG_SENDMESSAGE, buf, buflen );
}

messageStatus_t trap_MessageStatus( void ) {
	return (messageStatus_t)Engine::ptr( CG_MESSAGESTATUS );
}

