#if defined _mm_admin_legacy_included
	#endinput
#endif
#define _mm_admin_legacy_included

// ---- Admin console commands, self-test, and CS Beta 7.1 / CS 1.0 legacy hooks ----

public CmdAdminTeam(id, level, cid)
{
	if (!cmd_access(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}
	if (!IsPreMatch())
	{
		console_print(id, "[MM] Teams can only be assigned during warmup.");
		return PLUGIN_HANDLED;
	}
	new useridArg[16], teamArg[8];
	read_argv(1, useridArg, charsmax(useridArg));
	read_argv(2, teamArg, charsmax(teamArg));
	new target = FindPlayerByUserid(str_to_num(useridArg));
	if (!target || !is_user_connected(target) || is_user_bot(target) || is_user_hltv(target))
	{
		console_print(id, "[MM] No connected human player has that userid.");
		return PLUGIN_HANDLED;
	}
	new team = equali(teamArg, "A") ? TEAM_A : (equali(teamArg, "B") ? TEAM_B : TEAM_NONE);
	if (team == TEAM_NONE)
	{
		console_print(id, "[MM] Team must be A or B.");
		return PLUGIN_HANDLED;
	}
	g_rosterTeam[target] = team;
	g_ready[target] = false;
	StoreStableAuth(target);
	g_internalTeamChange = true;
	SetUserSide(target, SideForIdentity(team));
	g_internalTeamChange = false;
	new teamName[8];
	GetTeamName(team, teamName, charsmax(teamName));
	LogMatch("admin assigned userid=%d team=%s", get_user_userid(target), teamName);
	console_print(id, "[MM] %s assigned to Team %s.", g_cachedName[target], teamName);
	client_print(target, print_chat, "[MM] You are assigned to Team %s. Type rdy after any mode change.", teamName);
	return PLUGIN_HANDLED;
}

public CmdAdminClear(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!IsPreMatch())
	{
		console_print(id, "[MM] Teams can only be cleared during warmup.");
		return PLUGIN_HANDLED;
	}
	for (new player = 1; player <= get_maxplayers(); player++)
	{
		g_rosterTeam[player] = TEAM_NONE;
		g_rosterAuth[player][0] = 0;
		g_ready[player] = false;
	}
	console_print(id, "[MM] Team assignments cleared. Players must join CT or T before readying.");
	return PLUGIN_HANDLED;
}

public CmdAdminStatus(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new countA, countB, readyA, readyB, extras;
	GetRosterCounts(countA, countB, readyA, readyB, extras);
	new phaseName[20];
	GetPhaseName(g_phase, phaseName, charsmax(phaseName));
	new half = CurrentHalfRounds();
	console_print(id, "[MM] Phase=%s Mode=%dv%d MR%d (maxrounds=%d) pending=%d score=%d:%d", phaseName, g_mode, g_mode, half, half * 2, g_pendingMode, g_matchScoreA, g_matchScoreB);
	console_print(id, "[MM] Team A %d/%d ready %d | Team B %d/%d ready %d | extras %d", countA, g_mode, readyA, countB, g_mode, readyB, extras);
	console_print(id, "[MM] Timeout A=%d B=%d | OT block=%d round=%d score=%d:%d", g_timeoutUsedA, g_timeoutUsedB, g_otNumber, g_otBlockRounds, g_otBlockA, g_otBlockB);
	return PLUGIN_HANDLED;
}

public CmdAdminDebug(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new argument[8];
	read_argv(1, argument, charsmax(argument));
	new enabled = get_cvar_num("mm_debug") ? 0 : 1;
	if (argument[0])
	{
		if (!equal(argument, "0") && !equal(argument, "1"))
		{
			console_print(id, "[MM] Usage: amx_mm_debug [0|1]");
			return PLUGIN_HANDLED;
		}
		enabled = str_to_num(argument);
	}
	set_cvar_num("mm_debug", enabled);
	LogMatch("debug logging set to %d by console/userid=%d", enabled, id > 0 ? get_user_userid(id) : 0);
	console_print(id, "[MM] Debug logging %s.", enabled ? "enabled" : "disabled");
	if (id > 0)
	{
		client_print(id, print_chat, "[MM] Debug logging %s.", enabled ? "enabled" : "disabled");
	}
	return PLUGIN_HANDLED;
}

