/*
 * name:		g_sv_entities.c
 *
 * desc:		Server sided only map entities
*/

#include <bgame/impl.h>
#include <omnibot/et/g_etbot_interface.h>

void InitTrigger(gentity_t *self);

// TAT 11/13/2002
//		The SP uses entities that have no physical manifestation in the game, are are used simply
//		as locational indicators - seek cover spots, and ai markers, for example
//		This is an alternate system so those don't clutter up the real game entities 

// how many of these entities?
#define MAX_SERVER_ENTITIES 4096

// for now, statically allocate them
g_serverEntity_t g_serverEntities[MAX_SERVER_ENTITIES];
int numServerEntities;


// clear out all the sp entities
void InitServerEntities(void)
{
	memset( g_serverEntities, 0, sizeof(g_serverEntities) );
	numServerEntities = 0;
}

// get the server entity with the passed in number
g_serverEntity_t *GetServerEntity(int num)
{
	// if it's an invalid number, return null
	if ( (num < MAX_GENTITIES) || (num >= MAX_GENTITIES + numServerEntities) )
		return NULL;

	return &g_serverEntities[num - MAX_GENTITIES];

}

g_serverEntity_t *GetFreeServerEntity()
{
	// NOTE:  this is simplistic because we can't currently free these entities
	//		if we change this, then we need to be more careful when allocating the entities
	if (numServerEntities >= MAX_SERVER_ENTITIES)
	{
		G_Error( "GetFreeServerEntity: Cannot allocate server entity" );
		return NULL;
	}

	g_serverEntities[numServerEntities].number = MAX_GENTITIES + numServerEntities;
	g_serverEntities[numServerEntities].inuse = qtrue;
	return &g_serverEntities[numServerEntities++];
}

// Give a gentity_t, create a sp entity, copy all pertinent data, and return it
g_serverEntity_t *CreateServerEntity(gentity_t *ent)
{
	// get the entity out of our pool
	g_serverEntity_t *newEnt = GetFreeServerEntity();

	// if we managed to get one, copy over data
	if (newEnt)
	{
		// G_NewString crashes if you pass in NULL, so let's check...
		if (ent->classname)
			newEnt->classname = G_NewString(ent->classname);

		if (ent->targetname)
			newEnt->name = G_NewString(ent->targetname);

		if (ent->target)
			newEnt->target = G_NewString(ent->target);

		newEnt->spawnflags = ent->spawnflags;
		newEnt->team = ent->aiTeam;
		VectorCopy(ent->s.origin, newEnt->origin);
		VectorCopy(ent->s.angles, newEnt->angles);
		// DON'T set the number - that should have been set when it was spawned

		// set the areanum to -1, which means we haven't calculated it yet
		//		these don't move, so we should only have to calc it once, the first
		//		time someone asks for it
		newEnt->areaNum = -1;

	}

	return newEnt;
}

// TAT - create the server entities for the current map
void CreateMapServerEntities();


// These server entities don't get to update every frame, but some of them have to set themselves up
//		after they've all been created
//		So we want to give each entity the chance to set itself up after it has been created
void InitialServerEntitySetup()
{
	int i;
	g_serverEntity_t *ent;

	// TAT - create the server entities for the current map
	//		these are read from an additional file
	CreateMapServerEntities();

	for (i = 0; i < numServerEntities; i++)
	{
		ent = &g_serverEntities[i];

		// if this entity is in use and has a setup function
		if (ent->inuse && ent->setup)
		{
			// call it
			ent->setup(ent);
		}
	}
}

// Like G_Find, but for server entities
g_serverEntity_t *FindServerEntity( g_serverEntity_t *from, int fieldofs, char *match )
{
	char	*s;
	g_serverEntity_t *max = &g_serverEntities[numServerEntities];

	if (!from)
		from = g_serverEntities;
	else
		from++;

	for ( ; from < max ; from++)
	{
		if (!from->inuse)
			continue;
		s = *(char **) ((byte *)from + fieldofs);
		if (!s)
			continue;
		if (!Q_stricmp (s, match))
			return from;
	}

	return NULL;
}

