// cg_snapshot.c -- things that happen on snapshot transition,
// not necessarily every single rendered frame

#include <climits>
#include "hud_runtime.h"
#include <bgame/impl.h> 

// rain - minor optimization - we only want to reset ents that were valid
// in the last frame
static qboolean oldValid[MAX_GENTITIES];

#define RATESTEP 1000
#define RATEUPDATEDELAY 5000

void CG_AdjustRate()
{
    // Do nothing if not enabled
    if (!cg_autoRate.integer)
        return;

    // Do nothing if disallowed
    if (!cg.allowIncrease)
        return;

    // Only allow this to run in 5 second intervals
    if (cg.rateIncreaseTime > cg.time)
        return;

    // 2 means set to server max
    if (cg_autoRate.integer == 2) {
        if (cvars::sv_maxRate.ivalue > 0 && cvars::cl_rate.ivalue != cvars::sv_maxRate.ivalue)
            cvars::cl_rate.set( cvars::sv_maxRate.ivalue );
    } else {
        // No increase request?  Bail.
        if (!cg.requestRateIncrease)
            return;

        // Reset the request
        cg.requestRateIncrease = qfalse;

        // We're capped.
        if (cvars::cl_rate.ivalue >= cvars::sv_maxRate.ivalue)
            return;

        // New rate, cap if need be
        int newrate = cvars::cl_rate.ivalue + RATESTEP;
        if (newrate > cvars::sv_maxRate.ivalue)
            newrate = cvars::sv_maxRate.ivalue;

        // Set the new rate
        cvars::cl_rate.set( newrate );
    }

    // Mark the time
    cg.rateIncreaseTime = cg.time + RATEUPDATEDELAY;
}

/*
==================
CG_ResetEntity
==================
*/
static void CG_ResetEntity( centity_t *cent ) {
	// if an event is set, assume it is new enough to use
	// if the event had timed out, it would have been cleared
	// RF, not needed for wolf
	// DHM - Nerve :: Wolf is now using this.
	cent->previousEvent = 0;
	cent->previousEventSequence = cent->currentState.eventSequence;

	cent->trailTime = cg.snap->serverTime;

	// Ridah
	cent->headJuncIndex = 0;
	cent->headJuncIndex2 = 0;
	// done.

	VectorCopy (cent->currentState.origin, cent->lerpOrigin);
	VectorCopy (cent->currentState.angles, cent->lerpAngles);
	if ( cent->currentState.eType == ET_PLAYER ) {
		CG_ResetPlayerEntity( cent );
	}

	// rain - reset a bunch of extra stuff
	cent->muzzleFlashTime = 0;
	cent->overheatTime = 0;

	cent->miscTime = 0;
	cent->soundTime = 0;

	VectorClear(cent->rawOrigin);
	VectorClear(cent->rawAngles);
                
	cent->lastFuseSparkTime = 0;
	cent->highlightTime = 0;
	cent->highlighted = qfalse;
                
	cent->moving = qfalse;
	cent->akimboFire = qfalse;
}



/*
===============
CG_TransitionEntity

cent->nextState is moved to cent->currentState and events are fired
===============
*/
static void CG_TransitionEntity( centity_t *cent ) {

	// Ridah, update the fireDir if it's on fire
	if (CG_EntOnFire(cent)) {
		vec3_t newDir, newPos, oldPos;
		float adjust;
		//
		BG_EvaluateTrajectory( &cent->nextState.pos, cg.snap->serverTime, newPos, qfalse, cent->currentState.effect2Time );
		BG_EvaluateTrajectory( &cent->currentState.pos, cg.snap->serverTime, oldPos, qfalse, cent->currentState.effect2Time );
		// update the fireRiseDir
		VectorSubtract( oldPos, newPos, newDir );
		// fire should go upwards if travelling slow
		newDir[2] += 2;
		if (VectorNormalize( newDir ) < 1) {
			VectorClear( newDir );
			newDir[2] = 1;
		}
		// now move towards the newDir
		adjust = 0.3;
		VectorMA( cent->fireRiseDir, adjust, newDir, cent->fireRiseDir );
		if (VectorNormalize( cent->fireRiseDir ) <= 0.1) {
			VectorCopy( newDir, cent->fireRiseDir );
		}
	}

	cent->currentState = cent->nextState;
	cent->currentValid = qtrue;

	// reset if the entity wasn't in the last frame or was teleported
	if ( !cent->interpolate ) {
		CG_ResetEntity( cent );
	}

	// clear the next state.  if will be set by the next CG_SetNextSnap
	cent->interpolate = qfalse;

	// check for events
	CG_CheckEvents( cent );
}


