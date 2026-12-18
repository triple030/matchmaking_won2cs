#if defined _mm_profiles_included
	#endinput
#endif
#define _mm_profiles_included

// ---- Phase profiles, cvar verification, runtime settings, and persistence ----

stock MatchFreezeSeconds()
{
	// Fun maps: freeze time of match / overtime rounds from profiles/funmap.cfg (mp_freezetime, default 0).
	if (IsFunMap())
	{
		new funFreeze = ProfileCvarNum("funmap", "mp_freezetime", 0);
		new limit = g_legacyRoundRules ? MAX_LEGACY_FREEZE_SECONDS : 60;
		return clamp(funFreeze, 0, limit);
	}
	// Freeze time of match / overtime rounds by team size (1v1 needs far less buy time than 5v5).
	new sec = 20;
	switch (g_mode)
	{
		case 1: sec = 10;
		case 2: sec = 14;
		case 3: sec = 17;
	}
	return (g_legacyRoundRules && sec > MAX_LEGACY_FREEZE_SECONDS) ? MAX_LEGACY_FREEZE_SECONDS : sec;
}

stock bool:CheckCvar(const name[], Float:expected)
{
	if (!cvar_exists(name))
	{
		LogMatch("ERROR: required cvar absent: %s", name);
		return false;
	}
	new Float:actual = get_cvar_float(name);
	new Float:delta = actual - expected;
	if (delta < 0.0)
	{
		delta = -delta;
	}
	if (delta > 0.02)
	{
		LogMatch("ERROR: cvar mismatch %s expected=%f got=%f", name, expected, actual);
		return false;
	}
	return true;
}

stock bool:CheckOptionalCvar(const name[], Float:expected)
{
	return !cvar_exists(name) || CheckCvar(name, expected);
}

stock bool:CheckCvarRange(const name[], Float:minVal, Float:maxVal)
{
	if (!cvar_exists(name))
	{
		LogMatch("ERROR: required cvar absent: %s", name);
		return false;
	}
	new Float:actual = get_cvar_float(name);
	if (actual < minVal - 0.02 || actual > maxVal + 0.02)
	{
		LogMatch("ERROR: cvar out of range %s expected=[%f..%f] got=%f", name, minVal, maxVal, actual);
		return false;
	}
	return true;
}

stock bool:SetPhase(phase, const profile[])
{
	new oldPhase = g_phase;
	new oldName[20], newName[20];
	GetPhaseName(oldPhase, oldName, charsmax(oldName));
	GetPhaseName(phase, newName, charsmax(newName));
	if (!ApplyProfile(profile))
	{
		LogMatch("ERROR: profile failed on transition %s -> %s; live start blocked", oldName, newName);
		client_print(0, print_chat, "[MM] Error: CVAR profile %s could not be verified. Live start is blocked.", profile);
		return false;
	}
	g_phase = phase;
	LogMatch("state transition %s -> %s profile=%s mode=%d pending=%d", oldName, newName, profile, g_mode, g_pendingMode);
	return true;
}

stock DetectMapObjectives()
{
	// Not in plugin_init: map entities do not exist yet at plugin_init.
	g_bombMap = (find_ent_by_class(-1, "func_bomb_target") > 0 || find_ent_by_class(-1, "info_bomb_target") > 0);
	g_hostageMap = (find_ent_by_class(-1, "hostage_entity") > 0 || find_ent_by_class(-1, "func_hostage_rescue") > 0);
	if (!g_currentMap[0])
	{
		get_mapname(g_currentMap, charsmax(g_currentMap));
	}
}

