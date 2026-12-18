/*
 * matchmaking_won2cs - pickup / matchmaking plugin for Counter-Strike 1.6 down to CS Beta 6.1
 * Author: triple
 *
 * Runs a complete match on a dedicated Counter-Strike server without an admin:
 *   warmup -> ready check -> (optional knife round + side vote) -> MR12/MR15 match -> MR3 overtimes -> result -> warmup
 * Modes 1v1 .. 5v5 (chat "mode"), match length MR12/MR15 (chat "mr"), map vote ("votemap"), tactical timeouts,
 * halftime / overtime side switch without round restarts, reconnect grace (50 s), stats in the match log.
 * Optional: YaPB bots fill the teams (mm_yapb 1) so matches can be played/tested with bots.
 *
 * Requirements: HLDS 3.1.1.1 / ReHLDS / reHLDSWON, CS 1.6 / 1.5 / 1.4 / 1.3 / 1.1 / 1.0 / Beta 7.1 / Beta 6.1,
 * Metamod-r / Metamod-P / metamod-sdk10, AMX Mod X 1.8.1+ or 1.10 with cstrike, csx, engine, fakemeta, fun, hamsandwich.
 * Optional: YaPB 4.x as metamod plugin (only needed for mm_yapb 1). The yapb_amxx module
 * additionally enables the bombsite calls ("a" / "b") and Radio "Follow me". The plugin loads without the module.
 *
 * Files (relative to the mod dir):
 *   addons/amxmodx/configs/matchmaking_won2cs/matchmaking_won2cs.cfg  settings (all cvars, documented)
 *   addons/amxmodx/configs/matchmaking_won2cs/maps.txt                map vote pool
 *   addons/amxmodx/configs/matchmaking_won2cs/bombsites.txt           optional A/B bombsite swap list
 *   addons/amxmodx/configs/matchmaking_won2cs/profiles/<phase>.cfg    game cvars per phase
 *   addons/amxmodx/data/matchmaking_won2cs/                           mode, mr + map-change roster (writable)
 *   addons/amxmodx/logs/matchmaking_won2cs/matches.log                match log (writable)
 *
 * Chat commands: rdy, mode, mr, votemap, vote, timeout, cancel, votekick, spec, bots, botskill <0-4>, mmdebug
 *   bot mode only: a / b (bots of your side go to that bombsite, needs yapb_amxx), eco (bots of your side
 *   save), drop [weapon] (a bot gives / buys you a weapon)
 * Admin commands: amx_mm_team, amx_mm_clearteams, amx_mm_status, amx_mm_debug, amx_mm_next, amx_mm_selftest,
 *   amx_mm_sites, amx_mm_endround
 *
 * Version specifics handled automatically: optional cvars via cvar_exists(), mp_chasecam fallback,
 * software buy-time window when mp_buytime is absent, post-restart start money when mp_startmoney is absent,
 * CS Beta 7.1 / CS 1.0 TextMsg round/win/bomb/restart parsing + cs71_round_start() forward,
 * CS Beta 6.1 / 7.1 / 1.0 freeze clamp (<= 15 s) and whole-minute roundtime, and native CS 1.6 bomb clock detection.
 */
#include <amxmodx>
#include <amxmisc>
#include <cstrike>
#include <csx>
#include <engine>
#include <fakemeta>
#include <fun>
#include <hamsandwich>

// yapb_amxx natives (optional module): declared here so the plugin compiles without yapb.inc; the native
// filter lets the plugin load when the module is missing, g_yapbApi tells whether they can be called.
native yb_set_bot_goal_origin(index, const Float:origin[3]);

#pragma semicolon 1
// WarmupRosterHud alone needs ~6 KB of locals; the default 16 KB stack/heap is too tight.
#pragma dynamic 8192 // cells = 32 KB

#include "matchmaking/mm_state.inc"
#include "matchmaking/mm_util.inc"
#include "matchmaking/mm_profiles.inc"
#include "matchmaking/mm_hud.inc"
#include "matchmaking/mm_bots.inc"
#include "matchmaking/mm_votes.inc"
#include "matchmaking/mm_roster.inc"
#include "matchmaking/mm_match.inc"
#include "matchmaking/mm_flow.inc"
#include "matchmaking/mm_admin_legacy.inc"

