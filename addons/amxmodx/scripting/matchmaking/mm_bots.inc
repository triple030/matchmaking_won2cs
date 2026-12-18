#if defined _mm_bots_included
	#endinput
#endif
#define _mm_bots_included

// ---- YaPB bot mode, balance, adaptive skill, bot fill, bombsite calls, eco, and follow ----

stock StartBotTestMode()
{
	if (!g_botTestCvar)
	{
		return;
	}
	if (!g_yapbLoaded)
	{
		LogMatch("WARNING: mm_yapb 1 but YaPB is not loaded (metamod plugins.ini); bot mode off");
		return;
	}
	set_cvar_string("yb_quota_mode", "normal");
	set_cvar_num("yb_quota", 0);
	set_cvar_num("yb_difficulty", g_botDifficulty);
	set_cvar_string("yb_join_team", "any");
	// Disable YaPB CSDM mode: yb_csdm_mode 1/2 overwrites pev_maxspeed 1.0 and skips weapon buying.
	if (cvar_exists("yb_csdm_mode"))
	{
		set_cvar_num("yb_csdm_mode", 3);
	}
	g_botSkillNow = g_botDifficulty;
	remove_task(TASK_BOT_ROUND);
	set_task(1.0, "BotRoundTick", TASK_BOT_ROUND, "", 0, "b");
	g_botBalanceHoldUntil = get_gametime() + 6.0;
	remove_task(TASK_BOT_BALANCE);
	set_task(2.0, "BotBalanceTick", TASK_BOT_BALANCE, "", 0, "b");
	LogMatch("bot mode active (YaPB via yb_quota, difficulty %d)", g_botDifficulty);
}

public BotBalanceTick(taskid)
{
	if (!BotTestActive())
	{
		return;
	}
	// Bots are always ready.
	new bool:readyChanged;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && is_user_bot(id) && g_rosterTeam[id] != TEAM_NONE && !g_ready[id] && (IsPreMatch() || g_phase == PH_POSTMATCH))
		{
			g_ready[id] = true;
			readyChanged = true;
		}
	}
	if (readyChanged && IsPreMatch())
	{
		CheckReadyCount();
	}
	// Fill / trim only before a match (never touch the roster of a running match).
	if (!IsPreMatch() || g_readyRestartActive || g_mapChangePending || g_knifeVoteActive || get_gametime() < g_botBalanceHoldUntil)
	{
		return;
	}
	new humansT, humansCT, botsT[MAX_PLAYERS], botsCT[MAX_PLAYERS], nBotsT, nBotsCT, botsJoining;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new CsTeams:side = cs_get_user_team(id);
		if (is_user_bot(id))
		{
			if (side == CS_TEAM_T) botsT[nBotsT++] = id;
			else if (side == CS_TEAM_CT) botsCT[nBotsCT++] = id;
			else botsJoining++;
		}
		else if (side == CS_TEAM_T) humansT++;
		else if (side == CS_TEAM_CT) humansCT++;
	}
	new wantT = (humansT + humansCT > 0) ? max(0, g_mode - humansT) : 0;
	new wantCT = (humansT + humansCT > 0) ? max(0, g_mode - humansCT) : 0;
	new quota = wantT + wantCT;
	if (get_cvar_num("yb_quota") != quota)
	{
		set_cvar_num("yb_quota", quota);
		g_botBalanceHoldUntil = get_gametime() + 5.0;
		LogMatch("bot quota %d (mode %dv%d, humans T=%d CT=%d)", quota, g_mode, g_mode, humansT, humansCT);
		return;
	}
	if (botsJoining > 0)
	{
		return;
	}
	new bot, CsTeams:to;
	if (nBotsT > wantT && nBotsCT < wantCT) { bot = botsT[0]; to = CS_TEAM_CT; }
	else if (nBotsCT > wantCT && nBotsT < wantT) { bot = botsCT[0]; to = CS_TEAM_T; }
	if (bot)
	{
		QuietRemoveFromRound(bot);
		SetUserSide(bot, to);
		dllfunc(DLLFunc_Spawn, bot);
		g_botBalanceHoldUntil = get_gametime() + 2.0;
		LogMatch("bot moved to %s to even the sides (bots T=%d/%d CT=%d/%d)", to == CS_TEAM_CT ? "CT" : "T", nBotsT, wantT, nBotsCT, wantCT);
	}
}