stock bool:ApplyProfile(const profile[])
{
	DetectMapObjectives();
	new path[160];
	formatex(path, charsmax(path), "%s/%s.cfg", PROFILE_DIR, profile);
	if (!file_exists(path))
	{
		LogMatch("ERROR: profile file missing: %s", path);
		return false;
	}
	server_cmd("exec %s", path);
	server_exec();
	if (cvar_exists("sv_timeout"))
	{
		set_cvar_num("sv_timeout", g_clientTimeout);
	}

	new Float:freeze, Float:roundTime, Float:buyTime, Float:startMoney, Float:friendlyFire, Float:forceCamera, Float:forceChase;
	new bool:isMatchProfile = equal(profile, "match") != 0;
	new bool:isOvertimeProfile = equal(profile, "overtime") != 0;
	new bool:isTimeoutProfile = equal(profile, "timeout") != 0;
	if (equal(profile, "warmup"))
	{
		g_currentStartMoney = g_warmupMoney;
		freeze = 0.0; roundTime = 9.0; buyTime = 10.0; startMoney = float(g_warmupMoney);
		friendlyFire = 0.0; forceCamera = 0.0; forceChase = 0.0;
	}
	else if (equal(profile, "knife"))
	{
		g_currentStartMoney = g_warmupMoney;
		freeze = 0.0; roundTime = 2.0; buyTime = 0.0; startMoney = float(g_warmupMoney);
		friendlyFire = 0.0; forceCamera = 1.0; forceChase = 2.0;
	}
	else if (equal(profile, "sidevote"))
	{
		g_currentStartMoney = g_warmupMoney;
		freeze = 30.0; roundTime = 2.0; buyTime = 0.0; startMoney = float(g_warmupMoney);
		friendlyFire = 0.0; forceCamera = 1.0; forceChase = 2.0;
	}
	else if (isMatchProfile)
	{
		g_currentStartMoney = g_matchMoney;
		freeze = float(MatchFreezeSeconds()); roundTime = 1.9167; buyTime = float(NORMAL_BUY_SECONDS) / 60.0;
		startMoney = float(g_matchMoney); friendlyFire = 1.0; forceCamera = 1.0; forceChase = 2.0;
	}
	else if (isOvertimeProfile)
	{
		g_currentStartMoney = g_overtimeMoney;
		freeze = float(MatchFreezeSeconds()); roundTime = 1.9167; buyTime = float(NORMAL_BUY_SECONDS) / 60.0;
		startMoney = float(g_overtimeMoney); friendlyFire = 1.0; forceCamera = 1.0; forceChase = 2.0;
	}
	else if (isTimeoutProfile)
	{
		// Timeout preserves the active match/OT economy.
		freeze = float(g_timeoutDuration + NORMAL_BUY_SECONDS); roundTime = 1.9167;
		buyTime = float(g_timeoutDuration + NORMAL_BUY_SECONDS) / 60.0;
		startMoney = float(g_currentStartMoney); friendlyFire = 1.0; forceCamera = 1.0; forceChase = 2.0;
	}
	else
	{
		if (equal(profile, "postmatch"))
		{
			g_currentStartMoney = g_matchMoney;
		}
		freeze = 0.0; roundTime = 2.0; buyTime = 1.5; startMoney = float(g_matchMoney);
		friendlyFire = 0.0; forceCamera = 0.0; forceChase = 0.0;
	}
	if (cvar_exists("mp_startmoney"))
	{
		set_cvar_num("mp_startmoney", g_currentStartMoney);
	}
	if (g_legacyRoundRules)
	{
		freeze = FreezeLimit(freeze);
		set_cvar_float("mp_freezetime", freeze);
	}
	if (isTimeoutProfile)
	{
		SetFreezeTime(freeze);
		if (g_hasBuyTime)
		{
			set_cvar_float("mp_buytime", buyTime);
		}
	}
	if (isMatchProfile || isOvertimeProfile)
	{
		// Freeze time scales with the team size (profile cfg value is overridden); fun maps use profiles/funmap.cfg.
		SetFreezeTime(freeze);
		if (IsFunMap())
		{
			LogMatch("profile=%s: fun map, freeze time %d s (profiles/funmap.cfg)", profile, floatround(freeze));
		}
	}
	// Bomb maps: real round time = visual round time + c4 time + 2 s, so a late plant can still explode.
	DebugMatch("profile=%s map=%s bomb_map=%d hostage_map=%d", profile, g_currentMap, g_bombMap, g_hostageMap);
	g_roundExtSeconds = 0;
	new bool:isScoringProfile = (isMatchProfile || isOvertimeProfile || isTimeoutProfile);
	if (isScoringProfile && LiveRosterHasEmptyTeam())
	{
		LogMatch("profile=%s: live roster has an empty team (solo test); round-time extension kept", profile);
	}
	// CS 1.6 stops the round clock natively on bomb plant, so skip the roundtime extension there.
	if (!g_isCs16 && (g_bombMap || g_hostageMap) && (g_bombClock || !g_bombMap) && isScoringProfile)
	{
		g_roundExtSeconds = ((g_bombMap && g_bombClock) ? floatround(get_cvar_float("mp_c4timer")) + 2 : 0) + g_timeoutDuration + NORMAL_BUY_SECONDS;
		if (g_legacyRoundRules)
		{
			new visual = floatround(roundTime * 60.0);
			roundTime = RoundTimeLegacy(roundTime + float(g_roundExtSeconds) / 60.0);
			g_roundExtSeconds = floatround(roundTime * 60.0) - visual;
		}
		else
		{
			roundTime += float(g_roundExtSeconds) / 60.0;
		}
		set_cvar_float("mp_roundtime", roundTime);
	}
	else if (g_legacyRoundRules)
	{
		roundTime = RoundTimeLegacy(roundTime);
		set_cvar_float("mp_roundtime", roundTime);
	}

	new Float:timeLimit = g_isLegacy71 ? 9999.0 : 0.0;
	if (g_isLegacy71)
	{
		// CS Beta 7.1 / CS 1.0 change the map on a round restart after the first minute when mp_timelimit is 0.
		set_cvar_float("mp_timelimit", timeLimit);
	}

	new bool:requiresClientTimeout = isScoringProfile || equal(profile, "knife") || equal(profile, "sidevote");
	g_clientTimeoutAvailable = (cvar_exists("sv_timeout") != 0);
	if (g_clientTimeoutAvailable)
	{
		set_cvar_num("sv_timeout", g_clientTimeout);
		g_clientTimeoutAvailable = CheckCvar("sv_timeout", float(g_clientTimeout));
	}
	else
	{
		LogMatch("ERROR: required client network-timeout cvar sv_timeout is not registered");
		if (requiresClientTimeout)
		{
			return false;
		}
	}

	static const reqNames[][] = {
		"mp_c4timer", "mp_autoteambalance", "mp_limitteams", "mp_autokick",
		"mp_flashlight", "pausable", "sv_cheats", "sv_maxrate"
	};
	static const Float:reqVals[] = {
		40.0, 0.0, 0.0, 0.0,
		0.0, 0.0, 0.0, 0.0
	};
	static const optNames[][] = {
		"mp_maxrounds", "mp_winlimit", "allow_spectators", "mp_tkpunish", "mp_hostagepenalty",
		"mp_playerid", "mp_logmessages", "mp_logdetail", "mp_fadetoblack", "mp_chattime"
	};
	static const Float:optVals[] = {
		0.0, 0.0, 1.0, 0.0, 0.0,
		1.0, 1.0, 0.0, 0.0, 10.0
	};

	new bool:ok = true;
	ok = ok && CheckCvar("mp_freezetime", freeze);
	g_profileRoundTime = roundTime;
	g_profileVisualRoundSeconds = floatround(roundTime * 60.0) - g_roundExtSeconds;
	ok = ok && CheckCvar("mp_roundtime", roundTime);
	if (g_hasBuyTime)
	{
		// CS 1.6 clamps mp_buytime to a minimum of 0.25 (15s); CS 1.5 allows 0.0.
		ok = ok && ((buyTime <= 0.01) ? CheckCvarRange("mp_buytime", 0.0, 0.25) : CheckCvar("mp_buytime", buyTime));
	}
	if (g_hasStartMoney)
	{
		ok = ok && CheckCvar("mp_startmoney", startMoney);
	}
	ok = ok && CheckCvar("mp_timelimit", timeLimit);
	ok = ok && CheckCvar("mp_friendlyfire", friendlyFire);
	for (new i = 0; i < sizeof reqNames; i++)
	{
		ok = ok && CheckCvar(reqNames[i], reqVals[i]);
	}
	for (new i = 0; i < sizeof optNames; i++)
	{
		ok = ok && CheckOptionalCvar(optNames[i], optVals[i]);
	}
	ok = ok && CheckOptionalCvar("mp_forcecamera", forceCamera);
	if (cvar_exists("mp_chasecam") && (!cvar_exists("mp_forcecamera") || g_isLayer61))
	{
		new Float:chaseCam = (forceCamera > 0.0) ? 1.0 : 2.0;
		set_cvar_float("mp_chasecam", chaseCam);
		ok = ok && CheckCvar("mp_chasecam", chaseCam);
	}
	ok = ok && CheckOptionalCvar("mp_forcechasecam", forceChase);
	// No cross-team voice in any phase (warmup included).
	if (cvar_exists("sv_alltalk"))
	{
		set_cvar_float("sv_alltalk", 0.0);
		ok = ok && CheckCvar("sv_alltalk", 0.0);
	}
	else
	{
		LogMatch("WARNING: sv_alltalk cvar not available on this engine");
	}
	ok = ok && CheckCvar("sv_minrate", float(MIN_CLIENT_RATE));
	ok = ok && (!g_clientTimeoutAvailable || CheckCvar("sv_timeout", float(g_clientTimeout)));
	if (!ok)
	{
		LogMatch("ERROR: profile cvar mismatch profile=%s", profile);
		return false;
	}
	return true;
}

