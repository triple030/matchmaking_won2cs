#if defined _mm_util_included
	#endinput
#endif
#define _mm_util_included

// ---- Engine capability detection and user-message hooks ----

stock DetectEngineCaps()
{
	g_isLayer61 = (cvar_exists("amx_layer61") && get_cvar_num("amx_layer61") != 0);
	// layer61 registers placeholder cvars for mp_buytime/mp_startmoney that the 6.1 DLL does not read.
	g_hasBuyTime = (!g_isLayer61 && cvar_exists("mp_buytime") != 0);
	g_hasStartMoney = (!g_isLayer61 && cvar_exists("mp_startmoney") != 0);
	g_isLegacy71 = (!g_hasBuyTime && !g_isLayer61);
	g_legacyRoundRules = (g_isLayer61 || g_isLegacy71);
}

stock Float:FreezeLimit(Float:seconds)
{
	if (g_legacyRoundRules && seconds > float(MAX_LEGACY_FREEZE_SECONDS))
	{
		return float(MAX_LEGACY_FREEZE_SECONDS);
	}
	return seconds;
}

stock SetFreezeTime(Float:seconds)
{
	set_cvar_float("mp_freezetime", FreezeLimit(seconds));
}

// CS Beta 6.1 / 7.1 / CS 1.0 round mp_roundtime to whole minutes (2 becomes 1, >9 becomes 9).
stock Float:RoundTimeLegacy(Float:minutes)
{
	new m = floatround(minutes, floatround_ceil);
	if (m == 2)
	{
		m = 3;
	}
	return float(clamp(m, 1, 9));
}

stock RefreshUserMessageIds()
{
	DetectEngineCaps();
	if (!g_msgTeamScore)
	{
		g_msgTeamScore = get_user_msgid("TeamScore");
	}
	if (!g_eventHooksRegistered && get_user_msgid("Damage") > 0)
	{
		g_eventHooksRegistered = true;
		register_event("Damage", "OnDamage", "b");
		if (!g_hasStartMoney)
		{
			register_event("ResetHUD", "OnLegacyResetHud", "b");
		}
		register_event("ResetHUD", "OnWarmupHudReset", "b");
		register_event("SendAudio", "OnBombPlantedAudio", "a", "2=%!MRAD_BOMBPL");
		register_event("SendAudio", "OnBombDefusedAudio", "a", "2=%!MRAD_BOMBDEF");
		register_event("SendAudio", "OnBombExplodedAudio", "a", "2=%!MRAD_BOMBEXP");
		if (get_user_msgid("HLTV") > 0)
		{
			register_event("HLTV", "OnRoundFreezeStart", "a", "1=0", "2=0");
		}
		g_isCs16 = (get_user_msgid("HLTV") > 0 || get_user_msgid("ShadowIdx") > 0 || get_user_msgid("SpecHealth2") > 0);
		LogMatch("detected game=%s layer61=%d legacy71=%d buytime=%d startmoney=%d (HLTV=%d ShadowIdx=%d SpecHealth2=%d)",
			g_isCs16 ? "cs16" : (g_isLayer61 ? "cs61" : (g_isLegacy71 ? "cs71/1.0" : "cs15/won")),
			g_isLayer61, g_isLegacy71, g_hasBuyTime, g_hasStartMoney,
			get_user_msgid("HLTV"), get_user_msgid("ShadowIdx"), get_user_msgid("SpecHealth2"));
		if (get_user_msgid("TeamInfo") > 0)
		{
			register_message(get_user_msgid("TeamInfo"), "OnTeamInfo");
		}
		if (get_user_msgid("DeathMsg") > 0)
		{
			register_event("DeathMsg", "OnDeathMsg", "a");
		}
		if (get_user_msgid("TextMsg") > 0)
		{
			register_event("TextMsg", "OnGameCommencing", "a", "2=#Game_Commencing");
			if (g_isLegacy71)
			{
				register_event("TextMsg", "Cs71TextMsg", "a");
			}
		}
		if (g_msgTeamScore > 0)
		{
			register_message(g_msgTeamScore, "OnTeamScoreMsg");
		}
		if (get_user_msgid("AllowSpec") > 0)
		{
			register_message(get_user_msgid("AllowSpec"), "OnAllowSpec");
		}
		LogMatch("AllowSpec msgid=%d (VGUI team menu spectate button)", get_user_msgid("AllowSpec"));
		if (get_user_msgid("ScoreAttrib") > 0)
		{
			register_message(get_user_msgid("ScoreAttrib"), "OnScoreAttrib");
		}
		if (get_user_msgid("ShowMenu") > 0)
		{
			register_message(get_user_msgid("ShowMenu"), "OnShowMenu");
		}
		if (get_user_msgid("VGUIMenu") > 0)
		{
			register_message(get_user_msgid("VGUIMenu"), "OnVGUIMenu");
		}
		if (get_user_msgid("SendAudio") > 0)
		{
			register_message(get_user_msgid("SendAudio"), "OnSendAudio");
		}
		LogMatch("message hooks registered Damage=%d ResetHUD=%d TeamInfo=%d TeamScore=%d SendAudio=%d HLTV=%d",
			get_user_msgid("Damage"), get_user_msgid("ResetHUD"), get_user_msgid("TeamInfo"),
			g_msgTeamScore, get_user_msgid("SendAudio"), get_user_msgid("HLTV"));
	}
	if (!g_msgRoundTime)
	{
		g_msgRoundTime = get_user_msgid("RoundTime");
	}
	if (!g_msgHideWeapon)
	{
		g_msgHideWeapon = get_user_msgid("HideWeapon");
	}
	if (!g_msgStatusIcon)
	{
		g_msgStatusIcon = get_user_msgid("StatusIcon");
	}
	if (g_msgRoundTime && !g_roundTimeHookRegistered)
	{
		register_message(g_msgRoundTime, "OnRoundTime");
		g_roundTimeHookRegistered = true;
	}
	if (g_msgHideWeapon && !g_hideWeaponHookRegistered)
	{
		register_message(g_msgHideWeapon, "OnHideWeapon");
		g_hideWeaponHookRegistered = true;
	}
	if (g_msgStatusIcon && !g_statusIconHookRegistered)
	{
		register_message(g_msgStatusIcon, "OnStatusIcon");
		g_statusIconHookRegistered = true;
	}
}