stock KickAllBots()
{
	if (BotTestActive())
	{
		set_cvar_num("yb_quota", 0);
	}
}

stock CmdBotSkill(id, const text[])
{
	if (!BotTestActive())
	{
		client_print(id, print_chat, "[MM] Bot mode is not active on this server.");
		return;
	}
	new space = contain(text, " ");
	if (space < 0 || !isdigit(text[space + 1]))
	{
		client_print(id, print_chat, "[MM] Bot skill is %d (0 newbie, 1 average, 2 normal, 3 pro, 4 godlike). Change: /botskill 0-4", g_botDifficulty);
		return;
	}
	g_botDifficulty = clamp(str_to_num(text[space + 1]), 0, 4);
	set_cvar_num("mm_yapb_difficulty", g_botDifficulty);
	set_cvar_num("yb_difficulty", g_botDifficulty);
	g_botSkillNow = g_botDifficulty;
	client_print(0, print_chat, "[MM] %s set the bot skill to %d.", g_cachedName[id], g_botDifficulty);
}

// ---- Adaptive bot skill (mm_yapb_adaptive 1) ----

stock ApplyBotSkill(level, bool:announce)
{
	level = clamp(level, 0, 4);
	if (level == g_botSkillNow)
	{
		return;
	}
	g_botSkillNow = level;
	set_cvar_num("yb_difficulty", level);
	if (announce)
	{
		client_print(0, print_chat, "[MM] Bot skill adjusted to %d (base %d, score %d:%d).", level, g_botDifficulty, g_matchScoreA, g_matchScoreB);
		LogMatch("adaptive bot skill %d (base %d, score %d:%d)", level, g_botDifficulty, g_matchScoreA, g_matchScoreB);
	}
}

stock ResetBotSkill()
{
	if (BotTestActive())
	{
		g_botSkillNow = -1;
		ApplyBotSkill(g_botDifficulty, false);
	}
}

stock AdaptBotSkill()
{
	if (!BotTestActive() || !get_cvar_num("mm_yapb_adaptive"))
	{
		return;
	}
	new humansA, humansB;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new slot = g_liveRosterSlot[e];
		if (slot > 0 && is_user_connected(slot) && !is_user_bot(slot))
		{
			if (g_liveRosterTeam[e] == TEAM_A) humansA++;
			else if (g_liveRosterTeam[e] == TEAM_B) humansB++;
		}
	}
	if (humansA == humansB)
	{
		ApplyBotSkill(g_botDifficulty, true);
		return;
	}
	new lead = (humansA > humansB) ? (g_matchScoreA - g_matchScoreB) : (g_matchScoreB - g_matchScoreA);
	ApplyBotSkill(g_botDifficulty + clamp(lead / 3, -2, 2), true);
}

// ---- Bot replaces a human who did not come back (bot match) ----

stock BotFillEntry(e)
{
	g_liveRosterGoneAt[e] = 0.0;
	if (g_liveRosterKey[e][0] && !equal(g_liveRosterKey[e], "BOT:", 4))
	{
		copy(g_liveRosterHumanKey[e], charsmax(g_liveRosterHumanKey[]), g_liveRosterKey[e]);
	}
	if (g_liveRosterKicked[e])
	{
		g_liveRosterHumanKey[e][0] = 0;
	}
	g_liveRosterBotFill[e] = true;
	set_cvar_string("yb_join_team", SideForIdentity(g_liveRosterTeam[e]) == CS_TEAM_CT ? "CT" : "T");
	set_cvar_num("yb_quota", get_cvar_num("yb_quota") + 1);
	new teamName[8];
	GetTeamName(g_liveRosterTeam[e], teamName, charsmax(teamName));
	LogMatch("bot match: bot requested for the slot of %s (entry=%d team=%s)", g_liveRosterName[e], e, teamName);
	client_print(0, print_chat, "[MM] %s did not come back - a bot takes the slot in Team %s.", g_liveRosterName[e], teamName);
}

