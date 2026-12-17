#include <bgame/impl.h>
#include <bgame/ncs_transport.h>
#include <game/g_local.h>
#include <game/xm_main_ext.h>
#include <game/jxac/jxac_server.h>
#include <bgame/xm_auth_shared.h>
#include <bgame/jxac_common.h>
#include <game/xmod_globals.h>
#include <game/Client.h>
#include <game/UserManager.h>

///////////////////////////////////////////////////////////////////////////////

namespace xmod {

///////////////////////////////////////////////////////////////////////////////

// Helper function to validate hexadecimal strings
static bool isValidHexString(const char* str, size_t expectedLen) {
	if (str == NULL) return false;
	if (strlen(str) != expectedLen) return false;
	for (size_t i = 0; i < expectedLen; i++) {
		char c = str[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
			return false;
		}
	}
	return true;
}

///////////////////////////////////////////////////////////////////////////////

// Called from ClientCommand BEFORE the ent->client check
// This is critical for authentication - the authenticate command arrives
// before the client is fully connected (ent->client may be NULL)
qboolean OnClientCommand(int clientNum, const char* cmd) {
    // Ordered reliable barrier: acknowledge only after preceding commands ran.
    if (!Q_stricmp(cmd, "xmod_cmdbarrier")) {
        static int mapStart = -1;
        static int nextReply[MAX_CLIENTS] = {};
        if (mapStart != level.startTime) {
            memset(nextReply, 0, sizeof(nextReply));
            mapStart = level.startTime;
        }
        if (clientNum < 0 || clientNum >= level.maxclients || trap_Argc() != 3 ||
            !g_entities[clientNum].client ||
            g_entities[clientNum].client->pers.connected != CON_CONNECTED) return qtrue;
        char epochText[32], sequenceText[32];
        int epoch = 0, sequence = 0;
        trap_Argv(1, epochText, sizeof(epochText));
        trap_Argv(2, sequenceText, sizeof(sequenceText));
        epoch = XmodNcsParseRequest(epochText);
        sequence = XmodNcsParseRequest(sequenceText);
        if (epoch <= 0 || sequence <= 0 ||
            level.time < nextReply[clientNum]) return qtrue;
        nextReply[clientNum] = level.time + 100;
        trap_SendServerCommand(clientNum, va("xmod_cmdack %u %u", epoch, sequence));
        return qtrue;
    }


	// Handle authenticate command - this is the xmodguid authentication
	if (Q_stricmp(cmd, "authenticate") == 0) {
		// Validate client number - reject invalid indices
		if (clientNum < 0 || clientNum >= MAX_CLIENTS) {
			return qtrue; // Command handled (error case - invalid client)
		}

		gentity_t* ent = &g_entities[clientNum];
		
		// Skip authentication for bots - they don't run cgame and shouldn't send this
		if (ent->r.svFlags & SVF_BOT) {
			G_LogPrintf("[Auth] Client %d: authenticate command from bot - ignoring\n", clientNum);
			return qtrue;
		}

		char guid[64];
		char hwid[64];
		trap_Argv(1, guid, sizeof(guid));
		trap_Argv(2, hwid, sizeof(hwid));

		// Get client name if available
		const char* clientName = (ent->client) ? ent->client->pers.netname : "connecting";

		G_LogPrintf("[Auth] Client %d (%s): authenticate received\n", clientNum, clientName);

		// Validate GUID and HWID format (SHA1 hex = 40 chars)
		if (isValidHexString(guid, xm_auth::GUID_LENGTH) && isValidHexString(hwid, xm_auth::HWID_LENGTH)) {
            const bool enforceLives = g_gametype.integer != GT_WOLF_LMS &&
                g_gametype.integer != GT_WOLF_DM && g_enforcemaxlives.integer &&
                (g_maxlives.integer > 0 || g_axismaxlives.integer > 0 || g_alliedmaxlives.integer > 0);
            if (enforceLives && !g_clientObjects[clientNum].authenticated && G_FilterMaxLivesPacket(guid)) {
                trap_DropClient(clientNum, "Max Lives Enforcement Temp Ban. You will be able to reconnect when the next round starts.", 0);
                return qtrue;
            }
			// Check for duplicate xmodguid - reject if another client already authenticated with the same GUID
			for (int i = 0; i < level.numConnectedClients; i++) {
				int otherNum = level.sortedClients[i];
				if (otherNum == clientNum)
					continue;
				if (g_clientObjects[otherNum].authenticated && !g_clientObjects[otherNum].authGuid.empty()) {
					if (!Q_stricmp(guid, g_clientObjects[otherNum].authGuid.c_str())) {
						G_LogPrintf("[Auth] Client %d (%s): DUPLICATE xmodguid detected (already in use by client %d)\n",
							clientNum, clientName, otherNum);
						trap_DropClient(clientNum, "Duplicate GUID detected.", 0);
						return qtrue;
					}
				}
			}

			// Session authentication binds connectedUsers to the confirmed GUID
			// and applies the database level/mute state before reporting success.
			if (!xmod::g_database || !xmod::g_sessions[clientNum]) {
				G_LogPrintf("[Auth] Client %d: authentication service unavailable\n", clientNum);
				trap_DropClient(clientNum, "Authentication unavailable", 0);
				return qtrue;
			}
			if (!xmod::g_sessions[clientNum]->onGuidReceived(guid, hwid)) {
				return qtrue;
			}
			if ((cvars::bg_misc.ivalue & MISC_ADMINSONLY) &&
				xmod::g_sessions[clientNum]->getUserLevel() == 0) {
				xmod::clearClientAuthentication(clientNum);
				trap_DropClient(clientNum, "Only administrators can connect to this server at the moment.", 0);
				return qtrue;
			}

			Client& clientObject = g_clientObjects[clientNum];
			clientObject.authGuid = guid;
			clientObject.authHwid = hwid;
			clientObject.authenticated = true;
			clientObject.authWarningShown = false;
			xmod::saveClientAuthentication(clientNum);
            if (enforceLives && ent->client && ent->client->pers.connected == CON_CONNECTED)
                AddMaxLivesGUID(guid);

			G_LogPrintf("[Auth] Client %d (%s): authenticated successfully (GUID: %.8s..., level: %d)\n",
				clientNum, clientName, guid, connectedUsers[clientNum]->authLevel);

			// G_InitSessionData may have tried restoring XP with a PENDING GUID.
			if (G_XpSaveEnabled()) {
				clientObject.xpRestore();
			}
		} else {
			G_LogPrintf("[Auth] Client %d (%s): authentication FAILED - invalid format (GUID len=%d, HWID len=%d)\n",
				clientNum, clientName, (int)strlen(guid), (int)strlen(hwid));
		}
		return qtrue;
	}
	
	// Handle JXAC heartbeat command
	if (Q_stricmp(cmd, "jxac_heartbeat") == 0) {
		jxac::Server::handleHeartbeat(clientNum);
		return qtrue;
	}
	
	// Memory reports contain only a fixed rule ID or scan state, never raw memory.
	// The engine supplies the reporting client's slot; no target ID is accepted.
	if (Q_stricmp(cmd, "jxac_memory_hit") == 0 ||
		Q_stricmp(cmd, "jxac_memory_status") == 0) {
		if (trap_Argc() == 2) {
			char token[34]; // Expose oversized tokens instead of accepting a prefix.
			trap_Argv(1, token, sizeof(token));
			if (Q_stricmp(cmd, "jxac_memory_hit") == 0) {
				jxac::Server::handleMemoryHit(clientNum, token);
			} else {
				jxac::Server::handleMemoryStatus(clientNum, token);
			}
		}
		return qtrue;
	}

	// Handle JXAC module scan data
	if (Q_stricmp(cmd, "jxac_module_md5") == 0) {
		if (trap_Argc() == 4) {
			// One extra byte exposes oversized arguments instead of accepting
			// their truncated valid prefix. Slot identity comes from the engine.
			char md5[34], sha1[42], basename[256];
			trap_Argv(1, md5, sizeof(md5));
			trap_Argv(2, sha1, sizeof(sha1));
			trap_Argv(3, basename, sizeof(basename));
			jxac::Server::handleModuleMd5(clientNum, md5, sha1, basename);
		}
		return qtrue;
	}

	if (Q_stricmp(cmd, "jxac_module") == 0) {
		if (trap_Argc() != 3) return qtrue;
		char moduleName[256];
		char checksum[64];
		trap_Argv(1, moduleName, sizeof(moduleName));
		trap_Argv(2, checksum, sizeof(checksum));
		jxac::Server::checkModuleSignature(clientNum, moduleName, checksum);
		return qtrue;
	}
	
	// Handle JXAC module complete
	if (Q_stricmp(cmd, "jxac_module_complete") == 0) {
		// Silently handled - no action needed
		return qtrue;
	}

	// Capture failures accept only a fixed reason for this client's own request.
	if (Q_stricmp(cmd, "jxac_ss_failed") == 0) {
		if (trap_Argc() == 2) {
			char reason[16];
			trap_Argv(1, reason, sizeof(reason));
			jxac::Server::handleScreenshotFailed(clientNum, reason);
		}
		return qtrue;
	}

	// Handle JXAC screenshot complete
	if (Q_stricmp(cmd, "jxac_ss_complete") == 0) {
		jxac::Server::handleScreenshotComplete(clientNum);
		return qtrue;
	}
	
	// Handle JXAC screenshot data chunk
	if (Q_stricmp(cmd, "jxac_ss_data") == 0) {
		char chunkNumStr[16];
		char sizeStr[16];
		char hexData[1024];
		
		trap_Argv(1, chunkNumStr, sizeof(chunkNumStr));
		trap_Argv(2, sizeStr, sizeof(sizeStr));
		trap_Argv(3, hexData, sizeof(hexData));
		
		int chunkSize = atoi(sizeStr);
		
		// Validate chunk size
		if (chunkSize <= 0 || chunkSize > JXAC_CMD_DATA_CHUNK_SIZE) {
			return qtrue;
		}
		
		// Validate hex data length
		int hexLen = strlen(hexData);
		int expectedHexLen = chunkSize * 2;
		if (hexLen != expectedHexLen || hexLen % 2 != 0) {
			return qtrue;
		}
		
		// Convert hex to binary
		unsigned char binaryData[JXAC_CMD_DATA_CHUNK_SIZE];
		for (int i = 0; i < chunkSize; i++) {
			char hexByte[3] = { hexData[i*2], hexData[i*2+1], '\0' };
			unsigned int byte;
			if (sscanf(hexByte, "%02x", &byte) != 1) {
				return qtrue;
			}
			binaryData[i] = (unsigned char)byte;
		}
		
		jxac::Server::handleScreenshotData(clientNum, binaryData, chunkSize);
		return qtrue;
	}
	
    if (!Q_stricmp(cmd, "jxac_scan_result")) {
        if (trap_Argc() == 3) {
            char ticket[32], flag[32];
            trap_Argv(1, ticket, sizeof(ticket));
            trap_Argv(2, flag, sizeof(flag));
            if (!strcmp(flag, "0") || !strcmp(flag, "1"))
                jxac::Server::handleCheatCvarResponse(clientNum, ticket, flag[0] == '1');
        }
        return qtrue;
    }

	// Handle JXAC CVAR response
	if (Q_stricmp(cmd, "jxac_cvar_resp") == 0) {
		char cvarName[64];
		char cvarValue[256];
		trap_Argv(1, cvarName, sizeof(cvarName));
		trap_Argv(2, cvarValue, sizeof(cvarValue));
		jxac::Server::handleCvarResponse(clientNum, cvarName, cvarValue);
		return qtrue;
	}
	
	// Handle JXAC violation reports
	if (Q_stricmp(cmd, "jxac_violation") == 0) {
		if (trap_Argc() != 3) return qtrue;
		char violationType[64];
		char details[256];
		trap_Argv(1, violationType, sizeof(violationType));
		trap_Argv(2, details, sizeof(details));
		if (Q_stricmp(violationType, "gamehack") == 0) {
			if (cvar::objects::g_jxacCheckWallhack.ivalue && cvar::objects::g_jxacAntiTamper.ivalue)
				jxac::Server::reportGamehack(clientNum, details);
			return qtrue;
		}
		
		jxacViolationType_t type = JXAC_VIOLATION_TAMPER;
		if (Q_stricmp(violationType, "tamper") == 0) {
			type = JXAC_VIOLATION_TAMPER;
		}
		
		G_LogPrintf("[JXAC] Violation from client %d: %s - %s\n", clientNum, violationType, details);
		jxac::Server::reportViolation(clientNum, type, details);
		return qtrue;
	}

    const bool standaloneAck = !Q_stricmp(cmd, "ncsack");
    if (standaloneAck || (!Q_stricmp(cmd, "roundhud") && trap_Argc() == 3)) {
        if (clientNum >= 0 && clientNum < level.maxclients) {
            char epoch[24], sequence[24];
            trap_Argv(1, epoch, sizeof(epoch));
            trap_Argv(2, sequence, sizeof(sequence));
            auto &sync = level.ncsClient[clientNum];
            if (sync.supportsAck && sync.awaiting && atoi(epoch) == level.startTime &&
                atoi(sequence) == sync.awaiting) {
                sync.awaiting = 0;
            }
        }
        if (standaloneAck) return qtrue;
    }

	// Handle xmod_request command - client requests NCS/XCS resend
	// This is needed after vid_restart: the cgame module is reloaded and all
	// NCS/XCS data is lost, but the server doesn't call ClientBegin again.
	if (Q_stricmp(cmd, "xmod_request") == 0) {
		if (clientNum >= 0 && clientNum < MAX_CLIENTS) {
			// The renderer reloads cgame without a new engine ClientBegin.
			char value[24];
            trap_Argv(1, value, sizeof(value));
            const int requestId = trap_Argc() == 1 ? 0 :
                (trap_Argc() == 2 ? XmodNcsParseRequest(value) : -1);
            if (requestId < 0) return qtrue;
            auto &sync = level.ncsClient[clientNum];
            const bool fresh = XmodNcsNewRequest(requestId, sync.requestId);
            const bool legacy = requestId == 0 && !sync.requestId &&
                level.time >= sync.legacyRequestTime;
            if (fresh || legacy) {
                jxac::Server::clientBegin(clientNum, true);
                G_SendXmodCS(clientNum);
                sync.requestId = requestId;
                sync.legacyRequestTime = level.time + 2000;
                // A renderer reload may have discarded the previous ACK marker.
                sync.markerRetries = 0;
                sync.nextSendTime = level.time;
                sync.requestReplyTime = 0;
            }
            if (requestId > 0 && requestId == sync.requestId &&
                level.time >= sync.requestReplyTime) {
                sync.requestReplyTime = level.time + 1000;
                trap_SendServerCommand(clientNum, va("xmod_sync_started %d", requestId));
            }
		}
		return qtrue;
	}

	// Handle old "auth" command (legacy MAC/version check) - silently ignore
	// This command is sent by CG_Authenticate() and is no longer needed
	// We handle it here to prevent "unknown cmd auth" warnings
	if (Q_stricmp(cmd, "auth") == 0) {
		// Silently handled - legacy command, no longer needed
		return qtrue;
	}

	return qfalse; // Command not handled, continue normal processing
}

///////////////////////////////////////////////////////////////////////////////

} // namespace xmod