// Use the ET player footprint with crouching headroom. The mapper can keep the
// exact coordinates (e.g. on a ledge) with the NODROP flag.
static void DropMarkerToFloor(vec3_t origin, int passEntity) {
	extern vec3_t playerMins, playerMaxs;
	vec3_t mins = { playerMins[0]+1, playerMins[1]+1, playerMins[2] };
	vec3_t maxs = { playerMaxs[0]-1, playerMaxs[1]-1, 0 };
	vec3_t start, end;
	VectorCopy(origin, start);
	VectorCopy(origin, end);
	end[2] -= 4096;
	for (int lift = 1; lift <= 49; lift += 4) {
		start[2] = origin[2] + lift;
		trace_t trace;
		trap_Trace(&trace, start, mins, maxs, end, passEntity, MASK_PLAYERSOLID);
		if (!trace.startsolid) {
			if (trace.fraction < 1) VectorCopy(trace.endpos, origin);
			break;
		}
	}
}

static void LinkCoverChild(g_serverEntity_t *parent, g_serverEntity_t *child) {
	if (parent == child || child->parent || Q_stricmp(parent->classname, child->classname)) return;
	child->parent = parent;
	g_serverEntity_t **next = &parent->target_ent;
	while (*next) next = &(*next)->chain;
	*next = child;
}

static void ConnectCoverSpot(g_serverEntity_t *spot) {
	g_serverEntity_t *other = NULL;
	if (spot->name) {
		while ((other = FindServerEntity(other, SE_FOFS(target), spot->name))) {
			LinkCoverChild(other, spot);
		}
	}
	if (spot->target) {
		other = NULL;
		while ((other = FindServerEntity(other, SE_FOFS(name), spot->target))) {
			LinkCoverChild(spot, other);
		}
	}
}

// External server entities have no temporary gentity from which to copy a
// floor-adjusted origin.
void InitServerEntitySetupFunc(g_serverEntity_t *ent)
{
	if (!Q_stricmp(ent->classname, "bot_seek_cover_spot")) {
		ent->team = TEAM_ALLIES;
	} else if (!Q_stricmp(ent->classname, "bot_axis_seek_cover_spot")) {
		ent->team = TEAM_AXIS;
	} else if (Q_stricmp(ent->classname, "ai_marker")) {
		return;
	}
	if (!(ent->spawnflags & 1)) DropMarkerToFloor(ent->origin, ENTITYNUM_NONE);
	if (ent->team) ConnectCoverSpot(ent);
}

static void SetupBotPoint(gentity_t *ent) {
	if (!(ent->spawnflags & 1)) DropMarkerToFloor(ent->s.origin, ent->s.number);
	G_SetOrigin(ent, ent->s.origin);
	G_SetAngle(ent, ent->s.angles);
	ent->r.svFlags |= SVF_NOCLIENT;
}

void SP_ai_marker(gentity_t *ent) {
	SetupBotPoint(ent);
	CreateServerEntity(ent);
	G_FreeEntity(ent);
}

static void ResolveCoverSequence(gentity_t *ent);

static void SpawnCoverSpot(gentity_t *ent, team_t team) {
	if (ent->targetname && *ent->targetname) {
		SetupBotPoint(ent);
		ent->aiTeam = team;
		ConnectCoverSpot(CreateServerEntity(ent));
		if (!level.spawning) {
			// A later script may supply another entry point for an existing brush.
			gentity_t *sequence = NULL;
			while ((sequence = G_Find(sequence, FOFS(target), ent->targetname))) {
				if (!Q_stricmp(sequence->classname, "bot_seek_cover_sequence"))
					ResolveCoverSequence(sequence);
			}
		}
	}
	G_FreeEntity(ent);
}

void SP_bot_seek_cover_spot(gentity_t *ent) {
	SpawnCoverSpot(ent, TEAM_ALLIES);
}

void SP_bot_axis_seek_cover_spot(gentity_t *ent) {
	SpawnCoverSpot(ent, TEAM_AXIS);
}

static void TouchCoverSequence(gentity_t *self, gentity_t *other, trace_t *) {
	if (!other->client) return;
	gentity_t *sequence = self->serverEntity ? self : NULL;
	if (other->teamchain != sequence) {
		other->teamchain = sequence;
		Bot_Util_SendTrigger(self, other, self->targetname ? self->targetname : self->classname,
			sequence ? "cover_start" : "cover_end");
	}
}