// ---- Core predicates and state helpers (tagged return values declared before callers) ----

stock bool:BotTestActive()
{
	return g_botTestCvar && g_yapbLoaded;
}

// Bots take part in the match only in bot mode.
stock bool:IsMatchClient(id)
{
	return is_user_connected(id) && !is_user_hltv(id) && (!is_user_bot(id) || BotTestActive());
}

stock bool:IsPreMatch()
{
	return (g_phase == PH_WARMUP || g_phase == PH_READY || g_phase == PH_MAPVOTE);
}

stock bool:IsScoringPhase()
{
	return (g_phase == PH_KNIFE || g_phase == PH_MATCH || g_phase == PH_OVERTIME);
}

stock bool:IsLivePhase()
{
	return (g_phase == PH_KNIFE || g_phase == PH_SIDEVOTE || g_phase == PH_MATCH || g_phase == PH_OVERTIME || g_phase == PH_TIMEOUT);
}

stock bool:AnyHumanConnected()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id))
		{
			return true;
		}
	}
	return false;
}

// Fun maps (fy_*, aim_*): weapons lie on the ground, a freeze time is pointless.
stock bool:IsFunMap()
{
	new map[MAX_MAP_NAME];
	get_mapname(map, charsmax(map));
	return (equali(map, "fy_", 3) || equali(map, "aim_", 4));
}

stock bool:ScoreHudPhase()
{
	return (!g_readyRestartActive && (g_phase == PH_MATCH || g_phase == PH_OVERTIME || g_phase == PH_TIMEOUT));
}