public AssignFillBot(taskid)
{
	new bot = taskid - TASK_BOT_FILL_BASE;
	if (!is_user_connected(bot) || !is_user_bot(bot) || !IsLivePhase() || g_playerLiveEntry[bot] >= 0)
	{
		return;
	}
	new stale = -1;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (!g_liveRosterBotFill[e])
		{
			continue;
		}
		if (!LiveEntryFree(e))
		{
			if (stale < 0)
			{
				stale = e;
			}
			continue;
		}
		g_liveRosterBotFill[e] = false;
		g_liveRosterGoneAt[e] = 0.0;
		g_liveRosterSlot[e] = bot;
		g_playerLiveEntry[bot] = e;
		g_rosterTeam[bot] = g_liveRosterTeam[e];
		PlayerKey(bot, g_liveRosterKey[e], charsmax(g_liveRosterKey[]));
		get_user_name(bot, g_liveRosterName[e], charsmax(g_liveRosterName[]));
		g_liveRestoreMoney[bot] = g_liveRosterMoney[e];
		set_cvar_string("yb_join_team", "any");
		for (new o = 0; o < g_liveRosterCount; o++)
		{
			if (g_liveRosterBotFill[o] && LiveEntryFree(o))
			{
				set_cvar_string("yb_join_team", SideForIdentity(g_liveRosterTeam[o]) == CS_TEAM_CT ? "CT" : "T");
				break;
			}
		}
		LogMatch("bot match: bot %s took entry=%d money=%d", g_liveRosterName[e], e, g_liveRosterMoney[e]);
		ScheduleLiveTeamCheck(bot);
		return;
	}
	if (stale >= 0)
	{
		g_liveRosterBotFill[stale] = false;
		set_cvar_string("yb_join_team", "any");
		server_cmd("kick #%d", get_user_userid(bot));
		set_cvar_num("yb_quota", max(0, get_cvar_num("yb_quota") - 1));
		LogMatch("bot match: fill bot %s removed again, %s is back in the slot (entry=%d)", g_cachedName[bot], g_liveRosterName[stale], stale);
	}
}

// ---- Bombsite calls: chat "a" / "b" (needs the yapb_amxx module) ----

stock LoadBombsites()
{
	g_bombsiteCount = 0;
	new ent = -1;
	while ((ent = find_ent_by_class(ent, "func_bomb_target")) > 0 && g_bombsiteCount < 2)
	{
		new Float:mins[3], Float:maxs[3];
		pev(ent, pev_absmin, mins);
		pev(ent, pev_absmax, maxs);
		for (new i = 0; i < 3; i++) g_bombsite[g_bombsiteCount][i] = (mins[i] + maxs[i]) * 0.5;
		g_bombsite[g_bombsiteCount][2] = mins[2] + 16.0;
		g_bombsiteCount++;
	}
	ent = -1;
	while ((ent = find_ent_by_class(ent, "info_bomb_target")) > 0 && g_bombsiteCount < 2)
	{
		pev(ent, pev_origin, g_bombsite[g_bombsiteCount]);
		g_bombsiteCount++;
	}
	if (g_bombsiteCount == 2 && file_exists(BOMBSITE_SWAP_FILE))
	{
		new f = fopen(BOMBSITE_SWAP_FILE, "rt");
		if (f)
		{
			new line[64];
			while (!feof(f))
			{
				fgets(f, line, charsmax(line));
				trim(line);
				if (line[0] && line[0] != ';' && line[0] != '/' && equali(line, g_currentMap))
				{
					new Float:tmp[3];
					tmp = g_bombsite[0];
					g_bombsite[0] = g_bombsite[1];
					g_bombsite[1] = tmp;
					break;
				}
			}
			fclose(f);
		}
	}
}

stock bool:IsSiteCall(const text[], &site)
{
	static const calls[][] = { "a", "b", "go a", "go b", "take a", "take b", "lets take a", "lets take b",
		"let's take a", "let's take b", "rush a", "rush b", "a site", "b site", "/a", "/b" };
	for (new i = 0; i < sizeof calls; i++)
	{
		if (equal(text, calls[i]))
		{
			new letter = (contain(calls[i], "site") >= 0) ? calls[i][0] : calls[i][strlen(calls[i]) - 1];
			site = (letter == 'a') ? 1 : 2;
			return true;
		}
	}
	return false;
}

