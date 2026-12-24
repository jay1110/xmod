# HUD editor foundation (H0/H1)

Status: H0/H1 foundation, H2 rendering adapters, H3 profile storage and H4 editor implementation are present. For current controls and profile formats see the [HUD editor guide](HUD_EDITOR.md).

## Compatibility contract

- `cg_althud` 0/1 selects the arrangement; `cg_uiStyle` selects Classic/Courier or Modern/Barlow independently. Existing dedicated meter fonts remain unchanged.
- H1 adds no server commands, NCS payloads, engine syscalls or profile writes. The first edit of a protected preset creates a saved copy. Save persists subsequent edits. JXAC, existing bindings, message buffers and visibility gates remain authoritative.
- No Legacy implementation was copied: this foundation is Xmod-owned code using the existing renderer coordinate contract.
- Default rectangles remain authoritative during H1. Three initial adapters share their measured draw rectangles with hit testing: ping, spawn shield and round statistics. Registry entries alone do not make a component editable.

## Complete logical HUD inventory

The table groups related primitives (for example equipment icons and feed rows) rather than counting individual draw calls. Each stable ID has an owner and fixed layer. A listed cvar is the principal gate, not a replacement for inherited game-state/permission checks.

| Stable ID | Owner | Main cvar | Kind | Layer |
|---|---|---|---|---|
| `objective_markers` | `cg_draw.cpp:CG_DrawObjectiveIndicators` | `cg_drawObjectiveIndicators` | Icon | World |
| `compass` | `cg_draw.cpp:CG_DrawNewCompass` | `cg_drawCompass` | Panel | Hud |
| `health_bar` | `cg_draw.cpp:CG_DrawPlayerHealthBar` | `cg_draw2D` | Bar | Hud |
| `stamina_bar` | `cg_draw.cpp:CG_DrawStaminaBar` | `cg_draw2D` | Bar | Hud |
| `breath_bar` | `cg_draw.cpp:CG_DrawBreathBar` | `cg_draw2D` | Bar | Hud |
| `charge_bar` | `cg_draw.cpp:CG_DrawWeapRecharge` | `cg_draw2D` | Bar | Hud |
| `weapon_heat` | `cg_newDraw.cpp:CG_DrawWeapHeat` | `cg_draw2D` | Bar | Hud |
| `health` | `cg_draw.cpp:CG_DrawPlayerStats` | `cg_draw2D` | Text | Hud |
| `xp` | `cg_draw.cpp:CG_DrawPlayerStats` | `cg_draw2D` | Text | Hud |
| `powerups` | `cg_draw.cpp:CG_DrawPlayerStats` | `cg_draw2D` | Icon | Hud |
| `skills` | `cg_draw.cpp:CG_DrawSkillBar` | `cg_draw2D` | Panel | Hud |
| `equipment` | `cg_draw.cpp:CG_DrawPlayerEquipment` | `cg_draw2D` | Icon | Hud |
| `weapon_icon` | `cg_draw.cpp:CG_DrawPlayerStatus` | `cg_draw2D` | Icon | Hud |
| `ammo` | `cg_draw.cpp:CG_DrawPlayerStats` | `cg_draw2D` | Text | Hud |
| `objective_status` | `cg_draw.cpp:CG_DrawObjectiveStatus` | `` | Icon | Hud |
| `lives` | `cg_draw.cpp:CG_DrawLivesLeft` | `` | Icon | Hud |
| `fireteam` | `cg_fireteamoverlay.cpp:CG_DrawFireTeamOverlay` | `cg_drawFireteamOverlay` | Panel | Hud |
| `timer` | `cg_draw.cpp:CG_DrawTimer` | `cg_drawRoundTimer` | Text | Hud |
| `clock` | `cg_draw.cpp:CG_DrawClock` | `cg_drawClock` | Text | Hud |
| `speed` | `cg_draw.cpp:CG_DrawSpeed` | `cg_drawSpeed` | Text | Hud |
| `fps` | `cg_draw.cpp:CG_DrawFPS` | `cg_drawFPS` | Text | Hud |
| `snapshot` | `cg_draw.cpp:CG_DrawSnapshot` | `cg_drawSnapshot` | Text | Hud |
| `ping` | `cg_draw.cpp:CG_DrawPing` | `cg_drawPing` | Text | Hud |
| `spawn_shield` | `cg_draw.cpp:CG_DrawUpperRight` | `cg_drawSpawnShieldTimer` | Panel | Hud |
| `lagometer` | `cg_draw.cpp:CG_DrawLagometer` | `cg_lagometer` | Panel | Hud |
| `round_stats` | `cg_draw.cpp:CG_DrawRoundStats` | `cg_drawRoundStats` | Panel | Hud |
| `disconnect` | `cg_draw.cpp:CG_DrawDisconnect` | `` | Icon | Hud |
| `chat` | `cg_draw.cpp:CG_DrawTeamInfo` | `cg_teamChatHeight` | Feed | Hud |
| `notify` | `cg_draw.cpp:CG_DrawNotify` | `con_notifytime` | Feed | Hud |
| `killfeed` | `cg_popupmessages.cpp:CG_DrawPMItems` | `cg_numPopups` | Feed | Hud |
| `pickup_feed` | `cg_popupmessages.cpp:CG_DrawPMItemsBig` | `` | Feed | Hud |
| `spree` | `cg_draw.cpp:CG_DrawKillSpreeMessages` | `` | Feed | Hud |
| `kill_notification` | `cg_draw.cpp:CG_DrawKillNotifications` | `` | Feed | Hud |
| `vote` | `cg_draw.cpp:CG_DrawVote` | `` | Text | Hud |
| `spectator` | `cg_draw.cpp:CG_DrawSpectator` | `` | Text | Hud |
| `spectator_hint` | `cg_draw.cpp:CG_DrawSpectatorMessage` | `` | Text | Hud |
| `follow` | `cg_draw.cpp:CG_DrawFollow` | `` | Text | Hud |
| `limbo_hint` | `cg_draw.cpp:CG_DrawLimboMessage` | `` | Text | Hud |
| `warmup` | `cg_draw.cpp:CG_DrawWarmup` | `` | Text | Hud |
| `crosshair` | `cg_draw.cpp:CG_DrawCrosshair` | `cg_drawCrosshair` | Icon | Hud |
| `crosshair_name` | `cg_draw.cpp:CG_DrawCrosshairNames` | `cg_drawCrosshairNames` | Text | Hud |
| `crosshair_bar` | `cg_draw.cpp:CG_DrawCrosshairNames` | `cg_drawCrosshairNames` | Bar | Hud |
| `cursor_hint` | `cg_newDraw.cpp:CG_DrawCursorhint` | `cg_cursorHints` | Panel | Hud |
| `weapon_stability` | `cg_newDraw.cpp:CG_DrawWeapStability` | `` | Bar | Hud |
| `no_shoot` | `cg_draw.cpp:CG_DrawNoShootIcon` | `` | Icon | Hud |
| `center` | `cg_draw.cpp:CG_DrawCenterString` | `` | Text | Hud |
| `priority_center` | `cg_draw.cpp:CG_DrawBCenterString` | `` | Text | Hud |
| `artillery_hint` | `cg_draw.cpp:CG_DrawArtilleryHint` | `` | Text | Hud |
| `objective_text` | `cg_draw.cpp:CG_DrawObjectiveInfo` | `` | Text | Hud |
| `banner` | `cg_draw.cpp:CG_DrawBCenterString` | `` | Text | Hud |
| `demo` | `cg_draw.cpp:CG_DrawDemoRecording` | `` | Panel | Overlay |
| `multiview` | `cg_multiview.cpp:CG_mvDraw` | `` | Panel | Overlay |
| `missile_camera` | `cg_draw.cpp:CG_DrawMissileCamera` | `` | Panel | Overlay |
| `shoutcaster` | `cg_draw.cpp:CG_ShoutcasterItems` | `` | Panel | Hud |
| `deathmatch` | `cg_deathmatch.cpp:CG_DrawDeathmatchHUD` | `` | Panel | Hud |
| `wounded_names` | `cg_draw.cpp:CG_DrawWoundedNames` | `` | Text | World |
| `stats_debug` | `cg_draw.cpp:CG_DrawStatsDebug` | `` | Text | Overlay |