public plugin_init()
{
	register_plugin(PLUGIN_NAME, PLUGIN_VERSION, PLUGIN_AUTHOR);
	DetectEngineCaps();
	// Runtime dirs must exist and be writable by the HLDS user (mode, map-change roster, match log).
	if (!dir_exists("addons/amxmodx/data/matchmaking_won2cs")) mkdir("addons/amxmodx/data/matchmaking_won2cs");
	if (!dir_exists("addons/amxmodx/logs/matchmaking_won2cs")) mkdir("addons/amxmodx/logs/matchmaking_won2cs");

	// Settings: all documented in configs/matchmaking_won2cs/matchmaking_won2cs.cfg (read once per map).
	register_cvar("mm_ready_seconds", "120");
	register_cvar("mm_timeout_seconds", "30");
	register_cvar("mm_client_timeout_seconds", "300");
	register_cvar("mm_timeouts_per_team", "3");
	register_cvar("mm_warmup_money", "16000");
	register_cvar("mm_overtime_money", "10000");
	register_cvar("mm_hltv_ip", "");
	register_cvar("mm_map_tie_policy", "current");
	register_cvar("mm_map_no_vote_policy", "current");
	register_cvar("mm_test_mode", "0");
	register_cvar("mm_yapb", "0");
	register_cvar("mm_yapb_difficulty", "1");
	register_cvar("mm_vote_cooldown", "15");
	register_cvar("mm_yapb_adaptive", "1");
	register_cvar("mm_debug", "0");
	register_cvar("mm_bomb_clock", "1");
	register_cvar("mm_damage_report", "1");
	register_cvar("mm_bomb_icon", "1");
	register_cvar("mm_client_rates", "0");
	register_cvar("mm_roster_restore", "1");
	register_cvar("mm_ready_hud", "0");
	register_cvar("mm_result_screen", "0");
	register_cvar("mm_warmup_restart", "0");
	register_cvar("mm_ready_scoreboard", "0");
	register_cvar("mm_maxrounds", "24");
	register_cvar("mm_chat_vote", "1");

	register_clcmd("say", "CmdSay");
	register_clcmd("say_team", "CmdSay");
	register_clcmd("cancelvote", "CmdCancelVoteCommand");
	register_clcmd("cancel", "CmdCancelVoteCommand");
	register_clcmd("jointeam", "CmdJoinTeam");
	register_clcmd("chooseteam", "CmdChooseTeam");
	register_clcmd("menuselect", "CmdMenuSelect");
	register_clcmd("spectate", "CmdJoinTeam");
	register_clcmd("joinclass", "CmdJoinTeam");
	register_clcmd("buy", "CmdBlockBuy");
	register_clcmd("buyequip", "CmdBlockBuy");
	register_clcmd("autobuy", "CmdBlockBuy");
	register_clcmd("rebuy", "CmdBlockBuy");
	register_clcmd("cl_autobuy", "CmdBlockBuy");
	register_clcmd("cl_rebuy", "CmdBlockBuy");
	register_clcmd("buyammo1", "CmdBlockBuy");
	register_clcmd("buyammo2", "CmdBlockBuy");
	register_clcmd("primammo", "CmdBlockBuy");
	register_clcmd("secammo", "CmdBlockBuy");
	// Block CS 1.6 direct buy aliases during knife round (works on both AMXX 1.8.1 and 1.10).
	static const buyAliases[][] = {
		"glock", "9x19mm", "usp", "km45", "p228", "228compact", "deagle", "nighthawk",
		"elites", "fn57", "fiveseven", "m3", "12gauge", "xm1014", "autoshotgun",
		"mac10", "tmp", "mp", "mp5", "smg", "ump45", "p90", "c90",
		"galil", "defender", "famas", "clarion", "ak47", "cv47", "m4a1", "scout",
		"sg552", "krieg552", "aug", "bullpup", "awp", "magnum", "g3sg1", "d3au1",
		"sg550", "krieg550", "m249", "vest", "vesthelm", "flash", "hegren", "sgren",
		"defuser", "nvgs", "shield"
	};
	for (new i = 0; i < sizeof buyAliases; i++)
	{
		register_clcmd(buyAliases[i], "CmdBlockBuy");
	}
	register_clcmd("drop", "CmdBlockDrop");
	register_clcmd("+attack", "CmdBlockTimeoutCombat");
	register_clcmd("+attack2", "CmdBlockTimeoutCombat");
	register_clcmd("+use", "CmdBlockTimeoutCombat");
	register_menucmd(register_menuid("Match Map Vote"), 1023, "MapVoteMenuHandler");
	register_menucmd(register_menuid("Knife Round Vote"), MENU_KEY_1 | MENU_KEY_2, "KnifeVoteMenuKey");

	// Admin console commands
	register_concmd("amx_mm_team", "CmdAdminTeam", ADMIN_CFG, "<userid> <A|B> - assign a player to match team A or B (warmup)");
	register_concmd("amx_mm_clearteams", "CmdAdminClear", ADMIN_CFG, "- clear all match team assignments (warmup)");
	register_concmd("amx_mm_status", "CmdAdminStatus", ADMIN_CFG, "- print phase, mode, ready counts, score, timeouts");
	register_concmd("amx_mm_debug", "CmdAdminDebug", ADMIN_CFG, "[0|1] - toggle or set matchmaking debug logging");
	register_concmd("amx_mm_next", "CmdAdminNext", ADMIN_CFG, "- after a match: skip the result phase, back to warmup");
	register_concmd("amx_mm_selftest", "CmdSelfTest", ADMIN_RCON, "- run the logic/profile self-test (empty server only)");
	register_concmd("amx_mm_endround", "CmdEndTest", ADMIN_RCON, "[t|ct] - end the running round now: this side loses (nobody is killed)");
	register_concmd("amx_mm_sites", "CmdAdminSites", ADMIN_CFG, "- list the bombsites as A/B (bot site calls)");

	register_logevent("OnRoundStart", 2, "1=Round_Start");
	register_logevent("OnRestartRoundLog", 2, "1&Restart_Round_");
	register_logevent("OnRoundEnd", 2, "1=Round_End");
	register_logevent("OnTeamTriggered", 6, "0=Team", "2=triggered");
	register_logevent("OnRoundDraw", 4, "1=Round_Draw");
	register_logevent("OnBombPlanted", 3, "2=Planted_The_Bomb");
	register_logevent("OnBombDefused", 3, "2=Defused_The_Bomb");
	register_logevent("OnBombExploded", 6, "3=Target_Bombed");
	register_forward(FM_Touch, "OnTouch");
	register_forward(FM_CmdStart, "OnTimeoutCmdStart");
	RegisterHam(Ham_Spawn, "player", "OnPlayerSpawnPost", 1);
	RegisterHam(Ham_Player_PreThink, "player", "OnPlayerPreThinkPost", 1);

	RefreshUserMessageIds();
	LogMatch("HUD hooks initialized RoundTime=%d HideWeapon=%d StatusIcon=%d", g_msgRoundTime, g_msgHideWeapon, g_msgStatusIcon);
	get_mapname(g_currentMap, charsmax(g_currentMap));

	server_cmd("exec %s", CONFIG_FILE);
	server_exec();

	LoadPersistentMode();
	LoadPersistentMr();
	LoadMapPool();
	LoadMapTransitionRoster();
	ReadRuntimeSettings();

	SetPhase(PH_WARMUP, "warmup");
	if (g_resumingMap)
	{
		client_print(0, print_chat, "[MM] Selected map loaded. Check your CT/T team, then complete the ready check.");
	}

	LogMatch("plugin loaded; version=%s active=%dv%d pending=%d", PLUGIN_VERSION, g_mode, g_mode, g_pendingMode);
	DebugMatch("bomb map=%d (round time extension on match profiles)", g_bombMap);
	DebugMatch("plugin_init map=%s debug=%d test_mode=%d", g_currentMap, get_cvar_num("mm_debug"), g_testMode);
}