stock CmdSiteCall(id, site)
{
	new sideIndex = BotSideIndex(id);
	if (!BotTestActive() || !g_yapbApi || sideIndex < 0 || !is_user_alive(id) || g_phase == PH_KNIFE)
	{
		return;
	}
	if (g_bombsiteCount == 0)
	{
		LoadBombsites();
	}
	if (site > g_bombsiteCount)
	{
		return;
	}
	g_siteCall[sideIndex] = site;
	g_followLeader[sideIndex] = 0;
	for (new b = 1; b <= get_maxplayers(); b++)
	{
		if (is_user_connected(b) && is_user_bot(b) && BotSideIndex(b) == sideIndex)
		{
			g_siteApplied[b] = false;
		}
	}
	LogMatch("site call %s by %s", site == 1 ? "A" : "B", g_cachedName[id]);
	BotRoundTick(TASK_BOT_ROUND);
}

public CmdAdminSites(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	LoadBombsites();
	console_print(id, "[MM] map %s: %d bombsite(s), yapb_amxx %s", g_currentMap, g_bombsiteCount, g_yapbApi ? "loaded" : "not loaded");
	for (new i = 0; i < g_bombsiteCount; i++)
	{
		console_print(id, "  %s = %.0f %.0f %.0f", i == 0 ? "A" : "B", g_bombsite[i][0], g_bombsite[i][1], g_bombsite[i][2]);
	}
	console_print(id, "  wrong way round? add the map name to %s", BOMBSITE_SWAP_FILE);
	return PLUGIN_HANDLED;
}

// ---- Team eco and radio follow ----

stock CmdEcoCall(id)
{
	new sideIndex = BotSideIndex(id);
	if (!BotTestActive() || sideIndex < 0 || !IsLivePhase() || g_phase == PH_KNIFE)
	{
		return;
	}
	new bool:now = InFreezeTime() || BuyTimeOpen();
	g_ecoCall[sideIndex] = now ? 1 : 2;
	LogMatch("eco call (%s) by %s", now ? "this round" : "next round", g_cachedName[id]);
	if (now)
	{
		for (new b = 1; b <= get_maxplayers(); b++)
		{
			if (is_user_alive(b) && is_user_bot(b) && BotSideIndex(b) == sideIndex)
			{
				StartBotEco(b);
			}
		}
	}
}

stock StartBotEco(bot)
{
	if (g_ecoActive[bot])
	{
		return;
	}
	g_ecoActive[bot] = true;
	g_ecoSavedMoney[bot] = cs_get_user_money(bot);
	cs_set_user_money(bot, 0, 0);
}

stock EndBotEco(bot)
{
	if (!g_ecoActive[bot])
	{
		return;
	}
	g_ecoActive[bot] = false;
	if (is_user_connected(bot))
	{
		cs_set_user_money(bot, min(16000, g_ecoSavedMoney[bot] + cs_get_user_money(bot)), 0);
	}
}

stock EndAllBotEco()
{
	for (new b = 1; b <= MAX_PLAYERS; b++)
	{
		EndBotEco(b);
	}
}

stock BotRoundStart()
{
	g_siteCall[0] = 0;
	g_siteCall[1] = 0;
	g_followLeader[0] = 0;
	g_followLeader[1] = 0;
	for (new s = 0; s < 2; s++)
	{
		g_ecoCall[s] = (g_ecoCall[s] == 2) ? 1 : 0;
	}
}

stock BotSpawned(bot)
{
	new sideIndex = BotSideIndex(bot);
	if (BotTestActive() && IsLivePhase() && sideIndex >= 0 && g_ecoCall[sideIndex] == 1)
	{
		StartBotEco(bot);
	}
}

public BotRoundTick(taskid)
{
	if (!BotTestActive())
	{
		return;
	}
	if (g_botSkillNow >= 0 && get_cvar_num("yb_difficulty") != g_botSkillNow)
	{
		set_cvar_num("yb_difficulty", g_botSkillNow);
	}
	if (cvar_exists("yb_csdm_mode") && get_cvar_num("yb_csdm_mode") != 3)
	{
		set_cvar_num("yb_csdm_mode", 3);
	}
	new bool:moving = !InFreezeTime() && !g_awaitingFreeze;
	for (new b = 1; b <= get_maxplayers(); b++)
	{
		if (!is_user_connected(b) || !is_user_bot(b))
		{
			continue;
		}
		if (g_ecoActive[b] && !InFreezeTime() && !BuyTimeOpen())
		{
			EndBotEco(b);
		}
		new sideIndex = BotSideIndex(b);
		if (g_yapbApi && moving && sideIndex >= 0 && g_siteCall[sideIndex] && !g_siteApplied[b] && is_user_alive(b))
		{
			g_siteApplied[b] = true;
			yb_set_bot_goal_origin(b, g_bombsite[g_siteCall[sideIndex] - 1]);
		}
		if (g_yapbApi && moving && sideIndex >= 0 && is_user_alive(b))
		{
			BotFollowTick(b, sideIndex);
		}
	}
}