// Value of a cvar line ("name value") in profiles/<profile>.cfg, or def when missing.
stock ProfileCvarNum(const profile[], const cvar[], def)
{
	new path[160], line[128], key[64], value[32];
	formatex(path, charsmax(path), "%s/%s.cfg", PROFILE_DIR, profile);
	new f = fopen(path, "rt");
	if (!f)
	{
		return def;
	}
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == '/')
		{
			continue;
		}
		parse(line, key, charsmax(key), value, charsmax(value));
		if (equali(key, cvar))
		{
			fclose(f);
			return str_to_num(value);
		}
	}
	fclose(f);
	return def;
}

stock ReadRuntimeSettings()
{
	g_readyDuration = get_cvar_num("mm_ready_seconds");
	g_timeoutDuration = get_cvar_num("mm_timeout_seconds");
	g_clientTimeout = get_cvar_num("mm_client_timeout_seconds");
	g_timeoutsPerTeam = get_cvar_num("mm_timeouts_per_team");
	g_warmupMoney = get_cvar_num("mm_warmup_money");
	// Regulation start money = mp_startmoney of profiles/match.cfg (no own cvar).
	g_matchMoney = ProfileCvarNum("match", "mp_startmoney", 800);
	g_overtimeMoney = get_cvar_num("mm_overtime_money");
	get_cvar_string("mm_hltv_ip", g_hltvIp, charsmax(g_hltvIp));
	g_testMode = get_cvar_num("mm_test_mode");
	g_botTestCvar = get_cvar_num("mm_yapb") != 0;
	g_bombClock = get_cvar_num("mm_bomb_clock") != 0;
	g_bombIcon = get_cvar_num("mm_bomb_icon") != 0;
	// YaPB (metamod plugin) is loaded when its cvars exist.
	g_yapbLoaded = cvar_exists("yb_quota") != 0;
	g_yapbApi = g_yapbLoaded && LibraryExists("yapb", LibType_Library);
	if (g_yapbLoaded && cvar_exists("yb_csdm_mode") && get_cvar_num("yb_csdm_mode") != 3)
	{
		set_cvar_num("yb_csdm_mode", 3);
	}
	g_botDifficulty = clamp(get_cvar_num("mm_yapb_difficulty"), 0, 4);
	new tiePolicy[16], noVotePolicy[16];
	get_cvar_string("mm_map_tie_policy", tiePolicy, charsmax(tiePolicy));
	get_cvar_string("mm_map_no_vote_policy", noVotePolicy, charsmax(noVotePolicy));
	g_mapTiePolicy = equali(tiePolicy, "first") ? 1 : 0;
	g_mapNoVotePolicy = equali(noVotePolicy, "first") ? 1 : 0;
	if (g_timeoutDuration < 30) g_timeoutDuration = 30;
	if (g_clientTimeout < 60) g_clientTimeout = 300;
	if (g_timeoutsPerTeam < 0) g_timeoutsPerTeam = 3;
	if (g_warmupMoney < 800) g_warmupMoney = 16000;
	if (g_matchMoney < 800) g_matchMoney = 800;
	if (g_overtimeMoney < 800) g_overtimeMoney = 10000;
}