/*
==================
CG_SetInitialSnapshot

This will only happen on the very first snapshot, or
on tourney restarts.  All other times will use 
CG_TransitionSnapshot instead.

FIXME: Also called by map_restart?
==================
*/
void CG_SetInitialSnapshot( snapshot_t *snap ) {
	int				i;
	centity_t		*cent;
	entityState_t	*state;
	char			buff[16];

	cg.snap = snap;
	if (snap->ps.clientNum == cg.clientNum) {
		cg.xp = BG_SnapshotXP(&snap->ps);
	}
	memcpy( cg.previousWeapons, snap->ps.weapons, sizeof(cg.previousWeapons) );

//	trap_S_ClearSounds( qtrue );

	BG_PlayerStateToEntityState( &snap->ps, &cg_entities[ snap->ps.clientNum ].currentState, cg.time, qfalse );

	// sort out solid entities
	CG_BuildSolidList();

	CG_ExecuteNewServerCommands( snap->serverCommandSequence );

	// set our local weapon selection pointer to
	// what the server has indicated the current weapon is
	CG_Respawn( qfalse );

	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		state = &cg.snap->entities[ i ];
		cent = &cg_entities[ state->number ];

		memcpy(&cent->currentState, state, sizeof(entityState_t));
		//cent->currentState = *state;
		cent->interpolate = qfalse;
		cent->currentValid = qtrue;

		CG_ResetEntity( cent );

		// check for events
		CG_CheckEvents( cent );
	}

	cg_fxflags = 0;


	trap_Cvar_VariableStringBuffer( "r_oldMode", buff, sizeof(buff) );
	if( atoi(buff) ) {
		// Arnout: confirmation screen
		trap_UI_Popup( UIMENU_INGAME );
	} else if(cg.demoPlayback) {
		//ccInitial = qtrue;
	} else {
		static char prevmap[64] = { 0 };

		if ( Q_stricmp( cgs.rawmapname, prevmap ) ) {
			Q_strncpyz( prevmap, cgs.rawmapname, sizeof(prevmap) );
			if( cgs.campaignInfoLoaded && cg_popupLimboMenu.integer ) {
				if( !cg.showGameView ) {
					CG_LimboMenu_f();
				}
			}
		}
	}

	// OSP - remove motd window
	if(cg.motdWindow != NULL) {
		CG_windowFree(cg.motdWindow);
		cg.motdWindow = NULL;
	}

	// Activate alternate input handler during demo playback
	if(cg.demoPlayback) {
		CG_keyOn_f();
		if(demo_infoWindow.integer > 0) {
			CG_ShowHelp_On(&cg.demohelpWindow);
		}
	}
	// OSP
}


/*
===================
CG_TransitionSnapshot

The transition point from snap to nextSnap has passed
===================
*/
static void CG_TransitionSnapshot( void ) {
	centity_t			*cent;
	snapshot_t			*oldFrame;
	int					i, id;

	if ( !cg.snap ) {
		CG_Error( "CG_TransitionSnapshot: NULL cg.snap" );
	}
	if ( !cg.nextSnap ) {
		CG_Error( "CG_TransitionSnapshot: NULL cg.nextSnap" );
	}

	// execute any server string commands before transitioning entities
	cg.pendingGainReason[0] = 0;
    CG_ExecuteNewServerCommands( cg.nextSnap->serverCommandSequence );

	// if we had a map_restart, set everthing with initial
	
	if ( !(cg.snap) || !(cg.nextSnap) ) {
		return;
	}

	// rain - I hate doing things like this for enums.  Oh well.
	memset(&oldValid, 0, sizeof(oldValid));

	// clear the currentValid flag for all entities in the existing snapshot
	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		cent = &cg_entities[ cg.snap->entities[ i ].number ];
		cent->currentValid = qfalse;
		oldValid[cg.snap->entities[i].number] = qtrue;
	}

	// OSP -- check for MV updates from new snapshot info