stock HandleBotRadio(sender, const audio[])
{
	if (!BotTestActive() || sender < 1 || sender > MAX_PLAYERS || !is_user_alive(sender) || is_user_bot(sender))
	{
		return;
	}
	if (g_radioHandledAt[sender] == get_gametime())
	{
		return;
	}
	new sideIndex = BotSideIndex(sender);
	if (sideIndex < 0)
	{
		return;
	}
	if (contain(audio, "MRAD_FOLLOWME") != -1)
	{
		g_radioHandledAt[sender] = get_gametime();
		g_followLeader[sideIndex] = sender;
		g_siteCall[sideIndex] = 0;
		DebugMatch("bots follow %s", g_cachedName[sender]);
	}
	else if (contain(audio, "MRAD_POSITION") != -1 && g_followLeader[sideIndex])
	{
		g_radioHandledAt[sender] = get_gametime();
		g_followLeader[sideIndex] = 0;
		DebugMatch("bots stop following %s", g_cachedName[sender]);
	}
}

stock BotFollowTick(bot, sideIndex)
{
	new leader = g_followLeader[sideIndex];
	if (!leader)
	{
		return;
	}
	if (!is_user_alive(leader) || BotSideIndex(leader) != sideIndex)
	{
		g_followLeader[sideIndex] = 0;
		return;
	}
	new Float:lo[3], Float:bo[3];
	pev(leader, pev_origin, lo);
	pev(bot, pev_origin, bo);
	if (get_distance_f(lo, bo) > 200.0)
	{
		yb_set_bot_goal_origin(bot, lo);
	}
}

// ---- "drop [weapon]" and "drop bomb": bots buy or drop weapons for teammates ----

stock WeaponPrice(w)
{
	switch (w)
	{
		case CSW_AK47: return 2500;
		case CSW_M4A1: return 3100;
		case CSW_FAMAS: return 2250;
		case CSW_GALIL: return 2000;
		case CSW_SG552: return 3500;
		case CSW_AUG: return 3500;
		case CSW_AWP: return 4750;
		case CSW_SCOUT: return 2750;
		case CSW_G3SG1: return 5000;
		case CSW_SG550: return 4200;
		case CSW_M3: return 1700;
		case CSW_XM1014: return 3000;
		case CSW_MP5NAVY: return 1500;
		case CSW_UMP45: return 1700;
		case CSW_P90: return 2350;
		case CSW_MAC10: return 1400;
		case CSW_TMP: return 1250;
		case CSW_M249: return 5750;
		case CSW_DEAGLE: return 650;
		case CSW_USP: return 500;
		case CSW_GLOCK18: return 400;
		case CSW_P228: return 600;
		case CSW_ELITE: return 1000;
		case CSW_FIVESEVEN: return 750;
	}
	return 0;
}

stock MaxBpAmmo(w)
{
	switch (w)
	{
		case CSW_AWP: return 30;
		case CSW_M249: return 200;
		case CSW_M3, CSW_XM1014: return 32;
		case CSW_UMP45, CSW_MAC10, CSW_P90: return 100;
		case CSW_MP5NAVY, CSW_TMP, CSW_GLOCK18, CSW_ELITE: return 120;
		case CSW_DEAGLE: return 35;
		case CSW_USP, CSW_FIVESEVEN: return 100;
		case CSW_P228: return 52;
		case CSW_FAMAS, CSW_GALIL: return 90;
	}
	return 90;
}