public plugin_natives()
{
	set_native_filter("MmNativeFilter");
}

// The yapb_amxx natives are optional: allow loading without the module, never fail when one is missing.
public MmNativeFilter(const name[], index, trap)
{
	return equal(name, "yb_", 3) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public plugin_cfg()
{
	server_cmd("exec %s", CONFIG_FILE);
	server_exec();
	RefreshUserMessageIds();
	LogMatch("HUD message IDs after config RoundTime=%d HideWeapon=%d StatusIcon=%d", g_msgRoundTime, g_msgHideWeapon, g_msgStatusIcon);
	ReadRuntimeSettings();
	LoadPersistentMode();
	LoadPersistentMr();
	LoadMapPool();
	LoadMapTransitionRoster();
	DebugMatch("plugin_cfg map=%s mode=%dv%d pending=%d roster=%d debug=%d",
		g_currentMap, g_mode, g_mode, g_pendingMode, g_savedRosterCount, get_cvar_num("mm_debug"));
	SetPhase(PH_WARMUP, "warmup");
	if (g_testMode == 1 && !g_selftestDone && !AnyHumanConnected())
	{
		g_selftestDone = true;
		RunSelfTest();
		ApplyProfile("warmup");
	}
	remove_task(TASK_HUD);
	set_task(1.0, "WarmupHud", TASK_HUD, "", 0, "b");
	remove_task(TASK_ROUNDTIME_SYNC);
	set_task(2.0, "SyncRoundTimeAll", TASK_ROUNDTIME_SYNC, "", 0, "b");
	LogMatch("warmup HUD repeating task scheduled");
	LoadBotModeChoice();
	StartBotTestMode();
	set_task(5.0, "NoBotsUnlessBotMode");
	set_task(15.0, "NoBotsUnlessBotMode");
}

public NoBotsUnlessBotMode()
{
	if (g_yapbLoaded && cvar_exists("yb_csdm_mode") && get_cvar_num("yb_csdm_mode") != 3)
	{
		set_cvar_num("yb_csdm_mode", 3);
	}
	if (g_yapbLoaded && !BotTestActive() && get_cvar_num("yb_quota") != 0)
	{
		set_cvar_num("yb_quota", 0);
		LogMatch("bot mode off: yb_quota 0");
	}
}

public plugin_end()
{
	ClearTimeoutBuyWindow();
	ClearBombState();
}

public server_changelevel(map[])
{
	DebugMatch("server_changelevel forward map=%s phase=%d roster_resume=%d", map, g_phase, g_resumingMap);
}