#ifdef MV_SUPPORT
	if(cg.snap->ps.powerups[PW_MVCLIENTLIST] != cg.mvClientList) {
		CG_mvProcessClientList();
	}
#endif

	// move nextSnap to snap and do the transitions
	oldFrame = cg.snap;
	cg.snap = cg.nextSnap;
	// Manual pickup events already carry the updated inventory.
	const playerState_t *prior = &oldFrame->ps;
	if (prior->clientNum != cg.snap->ps.clientNum ||
	    prior->persistant[PERS_SPAWN_COUNT] != cg.snap->ps.persistant[PERS_SPAWN_COUNT]) {
		prior = &cg.snap->ps;
	}
	memcpy( cg.previousWeapons, prior->weapons, sizeof(cg.previousWeapons) );

	if( cg.snap->ps.clientNum == cg.clientNum ) {
		const int totalXp = BG_SnapshotXP(&cg.snap->ps);
		if (oldFrame->ps.clientNum != cg.clientNum) {
			// Returning from follow mode establishes a new local baseline.
			memset(cg.hudGainValues, 0, sizeof(cg.hudGainValues));
			cg.hudXpGain = 0;
		} else if (totalXp > cg.xp) {
            const auto &stats=cg.snap->ps.stats;
            const long long change = static_cast<long long>(totalXp) - cg.xp;
            const int delta = change > INT_MAX ? INT_MAX : static_cast<int>(change);
            const int seq=stats[STAT_HUD_XP_SEQUENCE];
            const int count=(seq-prior->stats[STAT_HUD_XP_SEQUENCE])&32767;
            int sum=0;
            bool valid=count>0 && count<=4;
            for(int j=0;valid && j<count;++j){
                const int item=stats[STAT_HUD_XP_FIRST+((seq-j)&3)];
                valid=item>=8 && (item&7)<SK_NUM_SKILLS;
                sum+=item>>3;
            }
            // Old server, lost snapshots or non-skill XP: show the authoritative delta once.
            valid=valid && sum==delta;
            const int slot=XmodHud::FindComponent("xp_gain");
            const bool legacy=slot>=0 && XmodHud::ActiveProfile().items[slot].placement.legacyFrame;
            const int flags=legacy?XmodHud::Options("xp_gain",1):4;
            const int interval=legacy?int(XmodHud::CustomFeedTime("xp_gain",0,200)):0;
            const int lifetime=interval+int(XmodHud::CustomFeedTime("xp_gain",1,1000))
                                       +int(XmodHud::CustomFeedTime("xp_gain",2,250));
            if(cg.time<cg.xpChangeTime)
                memset(cg.hudGainValues,0,sizeof(cg.hudGainValues));
            if(legacy && count<=1){
                size_t len=strlen(cg.pendingGainReason);
                while(len && strchr(".\r\n",cg.pendingGainReason[len-1]))cg.pendingGainReason[--len]=0;
            }
            for(int j=valid?count-1:0;j>=0;--j){
                const int item=stats[STAT_HUD_XP_FIRST+((seq-j)&3)];
                const int skill=valid?item&7:-1;
                const int amount=valid?item>>3:delta;
                const char *reason=valid?skillNames[skill]:"";
                if(count<=1 && cg.pendingGainReason[0])reason=cg.pendingGainReason;

                // Only stack onto the currently displayed notification. The
                // newest entries in the array may still be waiting their turn.
                int shownAt=cg.time;
                if(legacy && cg.hudGainValues[0]){
                    int active=0;
                    while(active<6 && cg.hudGainValues[active] && cg.hudGainTimes[active]>cg.time)++active;
                    const bool force=!Q_stricmpn(reason,"repairing",9)||!Q_stricmpn(reason,"constructing",12);
                    if((force || !(flags&4)) && *reason && active<6 && cg.hudGainValues[active] &&
                       cg.time-cg.hudGainTimes[active]<lifetime && cg.hudGainSkills[active]==skill &&
                       !Q_stricmp(reason,cg.hudGainReasons[active])){
                        if(force || !(flags&8) || amount!=cg.hudGainValues[active]) {
                            int &value = cg.hudGainValues[active];
                            value = value > INT_MAX - amount ? INT_MAX : value + amount;
                        }
                        if(!force)++cg.hudGainCounts[active];
                        for(int n=active;n>=0;--n)cg.hudGainTimes[n]=cg.time+(active-n)*interval;
                        continue;
                    }
                    // Never evict the only visible row for a queued one.
                    if(active>=5)continue;
                    shownAt=max(cg.time,cg.hudGainTimes[0]+interval);
                }
                for(int i=5;i>0;--i){
                    Q_strncpyz(cg.hudGainReasons[i],cg.hudGainReasons[i-1],sizeof(cg.hudGainReasons[i]));
                    cg.hudGainTimes[i]=cg.hudGainTimes[i-1];
                    cg.hudGainValues[i]=cg.hudGainValues[i-1];
                    cg.hudGainSkills[i]=cg.hudGainSkills[i-1];
                    cg.hudGainCounts[i]=cg.hudGainCounts[i-1];
                }
                Q_strncpyz(cg.hudGainReasons[0],reason,sizeof(cg.hudGainReasons[0]));
                cg.hudGainTimes[0]=shownAt;
                cg.hudGainValues[0]=amount;
                cg.hudGainSkills[0]=skill;
                cg.hudGainCounts[0]=1;
            }
            cg.xpChangeTime = cg.time;
            cg.hudXpGain = delta;
		}
		cg.xp = totalXp;
	}

	BG_PlayerStateToEntityState( &cg.snap->ps, &cg_entities[ cg.snap->ps.clientNum ].currentState, cg.time, qfalse );
	cg_entities[ cg.snap->ps.clientNum ].interpolate = qfalse;

	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		id = cg.snap->entities[ i ].number;
		CG_TransitionEntity( &cg_entities[ id ] );

		// rain - #374 - ent doesn't exist in this frame, reset it.
		// this is to fix the silent landmines bug, which is caused
		// by a stale miscTime in the cent
		if (cg_entities[id].currentValid == qfalse && oldValid[id] == qtrue) {
			CG_ResetEntity(&cg_entities[id]);
		}

		if(cg.mvTotalClients > 0 && CG_mvMergedClientLocate(id)) {
			CG_mvUpdateClientInfo(id);
		}
	}

	if(cg.mvTotalClients > 0) {
		CG_mvTransitionPlayerState(&cg.snap->ps);
	}

	cg.nextSnap = NULL;

	// check for playerstate transition events
	if ( oldFrame ) {
		playerState_t	*ops, *ps;

		ops = &oldFrame->ps;
		ps = &cg.snap->ps;
		// teleporting checks are irrespective of prediction
		if ( ( ps->eFlags ^ ops->eFlags ) & EF_TELEPORT_BIT ) {
			cg.thisFrameTeleport = qtrue;	// will be cleared by prediction code
		}

		// if we are not doing client side movement prediction for any
		// reason, then the client events and view changes will be issued now
		if ( cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW) || cg_nopredict.integer ) {
			CG_TransitionPlayerState( ps, ops );
		}
	}

}