stock LoadPersistentMode()
{
	if (!file_exists(MODE_FILE))
	{
		g_mode = 5;
		g_pendingMode = 0;
		SavePersistentMode();
		return;
	}
	new f = fopen(MODE_FILE, "rt");
	if (!f)
	{
		return;
	}
	new line[32];
	if (fgets(f, line, charsmax(line)))
	{
		trim(line);
		new value = str_to_num(line);
		if (value >= 1 && value <= 5)
		{
			g_mode = value;
		}
	}
	line[0] = 0;
	if (!feof(f) && fgets(f, line, charsmax(line)))
	{
		trim(line);
		new value = str_to_num(line);
		if (value >= 1 && value <= 5)
		{
			g_pendingMode = value;
		}
	}
	fclose(f);
}

stock SavePersistentMode()
{
	new f = fopen(MODE_FILE, "wt");
	if (!f)
	{
		return;
	}
	fprintf(f, "%d^n%d^n", g_mode, g_pendingMode);
	fclose(f);
}

stock LoadPersistentMr()
{
	g_configMaxRounds = max(2, get_cvar_num("mm_maxrounds"));
	if (!file_exists(MR_FILE))
	{
		return;
	}
	new f = fopen(MR_FILE, "rt");
	if (!f)
	{
		return;
	}
	new line[16];
	if (fgets(f, line, charsmax(line)))
	{
		trim(line);
		new value = str_to_num(line);
		if (value == 24 || value == 30)
		{
			set_cvar_num("mm_maxrounds", value);
		}
	}
	fclose(f);
}