stock bool:VersionHudAllowed()
{
	return IsPreMatch() && !g_readyRestartActive && !g_readyFlashActive && !g_knifeVoteActive && get_cvar_num("mm_ready_hud") != 1;
}

stock bool:ReadyScoreboardActive()
{
	return (get_cvar_num("mm_ready_scoreboard") == 1 && IsPreMatch() && !g_readyRestartActive);
}

stock bool:PlayersHeld()
{
	return (g_timeoutActive || g_timeoutBuyWindowActive);
}

stock bool:InFreezeTime()
{
	return (!g_awaitingFreeze && g_roundStartedAt > 0.0 && g_freezeEndedAt < g_roundStartedAt && !g_roundLive);
}

stock bool:BuyTimeOpen()
{
	if (!g_hasBuyTime)
	{
		return g_roundLive && (g_buyUntil <= 0.0 || get_gametime() < g_buyUntil) && (get_gametime() - g_freezeEndedAt) < 60.0;
	}
	return g_roundLive && (get_gametime() - g_roundLiveAt) < get_cvar_float("mp_buytime") * 60.0;
}

stock bool:ImmediateTimeoutSupported()
{
	return (g_roundExtSeconds >= g_timeoutDuration + NORMAL_BUY_SECONDS);
}

// The clock may only stop after a plant when the real round time has the C4 reserve.
stock bool:BombClockActive()
{
	return g_bombClock && g_roundExtSeconds > 0;
}

// mm_bomb_clock 1: after the plant the round clock is frozen + hidden (the bomb decides the round).
stock bool:BombClockHeld()
{
	return g_bombPlanted && BombClockActive();
}

stock bool:AnyVoteActive()
{
	return (g_modeVoteActive || g_mrVoteActive || g_mapVoteActive || g_sideVoteActive || g_timeoutVoteActive
		|| g_cancelVoteActive || g_knifeVoteActive || g_botVoteActive || g_kickVoteActive);
}

stock bool:FinalRestartWindowOpen()
{
	return (g_readyFinalDueAt > 0.0 && get_gametime() >= g_readyFinalDueAt - READY_EVENT_TOLERANCE);
}

stock bool:LiveRosterHasEmptyTeam()
{
	if (g_liveRosterCount == 0)
	{
		return false;
	}
	new a, b;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (g_liveRosterTeam[e] == TEAM_A) a++;
		else if (g_liveRosterTeam[e] == TEAM_B) b++;
	}
	return (a == 0 || b == 0);
}

stock bool:LiveEntryFree(e)
{
	return (g_liveRosterSlot[e] == 0 || !is_user_connected(g_liveRosterSlot[e]));
}

stock bool:IsKickedKey(const key[])
{
	for (new i = 0; i < g_kickedKeyCount; i++)
	{
		if (equal(g_kickedKeys[i], key))
		{
			return true;
		}
	}
	return false;
}

stock bool:HLTVAllowed(id)
{
	if (!is_user_hltv(id) || !g_hltvIp[0])
	{
		return false;
	}
	new ip[32];
	get_user_ip(id, ip, charsmax(ip), 1);
	return equal(ip, g_hltvIp) != 0;
}

stock bool:StableAuthId(const auth[])
{
	if (!auth[0]
		|| equal(auth, "STEAM_ID_PENDING")
		|| equal(auth, "VALVE_ID_PENDING")
		|| equal(auth, "STEAM_ID_LAN")
		|| equal(auth, "VALVE_ID_LAN")
		|| equal(auth, "STEAM_ID_LOOPBACK")
		|| equal(auth, "VALVE_ID_LOOPBACK")
		|| equal(auth, "STEAM_0:0:0")
		|| equal(auth, "BOT")
		|| equal(auth, "4294967295")
		|| equal(auth, "0")
		|| equali(auth, "UNKNOWN")
		|| equali(auth, "HLTV"))
	{
		return false;
	}
	return true;
}

stock bool:ReadyRestartSpawnCountComplete(mode, participants, resetPlayers)
{
	new expected = (mode == 1) ? 1 : mode * 2;
	return (participants == expected && resetPlayers == expected);
}

