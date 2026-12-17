# NCS command transport

Xmod sends model, sound, shader, skin and objective configuration through deferred `ncs` commands in `src/game/g_xmod.cpp`. The engine stores these together with other reliable commands in a finite queue. A command cycled out error concerns queue history. It differs from an individual command exceeding the engine byte limit.

## Findings and changes

- Weapon (`xcs`) and resource (`ncs`) synchronization now share one acknowledged window of at most four data commands. Each command remains within 1022 bytes, so this traffic contributes at most 4088 data bytes plus the ACK marker per window. XCS pauses while the marker is outstanding; chat, objectives and other gameplay messages are unchanged. Clients without ACK support receive one data command per 100 ms.

- `G_NcsSetConfigstring` previously accepted 1023-byte values. An index, quotes and command name made the resulting command too long. Values now must fit a complete 1022-byte command and may not contain quotes or line breaks. Rejected updates preserve the previous usable value and report the entry index without printing its contents.
- `xmod_request` previously restarted the transfer for any ID different from the last ID. The handler now parses IDs strictly and uses the existing 30-bit sequence space to ignore older requests, including across sequence wrap. Duplicate confirmation replies are limited to one per second. Legacy requests without IDs are limited to one restart per two seconds.
- An outstanding resource block previously repeated its marker indefinitely. Each block now sends its initial marker and at most two retries. Resources remain pending until the matching map epoch and block sequence are acknowledged.
- The client independently retries each received marker ACK at most three times, two seconds apart. This runs for spectators and with the round statistics HUD disabled. A new renderer synchronization request re-enables marker recovery for an outstanding block.
- The resource sender reserves a command slot for the block marker within its existing per-frame budget. Changes made while awaiting an ACK continue to coalesce to their latest value.

The implementation changes only resource synchronization and its acknowledgements. Chat, objective notices, configstring broadcasts and other reliable messages retain their existing send paths.

## Verification

The `ncs_transport` CTest target exercises the production setter, sender and request handler through a syscall fixture. Cases cover exact byte boundaries for different indices, invalid quoting, stale and malformed requests, sequence wrap, bounded duplicate confirmations, 100 large resources, a 500-second missing-ACK interval, incorrect ACKs, pending changes, successful recovery and disconnect cleanup. Client ACK timer checks cover 5, 20, 125 and 250 FPS and clock wrap.

Windows targets are built with `cmake --build build/msvc-x86 --config Release --target game cgame ncs_transport_test` and the corresponding `msvc-x64` directory. Run `ctest --test-dir build/msvc-x86 -C Release -R ncs_transport --output-on-failure` and the corresponding x64 command.

Additional local Oasis checks exercise joining and `vid_restart` in Classic and Modern with the round HUD disabled, reject an older request ID after each synchronization, and confirm ordinary chat delivery. Local evidence remains outside Git under `build/crashfix-205` in the main worktree.

## Limits and rollout

Following explicit authorization, ItalyFP3 was tested on Windows x86 and x64 with Dedicated 2, one client and 63 bots. All 16 cases passed with the existing ETGAME setting `sv_floodProtect 0`. Each architecture and UI style covered joining, two map restarts and a renderer restart. Chat probes arrived, and no reliable command overflow or heartbeat timeout was observed. Commandmap screenshot samples after restarts show icons without missing-texture placeholders. This does not verify every objective model at close range.

Before the mod flood policy was introduced, an additional test with `sv_floodProtect 1` failed after the first map restart on both architectures. The unchanged engine rejected NCS ACKs and the chat probe, with 29 and 33 ignored ACKs respectively.

Xmod now reserves the engine filter as read-only `0` and enables its own player-message protection by default. `g_floodProtect`, `g_floodThreshold` and `g_floodWait` control that protection. Internal NCS and JXAC replies retain their own validation and transfer limits instead of passing through the player-message gate. Votes and fireteam requests share the message budget. Rejected traffic produces at most one flood notice per second.

The corrected policy passed another 16 ItalyFP3 cases on Windows x86/x64 in Classic and Modern with one client and 63 bots. Each six-message burst delivered exactly one message under the default 1000 ms interval. Subsequent ordinary chat arrived. No NCS ACK was rejected by the engine, and attempts to enable the engine filter again were ineffective. No reliable overflow, NCS buffer overflow or heartbeat timeout was observed. Evidence is stored in `Floodschutz-196.json` and `Floodschutz-196.md` under the main worktree's local QA directory.

These tests do not establish which producer caused the originally reported queue overflow. Local evidence is recorded in `ItalyFP3-Test-195.json` and `ItalyFP3-Floodschutz-195.json` under the main worktree's `build/crashfix-205` directory.

The mod API does not expose the engine reliable queue occupancy. Other producers can still overflow that queue. Clients without the NCS acknowledgement capability use the existing paced fallback. If all bounded ACK attempts are discarded, the sender keeps resources pending instead of emitting indefinitely. A valid new synchronization request restarts recovery.

Deploy matched server and client mod DLLs after review. Keep the existing binaries and PK3 for rollback. Existing running ETGAME processes are not overwritten by these isolated checks.