// Team-only weapons in CS 1.5 / 1.6 (sideIndex 0 = T, 1 = CT).
stock bool:SideCanBuy(w, sideIndex)
{
	switch (w)
	{
		case CSW_GALIL: return g_isCs16 && sideIndex == 0;
		case CSW_FAMAS: return g_isCs16 && sideIndex == 1;
		case CSW_AK47, CSW_SG552, CSW_G3SG1, CSW_MAC10, CSW_ELITE: return sideIndex == 0;
		case CSW_M4A1, CSW_AUG, CSW_SG550, CSW_TMP, CSW_FIVESEVEN: return sideIndex == 1;
	}
	return true;
}

stock WeaponFromName(const arg[])
{
	new name[32];
	if (equal(arg, "ak")) copy(name, charsmax(name), "ak47");
	else if (equal(arg, "m4")) copy(name, charsmax(name), "m4a1");
	else if (equal(arg, "famas") || equal(arg, "clarion")) copy(name, charsmax(name), "famas");
	else if (equal(arg, "galil") || equal(arg, "defender")) copy(name, charsmax(name), "galil");
	else if (equal(arg, "mp5")) copy(name, charsmax(name), "mp5navy");
	else if (equal(arg, "para")) copy(name, charsmax(name), "m249");
	else if (equal(arg, "krieg")) copy(name, charsmax(name), "sg552");
	else if (equal(arg, "auto")) copy(name, charsmax(name), "xm1014");
	else if (equal(arg, "deag") || equal(arg, "deagle") || equal(arg, "de")) copy(name, charsmax(name), "deagle");
	else if (equal(arg, "glock")) copy(name, charsmax(name), "glock18");
	else if (equal(arg, "dual") || equal(arg, "elites") || equal(arg, "dualies")) copy(name, charsmax(name), "elite");
	else if (equal(arg, "five7") || equal(arg, "57") || equal(arg, "five")) copy(name, charsmax(name), "fiveseven");
	else if (equal(arg, "228")) copy(name, charsmax(name), "p228");
	else copy(name, charsmax(name), arg);
	new full[40];
	formatex(full, charsmax(full), "weapon_%s", name);
	new w = get_weaponid(full);
	return (w > 0 && WeaponPrice(w) > 0) ? w : 0;
}

// Slot of a weapon: pistols vs. primaries (the bot swaps only the weapon of that slot).
stock WeaponSlotMask(w)
{
	return ((1 << w) & SECONDARY_WEAPONS) ? SECONDARY_WEAPONS : PRIMARY_WEAPONS;
}

stock BotSlotWeapon(bot, mask)
{
	new weapons[32], num, found;
	get_user_weapons(bot, weapons, num);
	for (new i = 0; i < num; i++)
	{
		if ((1 << weapons[i]) & mask)
		{
			found = weapons[i];
		}
	}
	return found;
}

stock bool:BotCanBuy(bot, w)
{
	return cs_get_user_buyzone(bot) && (!IsLivePhase() || InFreezeTime() || BuyTimeOpen()) && RealMoney(bot) >= WeaponPrice(w);
}

stock BotSpend(bot, price)
{
	new current = cs_get_user_money(bot);
	if (g_ecoActive[bot])
	{
		new fromSaved = min(price, g_ecoSavedMoney[bot]);
		g_ecoSavedMoney[bot] -= fromSaved;
		cs_set_user_money(bot, max(0, current - (price - fromSaved)), 0);
	}
	else
	{
		cs_set_user_money(bot, max(0, current - price), 1);
	}
}

stock BotBuyWeapon(bot, w)
{
	new name[32];
	get_weaponname(w, name, charsmax(name));
	BotSpend(bot, WeaponPrice(w));
	give_item(bot, name);
	cs_set_user_bpammo(bot, w, MaxBpAmmo(w));
}

// Drops weapon w of the bot and returns the new weapon box (0 if none), skipping box "known".
stock BotDropWeapon(bot, w, known = 0)
{
	new name[32];
	get_weaponname(w, name, charsmax(name));
	engclient_cmd(bot, "drop", name);
	new box = -1, found;
	while ((box = find_ent_by_class(box, "weaponbox")) > 0)
	{
		if (box != known && pev(box, pev_owner) == bot)
		{
			found = box;
		}
	}
	return found;
}