stock SavePersistentMr(rounds)
{
	new f = fopen(MR_FILE, "wt");
	if (!f)
	{
		return;
	}
	fprintf(f, "%d^n", rounds);
	fclose(f);
}

stock ApplyPendingMode(bool:announce = false)
{
	if (g_pendingMode > 0)
	{
		g_mode = g_pendingMode;
		g_pendingMode = 0;
		SavePersistentMode();
		if (announce)
		{
			client_print(0, print_chat, "[MM] Queued mode %dv%d is now active.", g_mode, g_mode);
		}
	}
}

stock LoadMapPool()
{
	g_mapCount = 0;
	if (!file_exists(MAP_POOL_FILE))
	{
		LogMatch("ERROR: map pool file missing: %s", MAP_POOL_FILE);
		return;
	}
	new f = fopen(MAP_POOL_FILE, "rt");
	if (!f)
	{
		LogMatch("ERROR: cannot open map pool file: %s", MAP_POOL_FILE);
		return;
	}
	new line[64];
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || line[0] == ';' || line[0] == '#')
		{
			continue;
		}
		if (contain(line, " ") != -1 || !is_map_valid(line) || FindMapIndex(line) != -1 || g_mapCount >= MAX_MAPS)
		{
			LogMatch("map pool entry rejected: %s", line);
			continue;
		}
		copy(g_maps[g_mapCount++], MAX_MAP_NAME - 1, line);
	}
	fclose(f);
	LogMatch("map pool loaded valid=%d", g_mapCount);
}

stock LoadMapTransitionRoster()
{
	g_savedRosterCount = 0;
	arrayset(g_savedRosterUsed, false, sizeof g_savedRosterUsed);
	g_resumingMap = false;
	if (!file_exists(ROSTER_FILE))
	{
		return;
	}
	new f = fopen(ROSTER_FILE, "rt");
	if (!f)
	{
		return;
	}
	new line[96], team[8], auth[MAX_AUTHID];
	if (!fgets(f, line, charsmax(line)))
	{
		fclose(f);
		delete_file(ROSTER_FILE);
		return;
	}
	trim(line);
	if (!equal(line, "resume"))
	{
		fclose(f);
		delete_file(ROSTER_FILE);
		return;
	}
	g_resumingMap = true;
	while (g_savedRosterCount < 12 && !feof(f))
	{
		if (!fgets(f, line, charsmax(line)))
		{
			break;
		}
		trim(line);
		if (!line[0])
		{
			continue;
		}
		team[0] = 0;
		auth[0] = 0;
		parse(line, team, charsmax(team), auth, charsmax(auth));
		new value = str_to_num(team);
		if ((value == TEAM_A || value == TEAM_B) && auth[0])
		{
			g_savedRosterTeam[g_savedRosterCount] = value;
			copy(g_savedRosterAuth[g_savedRosterCount], MAX_AUTHID - 1, auth);
			g_savedRosterCount++;
		}
	}
	fclose(f);
	LogMatch("map transition roster loaded count=%d", g_savedRosterCount);
}

stock bool:PersistRosterForMap()
{
	new bool:stableIds = true;
	new auth[MAX_AUTHID];
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		PlayerKey(id, auth, charsmax(auth));
		if (!StableAuthId(auth))
		{
			stableIds = false;
			break;
		}
	}
	new f = fopen(ROSTER_FILE, "wt");
	if (f)
	{
		fputs(f, "resume^n");
	}
	g_savedRosterCount = 0;
	if (!stableIds)
	{
		if (f)
		{
			fclose(f);
		}
		LogMatch("map transition roster will require manual reassignment: no stable player key available");
		return true;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		PlayerKey(id, auth, charsmax(auth));
		if (f)
		{
			fprintf(f, "%d %s^n", g_rosterTeam[id], auth);
		}
		if (g_savedRosterCount < 12)
		{
			g_savedRosterTeam[g_savedRosterCount] = g_rosterTeam[id];
			copy(g_savedRosterAuth[g_savedRosterCount], MAX_AUTHID - 1, auth);
			g_savedRosterCount++;
		}
	}
	if (f)
	{
		fclose(f);
	}
	return true;
}