/*
===================
CG_SetNextSnap

A new snapshot has just been read in from the client system.
===================
*/
static void CG_SetNextSnap( snapshot_t *snap ) {
	int					num;
	entityState_t		*es;
	centity_t			*cent;

	cg.nextSnap = snap;

	BG_PlayerStateToEntityState( &snap->ps, &cg_entities[ snap->ps.clientNum ].nextState, cg.time, qfalse );
	cg_entities[ cg.snap->ps.clientNum ].interpolate = qtrue;

	// check for extrapolation errors
	for ( num = 0 ; num < snap->numEntities ; num++ ) {
		es = &snap->entities[num];
		cent = &cg_entities[ es->number ];

		memcpy(&cent->nextState, es, sizeof(entityState_t));
		//cent->nextState = *es;

		// if this frame is a teleport, or the entity wasn't in the
		// previous frame, don't interpolate
		if ( !cent->currentValid || ( ( cent->currentState.eFlags ^ es->eFlags ) & EF_TELEPORT_BIT )  ) {
			cent->interpolate = qfalse;
		} else {
			cent->interpolate = qtrue;
		}
	}

	// if the next frame is a teleport for the playerstate, we
	// can't interpolate during demos
	if ( cg.snap && ( ( snap->ps.eFlags ^ cg.snap->ps.eFlags ) & EF_TELEPORT_BIT ) ) {
		cg.nextFrameTeleport = qtrue;
	} else {
		cg.nextFrameTeleport = qfalse;
	}

	// if changing follow mode, don't interpolate
	if ( cg.nextSnap->ps.clientNum != cg.snap->ps.clientNum ) {
		cg.nextFrameTeleport = qtrue;
	}

	// if changing server restarts, don't interpolate
	if ( ( cg.nextSnap->snapFlags ^ cg.snap->snapFlags ) & SNAPFLAG_SERVERCOUNT ) {
		cg.nextFrameTeleport = qtrue;
	}

	// sort out solid entities
	CG_BuildSolidList();
}