stock MoveBoxTo(box, target)
{
	if (box <= 0 || !pev_valid(box))
	{
		return;
	}
	new Float:origin[3];
	pev(target, pev_origin, origin);
	origin[2] += 8.0;
	engfunc(EngFunc_SetOrigin, box, origin);
	set_pev(box, pev_velocity, Float:{0.0, 0.0, 0.0});
}

stock BotBuyForPlayer(bot, w, id)
{
	new old = BotSlotWeapon(bot, WeaponSlotMask(w)), boxOld;
	if (old)
	{
		new oldName[32];
		get_weaponname(old, oldName, charsmax(oldName));
		new ent = find_ent_by_owner(-1, oldName, bot);
		g_pickupClip[bot] = (ent > 0) ? cs_get_weapon_ammo(ent) : -1;
		g_pickupBpAmmo[bot] = cs_get_user_bpammo(bot, old);
		boxOld = BotDropWeapon(bot, old);
	}
	BotBuyWeapon(bot, w);
	MoveBoxTo(BotDropWeapon(bot, w, boxOld), id);
	if (old)
	{
		MoveBoxTo(boxOld, bot);
		g_pickupBox[bot] = boxOld;
		g_pickupWeapon[bot] = old;
		remove_task(TASK_BOT_PICKUP_BASE + bot);
		set_task(1.0, "BotPickupCheck", TASK_BOT_PICKUP_BASE + bot);
	}
}

public BotPickupCheck(taskid)
{
	new bot = taskid - TASK_BOT_PICKUP_BASE;
	new w = g_pickupWeapon[bot];
	g_pickupWeapon[bot] = 0;
	if (!w || !is_user_alive(bot) || !is_user_bot(bot) || BotSlotWeapon(bot, WeaponSlotMask(w)))
	{
		return;
	}
	new box = g_pickupBox[bot];
	if (box > 0 && pev_valid(box) && pev(box, pev_owner) == bot)
	{
		new cls[16];
		pev(box, pev_classname, cls, charsmax(cls));
		if (equal(cls, "weaponbox"))
		{
			set_pev(box, pev_nextthink, get_gametime() + 0.1);
		}
	}
	new name[32];
	get_weaponname(w, name, charsmax(name));
	give_item(bot, name);
	new ent = find_ent_by_owner(-1, name, bot);
	if (ent > 0 && g_pickupClip[bot] >= 0)
	{
		cs_set_weapon_ammo(ent, g_pickupClip[bot]);
	}
	cs_set_user_bpammo(bot, w, g_pickupBpAmmo[bot]);
	LogMatch("bot %s got its %s back (fallback)", g_cachedName[bot], name);
}

stock NearestBot(id, sideIndex, mode, w)
{
	// mode 0: carries w, 1: can buy w now, 2: carries any primary
	new Float:origin[3], best, Float:bestDist = 1000.0;
	pev(id, pev_origin, origin);
	for (new b = 1; b <= get_maxplayers(); b++)
	{
		if (!is_user_alive(b) || !is_user_bot(b) || BotSideIndex(b) != sideIndex)
		{
			continue;
		}
		if ((mode == 0 && BotSlotWeapon(b, WeaponSlotMask(w)) != w)
			|| (mode == 1 && !BotCanBuy(b, w))
			|| (mode == 2 && !BotSlotWeapon(b, PRIMARY_WEAPONS)))
		{
			continue;
		}
		new Float:botOrigin[3];
		pev(b, pev_origin, botOrigin);
		new Float:dist = get_distance_f(origin, botOrigin);
		if (dist < bestDist)
		{
			bestDist = dist;
			best = b;
		}
	}
	return best;
}

stock BotDropBomb(id, sideIndex)
{
	if (sideIndex != 0)
	{
		client_print(id, print_chat, "[MM] Only Terrorists carry the bomb.");
		return;
	}
	new Float:origin[3], carrier, Float:bestDist = 1000.0;
	pev(id, pev_origin, origin);
	for (new b = 1; b <= get_maxplayers(); b++)
	{
		if (is_user_alive(b) && is_user_bot(b) && BotSideIndex(b) == 0 && user_has_weapon(b, CSW_C4))
		{
			new Float:botOrigin[3];
			pev(b, pev_origin, botOrigin);
			new Float:dist = get_distance_f(origin, botOrigin);
			if (dist < bestDist)
			{
				bestDist = dist;
				carrier = b;
			}
		}
	}
	if (!carrier)
	{
		client_print(id, print_chat, "[MM] No bot of your team near you carries the bomb.");
		return;
	}
	new botName[MAX_PLAYER_NAME], msg[96];
	get_user_name(carrier, botName, charsmax(botName));
	MoveBoxTo(BotDropWeapon(carrier, CSW_C4), id);
	formatex(msg, charsmax(msg), "[MM] %s drops the bomb for %s.", botName, g_cachedName[id]);
	TeamPrint(0, msg);
	LogMatch("%s", msg);
}