static void ResolveCoverSequence(gentity_t *ent) {
	if (!ent->target || !*ent->target) return; // a brush with no target ends a sequence
	g_serverEntity_t **next = &ent->serverEntity;
	g_serverEntity_t *spot = NULL;
	while ((spot = FindServerEntity(spot, SE_FOFS(name), ent->target))) {
		if (Q_stricmp(spot->classname, "bot_seek_cover_spot") &&
		    Q_stricmp(spot->classname, "bot_axis_seek_cover_spot")) continue;
		*next = spot;
		next = &spot->nextServerEntity;
	}
	*next = NULL;
	if (!ent->serverEntity) G_Printf("bot_seek_cover_sequence: missing cover target '%s'\n", ent->target);
}

static void FreeCoverSequence(gentity_t *ent) {
	for (int i = 0; i < level.maxclients; ++i) {
		if (g_entities[i].teamchain == ent) g_entities[i].teamchain = NULL;
	}
}

void SP_bot_seek_cover_sequence(gentity_t *ent) {
	if (!ent->model || !*ent->model) {
		G_Printf("bot_seek_cover_sequence requires a brush model\n");
		G_FreeEntity(ent);
		return;
	}
	ent->touch = TouchCoverSequence;
	ent->free = FreeCoverSequence;
	ent->think = ResolveCoverSequence;
	ent->nextthink = level.time + 500;
	InitTrigger(ent);
	trap_LinkEntity(ent);
}

void SP_bot_sniper_spot(gentity_t *ent) {
	SetupBotPoint(ent);
	ent->aiInactive = 0;
	ent->s.eType = ET_SNIPER_HINT;
}

void SP_bot_attractor(gentity_t *ent) {
	SetupBotPoint(ent);
	ent->aiInactive = 0;
	ent->s.eType = ET_ATTRACTOR_HINT;
}

static void ResolveMineSpottingTarget(gentity_t *ent) {
	gentity_t *target = G_FindByTargetname(NULL, ent->target);
	if (!target) {
		G_FreeEntity(ent);
		return;
	}
	VectorCopy(target->s.origin, ent->s.origin2);
}

void SP_bot_landminespot_spot(gentity_t *ent) {
	if (!ent->target || !*ent->target) {
		G_FreeEntity(ent);
		return;
	}
	SetupBotPoint(ent);
	ent->s.eType = ET_LANDMINESPOT_HINT;
	ent->think = ResolveMineSpottingTarget;
	ent->nextthink = level.time + FRAMETIME;
}

void SP_bot_landmine_area(gentity_t *ent) {
	if (!ent->model || !*ent->model) {
		G_Printf("bot_landmine_area requires a brush model\n");
		G_FreeEntity(ent);
		return;
	}
	G_SpawnInt("count", "2", &ent->count);
	trap_SetBrushModel(ent, ent->model);
	ent->r.contents = 0;
	ent->r.svFlags = SVF_NOCLIENT;
	ent->aiInactive = 0;
	ent->s.eType = ET_LANDMINE_HINT;
	trap_LinkEntity(ent);
}


// Create a server entity from some basic data
void CreateServerEntityFromData(char* classname, char* targetname, char* target, vec3_t origin, int spawnflags, vec3_t angle)
{
	// get the entity out of our pool
	g_serverEntity_t *newEnt = GetFreeServerEntity();

	// if we managed to get one, copy over data
	if (newEnt)
	{
		// G_NewString crashes if you pass in NULL, so let's check...
		if (classname)
			newEnt->classname = G_NewString(classname);

		if (targetname)
			newEnt->name = G_NewString(targetname);

		if (target)
			newEnt->target = G_NewString(target);

		newEnt->spawnflags = spawnflags;
		//newEnt->team = ent->aiTeam;
		VectorCopy(origin, newEnt->origin);
		VectorCopy(angle, newEnt->angles);
		// DON'T set the number - that should have been set when it was spawned

		// set the areanum to -1, which means we haven't calculated it yet
		//		these don't move, so we should only have to calc it once, the first
		//		time someone asks for it
		newEnt->areaNum = -1;

		// and do class specific stuff
		InitServerEntitySetupFunc(newEnt);
	}
}

// TAT - create the server entities for the current map
void CreateMapServerEntities()
{
	char info[1024];
	char mapname[128];

	trap_GetServerinfo(info, sizeof(info));

	Q_strncpyz( mapname, Info_ValueForKey( info, "mapname" ), sizeof(mapname));
}