## Geometry and state baseline

Virtual height is 480. Virtual width is max(640, 480 × pixelWidth/pixelHeight), matching `CG_AdjustFrom640` including narrower windows. Screen-to-pixel and pixel-to-screen transformations are inverses; hit tests use the same transform and half-open rectangle boundaries. No font or per-glyph rounding changes.

| Group | Existing default geometry / dependencies |
|---|---|
| Right meters | Begin at y=140. Timer, clock, speed, FPS, snapshot and ping consume 16 units each only when drawn. Measured text width +5; box height 14. Timer additionally needs a playable match/time string. Automap expansion can hide the stack. |
| Spawn shield | Immediately after ping/last enabled meter; width = shield icon 20 + measured time width +9, height 22, next row advance 26. Requires enabled cvar, active invulnerability, living team context and no limbo. |
| Round statistics | Measured maximum label/value row +6 padding; five rows of pitch 9, existing RIGHT_STATS_HEIGHT. x = UPPERRIGHT_X+3-width; y=max(332,rightHudBottom+2,lagometerBottom+4 when drawn). Permission comes from existing imws2 server info; follow/respawn rules remain authoritative. |
| Lagometer | Existing CG_RightLagometerRect dynamically clears the right meter stack and reserves the round-statistics panel. Hidden on a local server or when disabled; disconnect warning has a separate path. |
| Weapon/ammo | Weapon box right-82, y=432, 60×24; ammo right-22, baseline 470, measured hudAmmoFont width. Existing akimbo/reserve and non-ammo rules remain intact. |
| Classic status | Health bar (24,388,12,72), stamina/breath (4,388,12,72). Skill/XP layout remains defined by existing SKILLS/SKILL constants. No face. Chat x=100, baseline 478. |
| Alternate status | Existing alternative layout; right-side HP/XP and equipment stay measured. Chat x=155, baseline 478. Binocular/helmet/flak icons retain gameplay availability gates. |
| Killfeed | x=4; normal y=356, small-icon y=360; rows ascend by icon size+2. Classic Courier scale .18, Modern Barlow .20, existing aspect correction and shadow. |
| Follow / hints / crosshair | Existing font-aware measured centering and state gates in CG_DrawFollow, CG_DrawSpectatorMessage, CG_DrawLimboMessage and CG_DrawCrosshairNames. Their independent text/bar primitives remain in the H2 migration queue. |
| Fireteam / feeds / transient text | Content and visibility are controlled by existing fireteam membership, server messages, fading timers, demo and spectator state. Source owner functions in the registry remain the default geometry authority until H2. |