stock ToggleDebugMode(id)
{
	if (!(get_user_flags(id) & ADMIN_CFG))
	{
		client_print(id, print_chat, "[MM] You are not allowed to change debug logging.");
		return;
	}
	new enabled = get_cvar_num("mm_debug") ? 0 : 1;
	set_cvar_num("mm_debug", enabled);
	new playerName[MAX_PLAYER_NAME];
	get_user_name(id, playerName, charsmax(playerName));
	LogMatch("debug logging set to %d by player=%s userid=%d", enabled, playerName, get_user_userid(id));
	client_print(id, print_chat, "[MM] Debug logging %s; details go to the server and match logs.", enabled ? "enabled" : "disabled");
}

public CmdAdminNext(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (g_phase != PH_POSTMATCH)
	{
		console_print(id, "[MM] amx_mm_next is available only after the match ends.");
		return PLUGIN_HANDLED;
	}
	remove_task(TASK_MATCH_END);
	if (g_resultShowing)
	{
		ReturnToWarmupAfterMatch(TASK_MATCH_END);
	}
	else
	{
		SimpleReturnToWarmup(TASK_MATCH_END);
	}
	if (g_phase != PH_WARMUP)
	{
		console_print(id, "[MM] Warmup profile is missing or invalid.");
		return PLUGIN_HANDLED;
	}
	console_print(id, "[MM] New warmup started, mode %dv%d.", g_mode, g_mode);
	return PLUGIN_HANDLED;
}

public CmdSelfTest(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if ((g_phase != PH_WARMUP && g_phase != PH_READY) || AnyHumanConnected())
	{
		console_print(id, "[MM] Run the self-test only on an empty warmup server.");
		return PLUGIN_HANDLED;
	}
	RunSelfTest();
	return PLUGIN_HANDLED;
}

stock bool:RunSelfTest()
{
	new failed;
	if (!ReadyRestartSpawnCountComplete(1, 1, 1)
		|| ReadyRestartSpawnCountComplete(2, 4, 3)
		|| !ReadyRestartSpawnCountComplete(2, 4, 4)
		|| ReadyRestartSpawnCountComplete(5, 11, 10)
		|| ReadyRestartSpawnCountComplete(5, 10, 9))
	{
		failed++;
	}
	new savedMaxRounds = get_cvar_num("mm_maxrounds");
	set_cvar_num("mm_maxrounds", 24);
	new half12 = HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
	set_cvar_num("mm_maxrounds", 30);
	new half15 = HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
	set_cvar_num("mm_maxrounds", savedMaxRounds);
	if (half12 != 12 || half12 + 1 != 13 || half15 != 15 || half15 + 1 != 16)
	{
		failed++;
	}
	for (new mode = 1; mode <= 5; mode++)
	{
		new expected = (mode * 8 + 9) / 10;
		if (TimeoutThreshold(mode) != expected)
		{
			failed++;
		}
		if (CancelVoteThreshold(mode * 2) != mode + 1)
		{
			failed++;
		}
		if (OvertimeWinner(4, 2) != TEAM_A || OvertimeWinner(3, 3) != TEAM_NONE || OvertimeWinner(2, 4) != TEAM_B)
		{
			failed++;
		}
		new blocksA[3] = { 3, 3, 4 };
		new blocksB[3] = { 3, 3, 2 };
		new winner = TEAM_NONE;
		for (new block = 0; block < 3; block++)
		{
			winner = OvertimeWinner(blocksA[block], blocksB[block]);
			if (block < 2 && winner != TEAM_NONE)
			{
				failed++;
			}
		}
		if (winner != TEAM_A)
		{
			failed++;
		}
	}
	if (failed == 0)
	{
		LogMatch("SELFTEST PASS: all mode threshold and overtime block scenarios");
	}
	else
	{
		LogMatch("SELFTEST FAIL count=%d", failed);
	}
	static const profiles[][] = { "warmup", "knife", "sidevote", "match", "overtime", "timeout", "postmatch", "warmup" };
	new profilesOk = 1;
	for (new i = 0; i < sizeof profiles; i++)
	{
		if (!ApplyProfile(profiles[i]))
		{
			profilesOk = 0;
		}
	}
	if (!profilesOk)
	{
		failed++;
	}
	if (failed == 0)
	{
		LogMatch("PROFILE SELFTEST PASS: warmup/knife/match/overtime/timeout/postmatch; restored warmup");
		return true;
	}
	LogMatch("PROFILE/STATE SELFTEST FAIL count=%d", failed);
	return false;
}