stock bool:FinalRestartCountdownComplete(bool:countdownSeen, Float:remaining)
{
	return (countdownSeen && remaining <= 0.0);
}

stock CsTeams:SideForIdentity(identity)
{
	if (identity == TEAM_A)
	{
		return CsTeams:g_teamASide;
	}
	return (g_teamASide == CS_TEAM_CT) ? CS_TEAM_T : CS_TEAM_CT;
}

stock IdentityForSide(CsTeams:side)
{
	if (side == g_teamASide)
	{
		return TEAM_A;
	}
	return TEAM_B;
}

stock GetRosterCounts(&countA, &countB, &readyA, &readyB, &extras)
{
	countA = 0;
	countB = 0;
	readyA = 0;
	readyB = 0;
	extras = 0;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new bool:counts = !is_user_bot(id) || BotTestActive();
		if (g_rosterTeam[id] == TEAM_A && counts)
		{
			countA++;
			if (g_ready[id])
			{
				readyA++;
			}
		}
		else if (g_rosterTeam[id] == TEAM_B && counts)
		{
			countB++;
			if (g_ready[id])
			{
				readyB++;
			}
		}
		else
		{
			new CsTeams:side = cs_get_user_team(id);
			if (side == CS_TEAM_CT || side == CS_TEAM_T)
			{
				extras++;
			}
		}
	}
}

stock bool:AllReady(bool:allowSolo = false)
{
	new countA, countB, readyA, readyB, extras;
	GetRosterCounts(countA, countB, readyA, readyB, extras);
	if (allowSolo && g_mode == 1 && countA + countB == 1 && extras == 0 && !BotTestActive())
	{
		return (readyA + readyB == 1);
	}
	return (countA == g_mode && countB == g_mode && readyA == g_mode && readyB == g_mode && extras == 0);
}

// ---- Player, side, money and logging helpers ----

stock PlayerKey(id, out[], len)
{
	// Prefer a stable Steam/reHLDSWON auth ID when available; fall back to IP on legacy WON/LAN.
	if (is_user_bot(id))
	{
		new name[MAX_PLAYER_NAME];
		get_user_name(id, name, charsmax(name));
		formatex(out, len, "BOT:%s", name);
		return;
	}
	new auth[MAX_AUTHID];
	get_user_authid(id, auth, charsmax(auth));
	if (StableAuthId(auth))
	{
		formatex(out, len, "AUTH:%s", auth);
		return;
	}
	new ip[32];
	get_user_ip(id, ip, charsmax(ip), 1);
	formatex(out, len, "IP:%s", ip);
}

stock StoreStableAuth(id)
{
	PlayerKey(id, g_rosterAuth[id], charsmax(g_rosterAuth[]));
	if (!StableAuthId(g_rosterAuth[id]))
	{
		g_rosterAuth[id][0] = 0;
	}
}

stock FindPlayerByUserid(userid)
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && get_user_userid(id) == userid)
		{
			return id;
		}
	}
	return 0;
}

stock FindMapIndex(const name[])
{
	for (new i = 0; i < g_mapCount; i++)
	{
		if (equali(g_maps[i], name))
		{
			return i;
		}
	}
	return -1;
}

stock BotSideIndex(id)
{
	new CsTeams:side = cs_get_user_team(id);
	return (side == CS_TEAM_T) ? 0 : ((side == CS_TEAM_CT) ? 1 : -1);
}

stock TeamPrint(sideIndex, const text[])
{
	for (new p = 1; p <= get_maxplayers(); p++)
	{
		if (is_user_connected(p) && !is_user_bot(p) && BotSideIndex(p) == sideIndex)
		{
			client_print(p, print_chat, "%s", text);
		}
	}
}

// Real money of a player (also while a bot's money is parked for an eco round).
stock RealMoney(id)
{
	return g_ecoActive[id] ? min(16000, g_ecoSavedMoney[id] + cs_get_user_money(id)) : cs_get_user_money(id);
}