/*
========================
CG_ReadNextSnapshot

This is the only place new snapshots are requested
This may increment cgs.processedSnapshotNum multiple
times if the client system fails to return a
valid snapshot.
========================
*/
static snapshot_t *CG_ReadNextSnapshot( void ) {
	qboolean	r;
	snapshot_t	*dest;

	if ( cg.latestSnapshotNum > cgs.processedSnapshotNum + 1000 ) {
		CG_Printf( "[skipnotify]WARNING: CG_ReadNextSnapshot: way out of range, %i > %i\n", 
			cg.latestSnapshotNum, cgs.processedSnapshotNum );
	}

	while ( cgs.processedSnapshotNum < cg.latestSnapshotNum ) {
		// decide which of the two slots to load it into
		if ( cg.snap == &cg.activeSnapshots[0] ) {
			dest = &cg.activeSnapshots[1];
		} else {
			dest = &cg.activeSnapshots[0];
		}

		// try to read the snapshot from the client system
		cgs.processedSnapshotNum++;
		r = trap_GetSnapshot( cgs.processedSnapshotNum, dest );

		// FIXME: why would trap_GetSnapshot return a snapshot with the same server time
		if ( cg.snap && r && dest->serverTime == cg.snap->serverTime ) {
			//continue;
		}

		// if it succeeded, return
		if ( r ) {
			CG_AddLagometerSnapshotInfo( dest );
			// server has been restarted
			if ( cg.snap && ( dest->snapFlags ^ cg.snap->snapFlags ) & SNAPFLAG_SERVERCOUNT ) {
				cg.damageTime = 0;
				cg.duckTime = -1;
				cg.landTime = -1;
				cg.stepTime = -1;
			}

            // Jaybird - track supressed snapshots so that we can increase the rate
            if (dest->snapFlags & SNAPFLAG_RATE_DELAYED && cg.rateIncreaseTime < cg.time)
                cg.requestRateIncrease = qtrue;

			return dest;
		}

		// a GetSnapshot will return failure if the snapshot
		// never arrived, or  is so old that its entities
		// have been shoved off the end of the circular
		// buffer in the client system.

		// record as a dropped packet
		CG_AddLagometerSnapshotInfo( NULL );

		// If there are additional snapshots, continue trying to
		// read them.
	}

	// nothing left to read
	return NULL;
}