// ---- Legacy CS Beta 7.1 / CS 1.0 round, win, bomb, restart, and start-money helpers ----

public cs71_round_start()
{
	if (!g_isLegacy71)
	{
		return;
	}
	DebugMatch("cs71: freeze end -> Round_Start");
	OnRoundStart();
}

public OnLegacyResetHud(id)
{
	#pragma unused id
	if (g_legacyRestartDue > 0.0 && get_gametime() >= g_legacyRestartDue - 0.5)
	{
		g_legacyRestartDue = 0.0;
		set_task(0.1, "LegacyApplyStartMoney");
	}
}

public LegacyApplyStartMoney()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new CsTeams:team = cs_get_user_team(id);
		if (team == CS_TEAM_T || team == CS_TEAM_CT)
		{
			cs_set_user_money(id, g_currentStartMoney, 1);
		}
	}
	DebugMatch("legacy start money %d applied after restart", g_currentStartMoney);
}

public Cs71TextMsg()
{
	new text[64];
	read_data(2, text, charsmax(text));
	if (contain(text, "The game will restart in ") == 0)
	{
		static Float:last;
		new Float:now = get_gametime();
		if (now == last)
		{
			return;
		}
		last = now;
		new n = max(1, str_to_num(text[25]));
		new arg[48];
		formatex(arg, charsmax(arg), "Restart_Round_(%d_%s)", n, n == 1 ? "second" : "seconds");
		HandleRestartRoundLog(arg);
		return;
	}
	if (contain(text, "Game Commencing") != -1)
	{
		OnGameCommencing();
		return;
	}
	if (text[0] != '#')
	{
		return;
	}
	if (equal(text, "#Bomb_Planted"))
	{
		OnBombPlanted();
		return;
	}
	new team[16];
	if (equal(text, "#CTs_Win") || equal(text, "#Target_Saved") || equal(text, "#Bomb_Defused") || equal(text, "#All_Hostages_Rescued")
		|| equal(text, "#VIP_Escaped") || equal(text, "#CTs_PreventEscape") || equal(text, "#Terrorists_Not_Escaped"))
	{
		copy(team, charsmax(team), "CT");
	}
	else if (equal(text, "#Terrorists_Win") || equal(text, "#Target_Bombed") || equal(text, "#Hostages_Not_Rescued")
		|| equal(text, "#VIP_Assasinated") || equal(text, "#VIP_Not_Escaped") || equal(text, "#Terrorists_Escaped"))
	{
		copy(team, charsmax(team), "TERRORIST");
	}
	else if (!equal(text, "#Round_Draw"))
	{
		return;
	}
	if (equal(text, "#Bomb_Defused"))
	{
		OnBombDefused();
	}
	else if (equal(text, "#Target_Bombed"))
	{
		OnBombExploded();
	}
	if (team[0])
	{
		HandleTeamTriggered(team, text[1]);
	}
	else
	{
		OnRoundDraw();
	}
	OnRoundEnd();
}