stock CountSidePlayers(&t, &ct)
{
	t = 0;
	ct = 0;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new CsTeams:side = cs_get_user_team(id);
		if (side == CS_TEAM_T)
		{
			t++;
		}
		else if (side == CS_TEAM_CT)
		{
			ct++;
		}
	}
}

stock QuietRemoveFromRound(id)
{
	if (!is_user_alive(id))
	{
		return;
	}
	new deathsBefore = get_user_deaths(id);
	new msgDeath = get_user_msgid("DeathMsg");
	if (msgDeath > 0)
	{
		set_msg_block(msgDeath, BLOCK_ONCE);
	}
	g_suppressDeathStats = true;
	user_kill(id, 1);
	g_suppressDeathStats = false;
	cs_set_user_deaths(id, deathsBefore);
}

stock ResetReady()
{
	remove_task(TASK_READY_TIMEOUT);
	g_readyTimerActive = false;
	for (new id = 1; id <= MAX_PLAYERS; id++)
	{
		g_ready[id] = false;
	}
}

stock HalfRoundsForMax(maxRounds)
{
	return max(1, maxRounds / 2);
}

stock CurrentHalfRounds()
{
	if (g_phase == PH_MATCH || g_phase == PH_OVERTIME || g_phase == PH_TIMEOUT)
	{
		return max(1, g_matchHalfRounds);
	}
	return HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
}

stock OvertimeWinner(blockA, blockB)
{
	if (blockA >= 4 && blockA - blockB >= 2)
	{
		return TEAM_A;
	}
	if (blockB >= 4 && blockB - blockA >= 2)
	{
		return TEAM_B;
	}
	return TEAM_NONE;
}

stock TimeoutThreshold(teamSize)
{
	return (teamSize * 80 + 99) / 100;
}

stock CancelVoteThreshold(activePlayers)
{
	return (activePlayers / 2) + 1;
}

stock TimeoutsUsed(team)
{
	return (team == TEAM_A) ? g_timeoutUsedA : g_timeoutUsedB;
}

stock GetTeamName(team, output[], outputLen)
{
	if (team == TEAM_A)
	{
		copy(output, outputLen, "A");
	}
	else if (team == TEAM_B)
	{
		copy(output, outputLen, "B");
	}
	else
	{
		copy(output, outputLen, "none");
	}
}

stock GetSideName(CsTeams:side, output[], outputLen)
{
	copy(output, outputLen, (side == CS_TEAM_T) ? "T" : "CT");
}

stock GetPhaseName(phase, output[], outputLen)
{
	switch (phase)
	{
		case PH_WARMUP: copy(output, outputLen, "WARMUP");
		case PH_READY: copy(output, outputLen, "READY");
		case PH_MAPVOTE: copy(output, outputLen, "MAPVOTE");
		case PH_KNIFE: copy(output, outputLen, "KNIFE");
		case PH_SIDEVOTE: copy(output, outputLen, "SIDEVOTE");
		case PH_MATCH: copy(output, outputLen, "MATCH");
		case PH_OVERTIME: copy(output, outputLen, "OVERTIME");
		case PH_TIMEOUT: copy(output, outputLen, "TIMEOUT");
		case PH_POSTMATCH: copy(output, outputLen, "POSTMATCH");
		case PH_MAPCHANGE: copy(output, outputLen, "MAPCHANGE");
		default: copy(output, outputLen, "UNKNOWN");
	}
}

stock DebugMatch(const fmt[], any:...)
{
	if (get_cvar_num("mm_debug") != 1)
	{
		return;
	}
	new text[256];
	vformat(text, charsmax(text), fmt, 2);
	log_to_file(LOG_FILE, "DEBUG %s", text);
	server_print("[MM][DEBUG] %s", text);
}

stock LogMatch(const fmt[], any:...)
{
	new text[256];
	vformat(text, charsmax(text), fmt, 2);
	log_to_file(LOG_FILE, "%s", text);
	server_print("[MM] %s", text);
}
