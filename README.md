<img alt="matchmaking_won2cs" src="assets/logo.png" width="460">

# matchmaking_won2cs

Matchmaking / PUG / Mix plugin for Counter-Strike 1.6 down to CS Beta 6.1.

Author: triple

Players join CT or T, type `rdy`, and the plugin runs the match without an admin.

## Features

- Modes 1v1 to 5v5, map voting, optional knife round and side vote
- MR12 or MR15 regulation (configurable via `mm_maxrounds` or warmup `mr` vote) with MR3 overtimes, side switch without round restart (score and frags are kept, money and equipment are reset to the start values of the new half)
- Tactical timeouts, match cancel vote, votekick for teammates
- Disconnected players can rejoin within 50 seconds into their slot and keep their money
- Late joiners can only spectate a running match, or in bot matches pick T or CT to take over a bot slot
- CS 1.6 bomb behaviour in CS 1.5 (round clock stops after bomb plant), automatically skipped on CS 1.6 where the engine handles it natively
- Optional YaPB bots fill teams or replace disconnected players
- FACEIT-style damage report after each round
- Match log with optional end-of-match K/D/ADR result screen

## Requirements

- HLDS 3.1.1.1, ReHLDS, or reHLDSWON
- Counter-Strike 1.6, 1.5, 1.4, 1.3, 1.1, 1.0, Beta 7.1, or Beta 6.1
- Metamod-r or Metamod-P (or [csbeta61-metamod-amxx](https://github.com/triple030/csbeta61-metamod-amxx) for CS Beta 6.1)
- AMX Mod X 1.8.1+ or 1.10 with modules: `cstrike`, `csx`, `engine`, `fakemeta`, `fun`, `hamsandwich`
- YaPB 4.x (optional, only for `mm_yapb 1`)

### Tested CS versions and addon stacks

| CS version | Addon stack | Notes |
| --- | --- | --- |
| CS 1.6 | Metamod-r 1.3 + AMX Mod X 1.10 (or 1.8.1) | Native bomb clock auto-detected |
| CS 1.5, CS 1.4 | Metamod-r 1.3 + AMX Mod X 1.8.1 | Stock Linux `cstrike_amxx_i386.so` crashes on `UseBotArgs`, apply the 1-byte patch below or use `docker-rehldswon` |
| CS 1.3, CS 1.1, CS 1.0, CS Beta 7.1 | Metamod-r 1.3 + AMX Mod X 1.8.1 + `hamdata.ini` `base 0x88` + custom shifted-offset `cstrike` module | Player private-data offsets are shifted `-28` bytes vs CS 1.5/1.6. Missing `mp_buytime` / `mp_startmoney` and `TextMsg` round events are handled automatically |
| CS Beta 6.1 | Half-Life 1.0.x.x engine (`hl10-mods`) + [csbeta61-metamod-amxx](https://github.com/triple030/csbeta61-metamod-amxx) (`metamod-sdk10` + `amxx61`) | Freeze clamp (`<= 15 s`), whole-minute `mp_roundtime`, and `mp_chasecam` handled automatically |

CS 1.6, CS 1.5, and CS 1.4 run on Metamod-r and AMX Mod X releases (with the 1-byte Linux module patch below for CS 1.5 and 1.4). Older versions need custom addon builds because of game DLL differences:

- CS 1.3, 1.1, 1.0, and Beta 7.1 have player private-data offsets shifted by `-28` bytes compared to CS 1.5/1.6. AMX Mod X 1.8.1 loads after setting `base 0x88` in `addons/amxmodx/configs/hamdata.ini` for `hamsandwich` and replacing `cstrike_amxx_i386.so` with a build compiled for those shifted offsets.
- CS Beta 6.1 uses the Half-Life 1.0.x.x game DLL ABI, so Metamod-r and AMX Mod X 1.8.1 cannot load on it. It requires a Half-Life 1.0.x.x engine build together with [csbeta61-metamod-amxx](https://github.com/triple030/csbeta61-metamod-amxx) (`metamod-sdk10` and `amxx61`), which exposes `amx_layer61` so the plugin enables its Beta 6.1 workarounds automatically.

## Install

1. Copy `addons/amxmodx/plugins/matchmaking_won2cs.amxx` and the `addons/amxmodx/configs/matchmaking_won2cs/` directory into your `cstrike/` mod directory. The writable `data/matchmaking_won2cs/` and `logs/matchmaking_won2cs/` directories are created on first load.
2. Add `matchmaking_won2cs.amxx` to `addons/amxmodx/configs/plugins.ini`.
3. Enable the required modules in `addons/amxmodx/configs/modules.ini`:

```ini
cstrike
csx
engine
fakemeta
fun
hamsandwich
```

4. Optional: for bot matches (`mm_yapb 1`), install YaPB 4.x as a Metamod plugin. The optional `yapb_amxx` module enables the `a` / `b` bombsite call commands and Radio "Follow me", and the plugin loads without it.

### Compiling from source

The precompiled `addons/amxmodx/plugins/matchmaking_won2cs.amxx` is built with AMX Mod X 1.8.1 `amxxpc`. One binary compiled with 1.8.1 loads on both AMX Mod X 1.8.1 and AMX Mod X 1.10 (a binary compiled with 1.10 will not load on 1.8.1).

To rebuild from `addons/amxmodx/scripting/matchmaking_won2cs.sma` (which includes `matchmaking/mm_*.inc` relative to the scripting directory) using AMX Mod X 1.8.1 `amxxpc` inside `addons/amxmodx/scripting/`:

```bash
./amxxpc matchmaking_won2cs.sma -o../plugins/matchmaking_won2cs.amxx
```

No extra include files (such as `yapb.inc`) or extra `-i` flags are needed to compile.

### CS 1.5 / 1.4 Linux `cstrike_amxx_i386.so` crash fix

Stock AMX Mod X 1.8.1.3746 `cstrike_amxx_i386.so` (from `amxmodx-1.8.1-cstrike.tar.gz`) crashes on CS 1.5 and CS 1.4 Linux (`cs_i386.so`) with a NULL pointer dereference in its CS 1.6/CZ `UseBotArgs` `ClientCommand` detour.

`docker-rehldswon` applies this fix automatically. On bare-metal Linux servers, verify the stock SHA256 and patch 1 byte (`0xC3`, x86 `ret`) at file offset `0x8720` (`34592`):

- Pre-patch SHA256: `688509cbfebbf5ad42f6e07e69aad945a9abc58af3c7f97ba50c13c3db01b452`
- Post-patch SHA256: `c2fa58fbb8a57063874a85aa75982e4751ab38433601da30a61896ebfbfff4fd`

Run from the `cstrike/` directory:

```bash
python3 -c '
with open("addons/amxmodx/modules/cstrike_amxx_i386.so", "r+b") as f:
    f.seek(0x8720)
    f.write(b"\xc3")
'
```

Verify with `sha256sum addons/amxmodx/modules/cstrike_amxx_i386.so` before and after patching.

## Commands

Player chat commands:

```text
rdy | mode | mr | votemap | vote | timeout | cancel | cancelvote | votekick [name] | spec | bots | mmdebug
```

With `mm_chat_vote 1` (default), players can also vote in chat (`1`-`9`, `0` to abstain, `yes`/`no`) while a vote is open, or run `votekick <name>` directly. `mmdebug` requires admin flag `h`.

Bot match chat commands:

```text
a / b | eco | drop [weapon] | drop bomb | botskill [0-4]
```

Radio "Follow me" also makes all bots on your side follow you when `yapb_amxx` is loaded.

Admin console commands:

```text
amx_mm_team | amx_mm_clearteams | amx_mm_status | amx_mm_next | amx_mm_endround | amx_mm_sites | amx_mm_selftest | amx_mm_debug
```

Admin commands use standard AMX Mod X access flags from `users.ini`: flag `h` for most commands, flag `l` for `amx_mm_endround` and `amx_mm_selftest`. Server console and rcon can run all of them.

## Bomb clock behaviour (CS 1.5 vs CS 1.6)

CS 1.5 reads `mp_roundtime` only at round start and a planted bomb does not stop the round clock, so at 0:00 CTs win even with the bomb planted. With `mm_bomb_clock 1` on CS 1.5:

- The server sets a longer internal `mp_roundtime` (visible round time + `mp_c4timer` + 2 s + one timeout reserve).
- The plugin sends its own round clock and hides it after a bomb plant, showing a flashing C4 icon instead.
- A late plant can still explode or be defused before the internal timer runs out.
- When the visible round time runs out without a plant or elimination, the losing side is temporarily flagged dead for one frame while a helper client connects and leaves to trigger the game's win check without killing anyone. Frags, deaths and equipment stay intact. This requires one free server slot.

Setting `mm_bomb_clock 0` disables this on CS 1.5 and plays plain CS 1.5 rules.

On CS 1.6 the engine stops the round clock natively on bomb plant. The plugin auto-detects CS 1.6 and leaves `mp_roundtime` at its normal match length.

## Configuration

Settings live in `addons/amxmodx/configs/matchmaking_won2cs/matchmaking_won2cs.cfg` (every cvar is documented there). Game cvars per phase live in `addons/amxmodx/configs/matchmaking_won2cs/profiles/`.

```cfg
mm_maxrounds 24
mm_ready_seconds 120
mm_timeout_seconds 30
mm_timeouts_per_team 3
mm_warmup_money 16000
mm_overtime_money 10000
mm_client_timeout_seconds 300
mm_client_rates 0
mm_hltv_ip ""
mm_damage_report 1
mm_vote_cooldown 15
mm_chat_vote 1
mm_map_tie_policy current
mm_map_no_vote_policy current
mm_roster_restore 1
mm_result_screen 0
mm_warmup_restart 0
mm_bomb_clock 1
mm_bomb_icon 1
mm_ready_hud 0
mm_ready_scoreboard 0
mm_yapb 0
mm_yapb_difficulty 1
mm_yapb_adaptive 1
mm_test_mode 0
mm_debug 0
```

## Changelog

- 0.8.1: Warmup `mr` vote (MR12 / MR15), older Counter-Strike compatibility (CS 1.4, 1.3, 1.1, 1.0, Beta 7.1, Beta 6.1) in the same source and precompiled AMX Mod X 1.8.1 `.amxx`, optional version-dependent cvars via `cvar_exists()` with `mp_chasecam` fallback, software buy-time window when `mp_buytime` is absent, post-restart start money when `mp_startmoney` is absent, Beta 7.1 / CS 1.0 `TextMsg` + `cs71_round_start()` round/win/bomb/restart handling, freeze clamp (`<= 15 s`) and whole-minute `mp_roundtime` on Beta 6.1 / 7.1 / CS 1.0, `cs_set_user_bpammo` side-switch ammo, SDK10 fire-button clearing in `OnPlayerPreThinkPost`, and `yb_csdm_mode 3` enforcement. Bug fixes for vote menu keys after a closed team menu, reconnect money after side switches and the knife round, the `Round_Draw` / `Target_Bombed` log hooks, and armed timeouts during a side switch (full list in `CHANGELOG.txt`).
- 0.8.0: CS 1.6 + AMX Mod X 1.10 + reHLDSWON compatibility, CS 1.6 auto-detection for bomb clock, HLTV ready-restart fix, VGUI `jointeam` bot takeover and warmup spectate fix, C4 preservation on `strip_user_weapons`, FAMAS/Galil/shield support, knife-round buy alias blocking + `CS_OnBuyAttempt`, warmup `mp_roundtime 9` and `mp_buytime` clamp handling, removed hardcoded `sv_lan` check, stable auth ID preference with IP fallback, `mm_maxrounds`, `mm_chat_vote`, `MAX_MAPS 256`, side-switch model fix, replaced deprecated file natives.
- 0.7.2: Fun map profile (`fy_*`, `aim_*`) with 0s freeze time, 5s score line visibility, map pool cleanup.
- 0.7.1: First public release.

## License

GNU General Public License v3.0. See `LICENSE`.

Open disclaimer: this script has been co-written with the assistance of an LLM.