`cg_draw2D=0`, intermission, speaker editor, camera mode, scoreboard visibility, paused state, team/alive/follow/limbo and automap conditions are applied by the existing draw pipeline before adapters. A component profile must not bypass those conditions. Round statistics issue their pre-existing bounded request; H1 introduces none.

## Explicit exclusions and composite paths

- Scoreboard/intermission, connect/load screen, limbo and UI menus: separate adaptive views, not free-position components in H1.
- Fixed full-screen fade/flash/zoom blends, binoc/scope/mortar reticles and the general mouse cursor: preserve renderer/aim semantics; no arbitrary parent or z-order edits.
- CG_DrawOverlays (cg_info.cpp), CG_windowDraw (cg_window.cpp), fireteam quick menu and speaker editor: modal/debug/window frameworks, preserve their own input and bounds. Multiview/demo elements are represented as composite registry groups.
- CG_Draw2D2 is inside #if 0; removed classic portrait and watermark are not resurrected by the registry.
- World indicators and wounded-world names stay in the World group. HUD and Overlay groups have fixed order; layouts cannot promote World indicators above HUD.

## H1 layout API

`hud_layout.h/.cpp` provides a renderer-independent model. `hud_components.cpp` registers stable IDs and owners. The existing GNU wildcard source list also supplies the new files to Windows CMake.

- Nine self/target anchors, screen or indexed component parent; no persistent raw pointers.
- Content-sized or fixed boxes, minimum/maximum dimensions, finite coordinates, bounded gaps.
- A configured parent stack collapses invisible rows. Detach resolves to a screen anchor and removes the stack dependency.
- Configure validates a complete candidate before replacing the current valid model. Self references, cycles, out-of-range parents, depth >16 and cross-layer parents are rejected.
- Resolution changes use Reset and reload the placement model. Measure only invalidates cached results when content size/visibility changes; repeated Resolve does not recalculate. Configuration changes conservatively invalidate the cache.
- Runtime BeginFrame clears drawn-state flags, so invisible or disconnected elements cannot retain stale clickable rectangles. RecordDraw returns the original rectangle during H1.
- Local `hudlayout_report` prints the active style/layout and rectangles actually painted in the last frame, plus a center-point hit-test result. It does not write files or contact the server.

## Historical H1 implementation boundary

H2 must migrate remaining adapters and attach the validated model to profile-driven positions. H3 adds explicit load/save and compatibility handling. H4 adds the interactive editor and input lifecycle. This describes the H1 baseline. The subsequent editor implementation is documented in [HUD editor](HUD_EDITOR.md).

Live screenshots, test harnesses and verification reports stay outside version control.