/*
============
CG_ProcessSnapshots

We are trying to set up a renderable view, so determine
what the simulated time is, and try to get snapshots
both before and after that time if available.

If we don't have a valid cg.snap after exiting this function,
then a 3D game view cannot be rendered.  This should only happen
right after the initial connection.  After cg.snap has been valid
once, it will never turn invalid.

Even if cg.snap is valid, cg.nextSnap may not be, if the snapshot
hasn't arrived yet (it becomes an extrapolating situation instead
of an interpolating one)

============
*/
void CG_ProcessSnapshots( void ) {
	snapshot_t		*snap;
	int				n;

	// see what the latest snapshot the client system has is
	trap_GetCurrentSnapshotNumber( &n, &cg.latestSnapshotTime );
	if ( n != cg.latestSnapshotNum ) {
		if ( n < cg.latestSnapshotNum ) {
			// this should never happen
			CG_Error( "CG_ProcessSnapshots: n < cg.latestSnapshotNum" );
		}
		cg.latestSnapshotNum = n;
		cg.lastSnapshotArrival = static_cast<unsigned>(trap_Milliseconds());
	}

	// If we have yet to receive a snapshot, check for it.
	// Once we have gotten the first snapshot, cg.snap will
	// always have valid data for the rest of the game
	while ( !cg.snap ) {
		snap = CG_ReadNextSnapshot();
		if ( !snap ) {
			// we can't continue until we get a snapshot
			return;
		}

		// set our weapon selection to what
		// the playerstate is currently using
		if ( !( snap->snapFlags & SNAPFLAG_NOT_ACTIVE ) ) {
			CG_SetInitialSnapshot( snap );
		}
	}

	// loop until we either have a valid nextSnap with a serverTime
	// greater than cg.time to interpolate towards, or we run
	// out of available snapshots
	do {
		// if we don't have a nextframe, try and read a new one in
		if ( !cg.nextSnap ) {
			snap = CG_ReadNextSnapshot();

			// if we still don't have a nextframe, we will just have to
			// extrapolate
			if ( !snap ) {
				break;
			}

			CG_SetNextSnap( snap );


			// if time went backwards, we have a level restart
			if ( cg.nextSnap->serverTime < cg.snap->serverTime ) {
				CG_Error( "CG_ProcessSnapshots: Server time went backwards" );
			}
		}

		// if our time is < nextFrame's, we have a nice interpolating state
		if ( cg.time >= cg.snap->serverTime && cg.time < cg.nextSnap->serverTime ) {
			break;
		}

		// we have passed the transition from nextFrame to frame
		CG_TransitionSnapshot();
	} while ( 1 );

	// assert our valid conditions upon exiting
	if ( cg.snap == NULL ) {
		CG_Error( "CG_ProcessSnapshots: cg.snap == NULL" );
	}
	if ( cg.time < cg.snap->serverTime ) {
		// this can happen right after a vid_restart
		cg.time = cg.snap->serverTime;
		cgDC.realTime = cg.time;
	}
	if ( cg.nextSnap != NULL && cg.nextSnap->serverTime <= cg.time ) {
		CG_Error( "CG_ProcessSnapshots: cg.nextSnap->serverTime <= cg.time" );
	}

	// A follow or limbo snapshot carries the target's command clock. Only
	// compare local inputs with acknowledgements from our own active view.
	const snapshot_t *latest = cg.nextSnap ? cg.nextSnap : cg.snap;
	const playerState_t &ps = latest->ps;
	const bool local = ps.clientNum == cg.clientNum && !(ps.pm_flags & (PMF_FOLLOW | PMF_LIMBO)) &&
		ps.pm_type != PM_INTERMISSION && ps.pm_type != PM_FREEZE && !cg_paused.integer;
	if (local && (!cg.trackingCommands || ps.commandTime != cg.lastAcknowledgedTime)) {
		cg.lastCommandProgress = cg.lastSnapshotArrival;
		cg.lastAcknowledgedTime = ps.commandTime;
	}
	cg.trackingCommands = local;
}
