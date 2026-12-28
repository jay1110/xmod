#include <bgame/impl.h>
#include "cg_map_pool.h"

#define MAX_PB_BUFFERS 128

static CGameMapPool<polyBuffer_t, MAX_PB_BUFFERS> polyBuffers;
static int activeBuffers;

polyBuffer_t* CG_PB_FindFreePolyBuffer(qhandle_t shader, int numVerts, int numIndicies) {
	for (int i = 0; i < activeBuffers; ++i) {
		polyBuffer_t &buf = polyBuffers[i];
		if (buf.shader == shader && buf.numIndicies + numIndicies < MAX_PB_INDICIES &&
		    buf.numVerts + numVerts < MAX_PB_VERTS)
			return &buf;
	}

	// Reuse the high-water mark across frames. Never move a buffer already
	// submitted to the renderer when another shader needs its own buffer.
	polyBuffer_t *buf = activeBuffers < polyBuffers.size() ? &polyBuffers[activeBuffers] : polyBuffers.append();
	if (!buf)
		return nullptr;
	++activeBuffers;
	buf->shader = shader;
	buf->numIndicies = 0;
	buf->numVerts = 0;
	return buf;
}

void CG_PB_ClearPolyBuffers( void ) {
	activeBuffers = 0;
}

void CG_PB_FreePolyBuffers( void ) {
	activeBuffers = 0;
	polyBuffers.clear();
}

void CG_PB_RenderPolyBuffers( void ) {
	for (int i = 0; i < activeBuffers; ++i)
		trap_R_AddPolyBufferToScene(&polyBuffers[i]);
}