stock CmdBotDrop(id, const text[])
{
	new sideIndex = BotSideIndex(id);
	if (!BotTestActive() || sideIndex < 0 || !is_user_alive(id))
	{
		return;
	}
	if (g_phase == PH_KNIFE || g_timeoutActive || g_timeoutBuyWindowActive)
	{
		client_print(id, print_chat, "[MM] Dropping weapons is not possible now.");
		return;
	}
	if (equal(text, "drop bomb") || equal(text, "drop c4"))
	{
		BotDropBomb(id, sideIndex);
		return;
	}
	new wanted;
	if (text[4] == ' ' && text[5])
	{
		wanted = WeaponFromName(text[5]);
		if (!wanted)
		{
			client_print(id, print_chat, "[MM] Unknown weapon ^"%s^" (e.g. ak47, m4a1, awp, mp5, m3, deagle, usp, glock).", text[5]);
			return;
		}
		if (!SideCanBuy(wanted, sideIndex))
		{
			client_print(id, print_chat, "[MM] Your side cannot buy that weapon.");
			return;
		}
	}
	new msg[128], botName[MAX_PLAYER_NAME], wname[32];
	new w = wanted ? wanted : (sideIndex == 0 ? CSW_AK47 : CSW_M4A1);
	get_weaponname(w, wname, charsmax(wname));
	new bot;
	if (!wanted && (bot = NearestBot(id, sideIndex, 0, w)))
	{
		get_user_name(bot, botName, charsmax(botName));
		MoveBoxTo(BotDropWeapon(bot, w), id);
		new bool:rebuy = BotCanBuy(bot, w);
		if (rebuy)
		{
			BotBuyWeapon(bot, w);
		}
		formatex(msg, charsmax(msg), "[MM] %s drops his %s for %s%s.", botName, wname[7], g_cachedName[id], rebuy ? " and buys a new one" : "");
	}
	else if ((bot = NearestBot(id, sideIndex, 1, w)))
	{
		get_user_name(bot, botName, charsmax(botName));
		BotBuyForPlayer(bot, w, id);
		formatex(msg, charsmax(msg), "[MM] %s buys a %s for %s ($%d).", botName, wname[7], g_cachedName[id], WeaponPrice(w));
	}
	else if (wanted && (bot = NearestBot(id, sideIndex, 0, w)))
	{
		get_user_name(bot, botName, charsmax(botName));
		MoveBoxTo(BotDropWeapon(bot, w), id);
		formatex(msg, charsmax(msg), "[MM] %s drops his %s for %s.", botName, wname[7], g_cachedName[id]);
	}
	else if (!wanted && (bot = NearestBot(id, sideIndex, 2, 0)))
	{
		new primary = BotSlotWeapon(bot, PRIMARY_WEAPONS);
		get_weaponname(primary, wname, charsmax(wname));
		get_user_name(bot, botName, charsmax(botName));
		MoveBoxTo(BotDropWeapon(bot, primary), id);
		formatex(msg, charsmax(msg), "[MM] %s drops his %s for %s.", botName, wname[7], g_cachedName[id]);
	}
	else
	{
		client_print(id, print_chat, "[MM] No bot of your team nearby can give you a %s (buy zone + buy time + money needed to buy).", wname[7]);
		return;
	}
	new ownPistol = BotSlotWeapon(id, SECONDARY_WEAPONS);
	if (wanted && WeaponSlotMask(wanted) == SECONDARY_WEAPONS && ownPistol && ownPistol != wanted)
	{
		new ownName[32];
		get_weaponname(ownPistol, ownName, charsmax(ownName));
		engclient_cmd(id, "drop", ownName);
	}
	TeamPrint(sideIndex, msg);
	LogMatch("%s", msg);
}
