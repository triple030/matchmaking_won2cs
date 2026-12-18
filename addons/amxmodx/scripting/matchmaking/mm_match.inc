#if defined _mm_match_included
	#endinput
#endif
#define _mm_match_included

stock ResetRoundDamage()
{
	for (new attacker = 1; attacker <= MAX_PLAYERS; attacker++)
	{
		for (new victim = 1; victim <= MAX_PLAYERS; victim++)
		{
			g_damage[attacker][victim] = 0;
			g_hits[attacker][victim] = 0;
		}
	}
}

stock RemoveMapWeapons()
{
	new entity = -1;
	while ((entity = find_ent_by_class(entity, "weaponbox")) > 0)
	{
		remove_entity(entity);
	}
}

stock SetAllParticipantMoney(amount)
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && g_rosterTeam[id] != TEAM_NONE && !is_user_hltv(id))
		{
			cs_set_user_money(id, amount, 1);
		}
	}
}

stock PlayRoundGoSound()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id))
		{
			client_cmd(id, "spk radio/go");
		}
	}
}

// ---- Round lifecycle, scoring, ready-restart confirmation, and match end / result screen ----

public OnRoundStart()
{
	g_freezeEndedAt = get_gametime();
	if (!g_hasBuyTime)
	{
		g_buyUntil = get_gametime() + float(NORMAL_BUY_SECONDS);
		g_switchBuyFix = false;
	}
	else if (g_switchBuyFix)
	{
		g_switchBuyFix = false;
		set_cvar_float("mp_buytime", float(NORMAL_BUY_SECONDS) / 60.0);
	}
	if (g_timeoutRestoreProfilePending && !g_timeoutActive)
	{
		SetBuyTimeFromNow((g_timeoutBuyWindowActive ? g_timeoutBuySeconds : 0) + NORMAL_BUY_SECONDS);
	}
	else if (g_timeoutActive)
	{
		SetBuyTimeFromNow(g_timeoutSeconds + NORMAL_BUY_SECONDS * 2);
	}
	ClearBombState();
	if (g_readyRestartActive)
	{
		g_readyRestartRoundStarts++;
		LogMatch("ready restart observed Round_Start stage=%d phase=%d", g_readyRestartStage, g_phase);
		DebugMatch("Round_Start stage=%d phase=%d final_pending=%d final_observed=%d sv_restartround=%f",
			g_readyRestartStage, g_phase, g_readyFinalRestartPending, g_readyFinalRestartObserved, get_cvar_float("sv_restartround"));
	}
	if (!g_roundFreezeSeen || g_roundStartedAt <= 0.0)
	{
		StartRoundLiveClock();
		g_roundStartedAt = get_gametime() - get_cvar_float("mp_freezetime");
		remove_task(TASK_ROUND_LIVE);
		remove_task(TASK_ROUND_EXPIRY);
		MarkRoundLive(TASK_ROUND_LIVE);
		DebugMatch("Round_Start without freeze-start event; round clock back-dated by freezetime=%f", get_cvar_float("mp_freezetime"));
	}
	g_roundFreezeSeen = false;
	if (IsScoringPhase() && !g_timeoutActive && !g_timeoutBuyWindowActive)
	{
		remove_task(TASK_ROUND_LIVE);
		remove_task(TASK_ROUND_EXPIRY);
		g_roundLive = false;
		MarkRoundLive(TASK_ROUND_LIVE);
		if (g_roundExtSeconds > 0)
		{
			SendRoundTime(VisualRoundRemaining());
		}
	}

	new map[MAX_MAP_NAME];
	get_mapname(map, charsmax(map));
	if (!equal(map, g_currentMap))
	{
		copy(g_currentMap, charsmax(g_currentMap), map);
		if (g_resumingMap)
		{
			ResetReady();
			SetPhase(PH_WARMUP, "warmup");
			client_print(0, print_chat, "[MM] Map vote complete. Check your CT/T team, then complete the ready check.");
		}
		else if (!IsLivePhase())
		{
			ResetReady();
			SetPhase(PH_WARMUP, "warmup");
		}
	}
	g_roundWinner = TEAM_NONE;
	g_roundEndScheduled = false;
	if (!g_damageReportPending)
	{
		ResetRoundDamage();
	}
	if (g_phase == PH_KNIFE)
	{
		for (new id = 1; id <= get_maxplayers(); id++)
		{
			if (is_user_alive(id) && g_rosterTeam[id] != TEAM_NONE)
			{
				ScheduleKnifeLoadout(id);
			}
		}
	}
	if (g_timeoutActive && !task_exists(TASK_TIMEOUT))
	{
		if (!g_timeoutRoundTimePaused)
		{
			g_timeoutSavedRoundSeconds = VisualRoundSeconds();
		}
		LogMatch("WARNING: timeout timer was not running at Round_Start; starting it late");
		StartTimeoutTimer();
	}
}

stock StartRoundLiveClock()
{
	g_roundLive = false;
	g_roundLiveAt = 0.0;
	g_roundTimeAtLive = 0;
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	g_roundStartedAt = get_gametime();
	new Float:freezeTime = get_cvar_float("mp_freezetime");
	if (freezeTime < 0.1)
	{
		freezeTime = 0.1;
	}
	set_task(freezeTime, "MarkRoundLive", TASK_ROUND_LIVE);
}

public OnRoundFreezeStart()
{
	if (g_readyRestartActive)
	{
		DebugMatch("HLTV freeze start stage=%d phase=%d final_pending=%d final_observed=%d sv_restartround=%f",
			g_readyRestartStage, g_phase, g_readyFinalRestartPending, g_readyFinalRestartObserved, get_cvar_float("sv_restartround"));
		if (g_readyFinalRestartPending && !g_readyFinalRestartObserved)
		{
			MarkFinalReadyRestartObserved("HLTV freeze start");
		}
		return;
	}
	HandleFreezeStart("HLTV", get_gametime());
}

stock HandleFreezeStart(const source[], Float:startedAt)
{
	g_roundSerial++;
	g_awaitingFreeze = false;
	g_roundWinner = TEAM_NONE;
	BotRoundStart();
	remove_task(TASK_FREEZE_FALLBACK);
	StartRoundLiveClock();
	g_roundStartedAt = startedAt;
	g_roundFreezeTime = get_cvar_float("mp_freezetime");
	new Float:freezeLeft = g_roundFreezeTime - (get_gametime() - startedAt);
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	set_task(freezeLeft < 0.1 ? 0.1 : freezeLeft, "MarkRoundLive", TASK_ROUND_LIVE);
	if (!g_switchPending && ScoreHudPhase())
	{
		remove_task(TASK_TEAMSCORE_RESEND);
		set_task(0.6, "RoundStartScoreTask", TASK_TEAMSCORE_RESEND);
	}
	remove_task(TASK_ROUND_INFO);
	if (!g_switchPending)
	{
		set_task(g_roundFreezeTime < 2.5 ? 0.1 : 2.0, "RoundStartInfoTask", TASK_ROUND_INFO);
	}
	g_roundFreezeSeen = true;
	DebugMatch("freeze start detected source=%s started_at=%f freeze_left=%f phase=%d timeout_active=%d", source, startedAt, freezeLeft, g_phase, g_timeoutActive);
	if (g_switchPending)
	{
		remove_task(TASK_TIMEOUT_FREEZE_FALLBACK);
		BeginSideSwitch();
	}
	else if (g_timeoutArmed)
	{
		DebugMatch("armed timeout activated at freeze start source=%s", source);
		ActivateTimeout();
	}
	else if (g_timeoutActive && !task_exists(TASK_TIMEOUT))
	{
		remove_task(TASK_TIMEOUT_FREEZE_FALLBACK);
		DebugMatch("timeout timer started at freeze start source=%s", source);
		StartTimeoutTimer();
	}
}

public FreezeStartFallback(taskid)
{
	if (g_awaitingFreeze)
	{
		HandleFreezeStart("round-end fallback", get_gametime());
	}
}

public MarkRoundLive(taskid)
{
	if ((IsScoringPhase() || (g_phase == PH_TIMEOUT && g_timeoutActive)) && !g_roundLive)
	{
		g_roundLive = true;
		g_roundLiveAt = get_gametime();
		g_roundTimeAtLive = VisualRoundSeconds();
		if (IsScoringPhase() && !g_timeoutActive && !g_timeoutBuyWindowActive)
		{
			ArmRoundExpiry();
		}
	}
}

public OnTeamTriggered()
{
	new team[16], reason[48];
	read_logargv(1, team, charsmax(team));
	read_logargv(3, reason, charsmax(reason));
	HandleTeamTriggered(team, reason);
}

stock HandleTeamTriggered(const team[], const reason[])
{
	DebugMatch("team win log team=%s reason=%s phase=%d ready_restart=%d", team, reason, g_phase, g_readyRestartActive);
	if (!IsScoringPhase() || g_readyRestartActive)
	{
		return;
	}
	if (equali(team, "CT"))
	{
		g_roundWinner = IdentityForSide(CS_TEAM_CT);
	}
	else if (equali(team, "TERRORIST"))
	{
		g_roundWinner = IdentityForSide(CS_TEAM_T);
	}
}

public OnRoundDraw()
{
	if (IsScoringPhase() && !g_readyRestartActive)
	{
		g_roundWinner = TEAM_NONE;
	}
}

public OnRoundEnd()
{
	g_roundEndSeen = true;
	if (g_readyRestartActive)
	{
		return;
	}
	if (IsScoringPhase() && g_phase != PH_KNIFE)
	{
		SnapshotDamageReport();
	}
	if (IsScoringPhase() && !g_timeoutRestoreProfilePending)
	{
		EnforceProfileRoundTime();
	}
	g_roundLive = false;
	g_roundStartedAt = 0.0;
	g_roundLiveAt = 0.0;
	g_roundTimeAtLive = 0;
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	g_awaitingFreeze = true;
	remove_task(TASK_FREEZE_FALLBACK);
	set_task(CS_ROUND_RESTART_DELAY, "FreezeStartFallback", TASK_FREEZE_FALLBACK);
	ClearTimeoutBuyWindow();
	ClearBombState();
	EndAllBotEco();
	if (g_timeoutRestoreProfilePending)
	{
		new profile[24];
		copy(profile, charsmax(profile), g_timeoutBeforePhase == PH_OVERTIME ? "overtime" : "match");
		if (!ApplyProfile(profile))
		{
			AbortMatch("failed to restore match profile after timeout round");
			return;
		}
		g_timeoutRestoreProfilePending = false;
		LogMatch("restored profile=%s after timeout round", profile);
	}
	if (IsScoringPhase() && !g_roundEndScheduled)
	{
		g_roundEndScheduled = true;
		set_task(0.2, "FinalizeRound", TASK_ROUND_END);
	}
}

public FinalizeRound()
{
	g_roundEndScheduled = false;
	if (!IsScoringPhase() || g_readyRestartActive)
	{
		return;
	}
	DebugMatch("round finalizing (score before this round) phase=%d winner=%d total_score=%d:%d reg_rounds=%d halftime_rounds=%d ot=%d block_round=%d block_score=%d:%d",
		g_phase, g_roundWinner, g_matchScoreA, g_matchScoreB, g_matchRounds, g_halfRounds, g_otNumber, g_otBlockRounds, g_otBlockA, g_otBlockB);

	if (g_phase == PH_KNIFE)
	{
		if (g_roundWinner == TEAM_NONE)
		{
			g_knifeDraws++;
			SwapSides(true);
			new sideName[8];
			GetSideName(g_teamASide, sideName, charsmax(sideName));
			LogMatch("knife draw; restart=%d new starting sides A=%s", g_knifeDraws, sideName);
			client_print(0, print_chat, "[MM] Knife round tied; restarting with sides swapped.");
			set_cvar_string("sv_restartround", "1");
			return;
		}
		g_knifeWinner = g_roundWinner;
		StartSideVote();
		return;
	}

	if (g_roundWinner == TEAM_A) g_matchScoreA++;
	else if (g_roundWinner == TEAM_B) g_matchScoreB++;
	if (g_phase == PH_MATCH || g_phase == PH_OVERTIME)
	{
		g_statsRounds++;
	}
	AdaptBotSkill();
	DebugMatch("round scored winner=%d score_after=%d:%d rounds_played=%d (MR%d / %d rounds)",
		g_roundWinner, g_matchScoreA, g_matchScoreB, (g_phase == PH_MATCH) ? g_matchRounds + 1 : g_matchRounds, g_matchHalfRounds, g_matchHalfRounds * 2);

	if (g_phase == PH_MATCH)
	{
		g_matchRounds++;
		g_halfRounds++;
		SendTeamScores();
		AnnounceScore();
		new half = max(1, g_matchHalfRounds);
		if (g_matchScoreA > half || g_matchScoreB > half)
		{
			EndMatch(g_matchScoreA > g_matchScoreB ? TEAM_A : TEAM_B, "match");
			return;
		}
		if (g_halfRounds == half && g_matchRounds < half * 2)
		{
			StartHalftime();
			return;
		}
		if (g_matchRounds >= half * 2)
		{
			if (g_matchScoreA == g_matchScoreB)
			{
				g_overtimeStartSideA = g_teamASide;
				StartOvertime();
			}
			else
			{
				EndMatch(g_matchScoreA > g_matchScoreB ? TEAM_A : TEAM_B, "match");
			}
			return;
		}
	}
	else if (g_phase == PH_OVERTIME)
	{
		g_otBlockRounds++;
		if (g_roundWinner == TEAM_A) g_otBlockA++;
		else if (g_roundWinner == TEAM_B) g_otBlockB++;
		SendTeamScores();
		AnnounceScore();
		new otWinner = OvertimeWinner(g_otBlockA, g_otBlockB);
		if (otWinner != TEAM_NONE)
		{
			LogMatch("overtime block=%d decided after %d rounds result=%d:%d winner=%d total=%d:%d",
				g_otNumber, g_otBlockRounds, g_otBlockA, g_otBlockB, otWinner, g_matchScoreA, g_matchScoreB);
			EndMatch(otWinner, "overtime");
			return;
		}
		if (g_otBlockRounds == 3)
		{
			new sideName[8];
			GetSideName(g_teamASide == CS_TEAM_CT ? CS_TEAM_T : CS_TEAM_CT, sideName, charsmax(sideName));
			LogMatch("overtime block=%d side switch after three rounds; A starts next half on %s", g_otNumber, sideName);
			DebugMatch("OT halftime block=%d rounds=%d block_score=%d:%d next_teamA_side=%s", g_otNumber, g_otBlockRounds, g_otBlockA, g_otBlockB, sideName);
			if (g_timeoutPendingTeam != TEAM_NONE)
			{
				StartAcceptedTimeout();
			}
			new label[48];
			formatex(label, charsmax(label), "OVERTIME %d HALFTIME", g_otNumber);
			client_print(0, print_chat, "[MM] Overtime %d halftime: teams switch sides at the start of the next round.", g_otNumber);
			ScheduleSideSwitch(label, g_overtimeMoney, true);
			return;
		}
		if (g_otBlockRounds >= 6)
		{
			LogMatch("overtime block=%d ended %d:%d (total %d:%d) -> next overtime", g_otNumber, g_otBlockA, g_otBlockB, g_matchScoreA, g_matchScoreB);
			client_print(0, print_chat, "[MM] Overtime %d ends %d:%d - another overtime follows.", g_otNumber, g_otBlockA, g_otBlockB);
			StartOvertimeBlock();
			return;
		}
	}

	if (g_timeoutPendingTeam != TEAM_NONE)
	{
		StartAcceptedTimeout();
	}
}

public OnDeathMsg()
{
	if (!g_commencePrimed)
	{
		new t, ct;
		CountSidePlayers(t, ct);
		if (t > 0 && ct > 0)
		{
			g_commencePrimed = true;
			LogMatch("game commencing check primed by a death (T=%d CT=%d phase=%d)", t, ct, g_phase);
		}
	}
	if (IsPreMatch() && !g_readyRestartActive && !g_mapChangePending)
	{
		new dead = read_data(2);
		if (dead >= 1 && dead <= MAX_PLAYERS && is_user_connected(dead))
		{
			g_warmupRespawnTries[dead] = 0;
			remove_task(TASK_WARMUP_RESPAWN_BASE + dead);
			set_task(1.0, "WarmupRespawnTick", TASK_WARMUP_RESPAWN_BASE + dead, "", 0, "b");
		}
	}
	if (g_suppressDeathStats || (g_phase != PH_MATCH && g_phase != PH_OVERTIME))
	{
		return;
	}
	new killer = read_data(1), victim = read_data(2);
	if (victim < 1 || victim > MAX_PLAYERS)
	{
		return;
	}
	new ve = g_playerLiveEntry[victim];
	if (ve >= 0)
	{
		g_entryDeaths[ve]++;
	}
	if (killer >= 1 && killer <= MAX_PLAYERS && killer != victim && g_playerLiveEntry[killer] >= 0)
	{
		g_entryKills[g_playerLiveEntry[killer]] += (cs_get_user_team(killer) != cs_get_user_team(victim)) ? 1 : -1;
	}
}

// ---- Player spawn, knife loadout, buy/drop/touch guards ----

public OnPlayerSpawnPost(id)
{
	if (!is_user_alive(id))
	{
		return HAM_IGNORED;
	}
	remove_task(TASK_ALLOWSPEC_BASE + id);
	set_task(0.5, "SendAllowSpecTask", TASK_ALLOWSPEC_BASE + id);
	if (g_awaitingFreeze && !g_readyRestartActive)
	{
		HandleFreezeStart("Ham_Spawn after round end", get_gametime());
	}
	if (is_user_bot(id))
	{
		BotSpawned(id);
	}
	CheckExpiryLoadout(id);
	if (IsLivePhase() && g_playerLiveEntry[id] >= 0 && g_roundSerial > 0 && g_liveRosterDeadRound[g_playerLiveEntry[id]] == g_roundSerial)
	{
		remove_task(TASK_NO_RESPAWN_BASE + id);
		set_task(0.1, "BlockReconnectRespawn", TASK_NO_RESPAWN_BASE + id);
	}
	if (g_readyRestartActive && g_readyFinalRestartPending && !g_readyFinalRestartObserved)
	{
		DebugMatch("Ham_Spawn id=%d team=%d window_open=%d now=%f due_at=%f", id, g_rosterTeam[id], FinalRestartWindowOpen(), get_gametime(), g_readyFinalDueAt);
		if (g_rosterTeam[id] != TEAM_NONE && !is_user_bot(id) && FinalRestartWindowOpen())
		{
			g_readyRestartHudReset[id] = true;
			CheckFinalRestartHudResets();
		}
	}
	if (PlayersHeld())
	{
		FreezeTimeoutPlayer(id);
	}
	if (IsPreMatch())
	{
		cs_set_user_money(id, g_warmupMoney, 1);
	}
	else if (g_phase == PH_KNIFE)
	{
		ScheduleKnifeLoadout(id);
	}
	return HAM_IGNORED;
}

stock ScheduleKnifeLoadout(id)
{
	remove_task(TASK_KNIFE_LOADOUT_BASE + id);
	set_task(0.2, "ApplyKnifeLoadout", TASK_KNIFE_LOADOUT_BASE + id);
}

public ApplyKnifeLoadout(taskid)
{
	new id = taskid - TASK_KNIFE_LOADOUT_BASE;
	if (g_phase != PH_KNIFE || !is_user_alive(id) || g_rosterTeam[id] == TEAM_NONE)
	{
		return;
	}
	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	engclient_cmd(id, "weapon_knife");
	cs_set_user_money(id, 0, 1);
}

public CmdBlockBuy(id)
{
	if (g_phase == PH_KNIFE)
	{
		client_print(id, print_center, "[MM] Knife round: knives only");
		return PLUGIN_HANDLED;
	}
	if (!g_hasBuyTime && IsScoringPhase() && g_roundLive && g_buyUntil > 0.0 && get_gametime() > g_buyUntil)
	{
		client_print(id, print_center, "[MM] Buy time is over");
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public CS_OnBuyAttempt(id, item)
{
	#pragma unused item
	if (g_phase == PH_KNIFE)
	{
		client_print(id, print_center, "[MM] Knife round: knives only");
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

public CmdBlockDrop(id)
{
	return (g_phase == PH_KNIFE || g_timeoutActive || g_timeoutBuyWindowActive) ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public OnTouch(entity, other)
{
	if (g_phase != PH_KNIFE || !is_user_connected(other))
	{
		return FMRES_IGNORED;
	}
	new classname[32];
	pev(entity, pev_classname, classname, charsmax(classname));
	if (equal(classname, "weaponbox"))
	{
		engfunc(EngFunc_RemoveEntity, entity);
		return FMRES_SUPERCEDE;
	}
	if (equal(classname, "armoury_entity"))
	{
		return FMRES_SUPERCEDE;
	}
	return FMRES_IGNORED;
}

// ---- Time expiry without penalty, visual round clock, and CS 1.5 bomb clock ----

stock SaveExpiryLoadout(id)
{
	g_saveCount[id] = 0;
	new weapons[32], num;
	get_user_weapons(id, weapons, num);
	for (new i = 0; i < num && g_saveCount[id] < sizeof g_saveWeapon[]; i++)
	{
		new w = weapons[i];
		if (w <= 0 || w == CSW_KNIFE || w == CSW_C4)
		{
			continue;
		}
		new name[32];
		get_weaponname(w, name, charsmax(name));
		new ent = find_ent_by_owner(-1, name, id);
		new n = g_saveCount[id]++;
		g_saveWeapon[id][n] = w;
		g_saveClip[id][n] = (ent > 0) ? cs_get_weapon_ammo(ent) : -1;
		g_saveBpAmmo[id][n] = cs_get_user_bpammo(id, w);
	}
	new CsArmorType:type;
	g_saveArmor[id] = cs_get_user_armor(id, type);
	g_saveArmorType[id] = _:type;
	g_saveDefuse[id] = cs_get_user_defuse(id) != 0;
	g_saveNvg[id] = cs_get_user_nvg(id) != 0;
	g_saveShield[id] = g_isCs16 && (cs_get_user_shield(id) != 0);
	g_saveRound[id] = g_roundSerial;
}

stock RemoveDroppedBoxes(id)
{
	new box = -1;
	while ((box = find_ent_by_class(box, "weaponbox")) > 0)
	{
		if (pev(box, pev_owner) == id)
		{
			remove_entity(box);
		}
	}
}

stock CheckExpiryLoadout(id)
{
	if (!g_saveRound[id] || g_roundSerial <= g_saveRound[id])
	{
		return;
	}
	new bool:valid = (g_roundSerial == g_saveRound[id] + 1) && (g_phase == PH_MATCH || g_phase == PH_OVERTIME) && !g_switchPending && !g_switchActive;
	g_saveRound[id] = 0;
	if (valid)
	{
		remove_task(TASK_LOADOUT_BASE + id);
		set_task(0.3, "RestoreExpiryLoadout", TASK_LOADOUT_BASE + id);
	}
}

public RestoreExpiryLoadout(taskid)
{
	new id = taskid - TASK_LOADOUT_BASE;
	if (!is_user_alive(id) || (g_phase != PH_MATCH && g_phase != PH_OVERTIME) || g_switchActive)
	{
		return;
	}
	new bool:hadC4 = (user_has_weapon(id, CSW_C4) != 0);
	strip_user_weapons(id);
	give_item(id, "weapon_knife");
	if (hadC4)
	{
		if (!user_has_weapon(id, CSW_C4))
		{
			give_item(id, "weapon_c4");
		}
		cs_set_user_plant(id, 1);
	}
	for (new i = 0; i < g_saveCount[id]; i++)
	{
		new w = g_saveWeapon[id][i], name[32];
		get_weaponname(w, name, charsmax(name));
		give_item(id, name);
		new ent = find_ent_by_owner(-1, name, id);
		if (ent > 0 && g_saveClip[id][i] >= 0)
		{
			cs_set_weapon_ammo(ent, g_saveClip[id][i]);
		}
		cs_set_user_bpammo(id, w, g_saveBpAmmo[id][i]);
	}
	if (g_saveShield[id] && g_isCs16)
	{
		give_item(id, "weapon_shield");
	}
	cs_set_user_armor(id, g_saveArmor[id], CsArmorType:g_saveArmorType[id]);
	if (g_saveDefuse[id] && cs_get_user_team(id) == CS_TEAM_CT)
	{
		cs_set_user_defuse(id, 1);
	}
	if (g_saveNvg[id])
	{
		cs_set_user_nvg(id, 1);
	}
	LogMatch("time-expiry loadout restored name=%s items=%d armor=%d", g_cachedName[id], g_saveCount[id], g_saveArmor[id]);
	g_saveCount[id] = 0;
}

// End the round without killing: temporarily flag losing side dead and connect/kick a helper fake client.
stock bool:EndRoundWithoutKill(CsTeams:loser)
{
	new flagged[MAX_PLAYERS], count;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_alive(id) && cs_get_user_team(id) == loser)
		{
			set_pev(id, pev_deadflag, DEAD_DEAD);
			g_roundEndFlagged[id] = true;
			flagged[count++] = id;
		}
	}
	if (!count)
	{
		return false;
	}
	g_awaitingFreeze = false;
	new bool:before = g_roundEndSeen;
	g_roundEndSeen = false;
	g_roundEndHelper = true;
	new helper = engfunc(EngFunc_CreateFakeClient, "MM-RoundEnd");
	if (helper > 0)
	{
		new reject[128];
		dllfunc(DLLFunc_ClientConnect, helper, "MM-RoundEnd", "127.0.0.1", reject);
		dllfunc(DLLFunc_ClientPutInServer, helper);
		server_cmd("kick #%d", get_user_userid(helper));
		server_exec();
	}
	g_roundEndHelper = false;
	for (new i = 0; i < count; i++)
	{
		g_roundEndFlagged[flagged[i]] = false;
		if (is_user_connected(flagged[i]))
		{
			set_pev(flagged[i], pev_deadflag, DEAD_NO);
		}
	}
	new bool:ended = g_roundEndSeen;
	if (!ended)
	{
		g_roundEndSeen = before;
	}
	LogMatch("round end without kill: helper=%d flagged=%d ended=%d", helper, count, ended);
	return ended;
}

public CmdEndTest(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new arg[4];
	read_argv(1, arg, charsmax(arg));
	new CsTeams:loser = (arg[0] == 'c' || arg[0] == 'C') ? CS_TEAM_CT : CS_TEAM_T;
	new bool:ok = EndRoundWithoutKill(loser);
	new alive;
	for (new p = 1; p <= get_maxplayers(); p++)
	{
		if (is_user_alive(p) && cs_get_user_team(p) == loser) alive++;
	}
	console_print(id, "[MM] endround loser=%s ended=%d losers_still_alive=%d", loser == CS_TEAM_T ? "T" : "CT", ok, alive);
	return PLUGIN_HANDLED;
}

// ---- Visual round clock and expiry ----

stock VisualRoundSeconds()
{
	return g_profileVisualRoundSeconds > 1 ? g_profileVisualRoundSeconds : 1;
}

stock EnforceProfileRoundTime()
{
	new Float:current = get_cvar_float("mp_roundtime");
	if (floatabs(current - g_profileRoundTime) > 0.01)
	{
		LogMatch("WARNING: mp_roundtime changed externally to %f; restored profile value %f", current, g_profileRoundTime);
		set_cvar_float("mp_roundtime", g_profileRoundTime);
	}
}

stock VisualRoundRemaining()
{
	if (!g_roundLive || g_roundLiveAt <= 0.0)
	{
		return VisualRoundSeconds();
	}
	new remaining = g_roundTimeAtLive - floatround(get_gametime() - g_roundLiveAt);
	return remaining < 0 ? 0 : remaining;
}

stock ArmRoundExpiry()
{
	remove_task(TASK_ROUND_EXPIRY);
	if (g_roundExtSeconds > 0 && g_roundTimeAtLive > 0)
	{
		set_task(float(VisualRoundRemaining()), "VisualRoundExpired", TASK_ROUND_EXPIRY);
	}
}

public VisualRoundExpired(taskid)
{
	if (!IsScoringPhase() || g_bombPlanted || !g_roundLive || g_roundExtSeconds <= 0 || g_timeoutActive || g_timeoutBuyWindowActive)
	{
		return;
	}
	new CsTeams:loser = g_bombMap ? CS_TEAM_T : CS_TEAM_CT;
	LogMatch("visual round time expired; ending round, losing side=%s", loser == CS_TEAM_T ? "T" : "CT");
	if (EndRoundWithoutKill(loser))
	{
		return;
	}
	// Fallback (helper client could not be created): quiet kill, equipment given back at the next spawn.
	LogMatch("WARNING: round end without kill failed; falling back to the quiet kill");
	client_print(0, print_chat, "[MM] Round time is over: %s win. Saved equipment is kept.", loser == CS_TEAM_T ? "Counter-Terrorists" : "Terrorists");
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_alive(id) && cs_get_user_team(id) == loser)
		{
			if (g_phase != PH_KNIFE)
			{
				SaveExpiryLoadout(id);
			}
			QuietRemoveFromRound(id);
			RemoveDroppedBoxes(id);
		}
	}
}

public SyncRoundTimeAll(taskid)
{
	if (g_bombPlanted || g_readyRestartActive || !AnyHumanConnected())
	{
		return;
	}
	if (g_timeoutActive || g_timeoutBuyWindowActive)
	{
		SendRoundTime(g_timeoutSavedRoundSeconds);
		return;
	}
	if (!IsScoringPhase())
	{
		return;
	}
	if (g_roundLive)
	{
		SendRoundTime(VisualRoundRemaining());
	}
	else if (InFreezeTime())
	{
		new freezeLeft = floatround(g_roundFreezeTime - (get_gametime() - g_roundStartedAt), floatround_ceil);
		SendRoundTime(freezeLeft < 0 ? 0 : freezeLeft);
	}
}

// ---- Bomb events, C4 icon, and HideWeapon timer masking ----

public OnBombPlanted()
{
	StartBombClock(0);
}

public OnBombPlantedAudio()
{
	StartBombClock(0);
}

public bomb_planted(planter)
{
	StartBombClock(planter);
}

stock StartBombClock(planter)
{
	RefreshUserMessageIds();
	if (!IsScoringPhase() || g_bombPlanted)
	{
		return;
	}
	g_bombFrozenRoundSeconds = VisualRoundRemaining();
	g_bombPlanted = true;
	g_roundLive = true;
	remove_task(TASK_ROUND_EXPIRY);
	if (g_bombIcon)
	{
		SendBombStatusIcon(true);
	}
	if (BombClockActive())
	{
		RefreshRoundTimeVisibility();
		SendRoundTime(g_bombFrozenRoundSeconds);
	}
	remove_task(TASK_BOMB_ROUNDTIME);
	if (BombClockActive() || g_bombIcon)
	{
		set_task(1.0, "SyncBombRoundTime", TASK_BOMB_ROUNDTIME, "", 0, "b");
	}
	LogMatch("bomb planted by player=%d; icon=%d clock_held=%d at %d visual seconds; real extension=%d s",
		planter, g_bombIcon, BombClockActive(), g_bombFrozenRoundSeconds, g_roundExtSeconds);
}

public OnHideWeapon(msgid, dest, target)
{
	if (target < 1 || target > get_maxplayers())
	{
		return PLUGIN_CONTINUE;
	}
	new flags = get_msg_arg_int(1);
	g_hideWeaponFlags[target] = flags & ~HIDE_ROUND_TIME_FLAGS;
	if (BombClockHeld())
	{
		set_msg_arg_int(1, ARG_BYTE, g_hideWeaponFlags[target] | HIDE_ROUND_TIME_FLAGS);
	}
	return PLUGIN_CONTINUE;
}

public OnRoundTime(msgid, dest, target)
{
	if (BombClockHeld())
	{
		set_msg_arg_int(1, ARG_SHORT, g_bombFrozenRoundSeconds);
	}
	else if ((g_timeoutActive || g_timeoutBuyWindowActive) && g_timeoutSavedRoundSeconds > 0)
	{
		set_msg_arg_int(1, ARG_SHORT, g_timeoutSavedRoundSeconds);
	}
	else if (g_roundExtSeconds > 0 && g_roundLive && IsScoringPhase())
	{
		set_msg_arg_int(1, ARG_SHORT, VisualRoundRemaining());
	}
	return PLUGIN_CONTINUE;
}

public OnStatusIcon(msgid, dest, target)
{
	if (!g_bombPlanted || !g_bombIcon)
	{
		return PLUGIN_CONTINUE;
	}
	new icon[32];
	get_msg_arg_string(2, icon, charsmax(icon));
	if (equal(icon, "c4"))
	{
		if (get_msg_args() < 5)
		{
			return PLUGIN_HANDLED;
		}
		set_msg_arg_int(1, ARG_BYTE, 2);
		set_msg_arg_int(3, ARG_BYTE, 255);
		set_msg_arg_int(4, ARG_BYTE, 0);
		set_msg_arg_int(5, ARG_BYTE, 0);
	}
	return PLUGIN_CONTINUE;
}

public OnBombDefused()
{
	StopBombClock("defused");
}

public OnBombDefusedAudio()
{
	StopBombClock("defused");
}

public bomb_defused(defuser)
{
	StopBombClock("defused");
}

public OnBombExploded()
{
	StopBombClock("exploded");
}

public OnBombExplodedAudio()
{
	StopBombClock("exploded");
}

public bomb_explode(plant)
{
	StopBombClock("exploded");
}

stock StopBombClock(const reason[])
{
	if (g_bombPlanted)
	{
		LogMatch("bomb %s; HUD round timer restored on next round", reason);
	}
	ClearBombState();
}

stock SendBombHideWeapon(id)
{
	if (!g_msgHideWeapon || !is_user_connected(id))
	{
		return;
	}
	message_begin(MSG_ONE, g_msgHideWeapon, _, id);
	write_byte(g_hideWeaponFlags[id] | HIDE_ROUND_TIME_FLAGS);
	message_end();
}

stock SendBombStatusIcon(bool:show)
{
	RefreshUserMessageIds();
	if (!g_msgStatusIcon)
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		SendBombStatusIconToPlayer(id, show);
	}
}

stock SendBombStatusIconToPlayer(id, bool:show)
{
	RefreshUserMessageIds();
	if (!g_msgStatusIcon || !is_user_connected(id) || is_user_hltv(id))
	{
		return;
	}
	message_begin(MSG_ONE, g_msgStatusIcon, _, id);
	write_byte(show ? 2 : 0);
	write_string("c4");
	if (show)
	{
		write_byte(255);
		write_byte(0);
		write_byte(0);
	}
	message_end();
}

public RefreshBombHideForPlayer(taskid)
{
	new id = taskid - TASK_BOMB_HUD_BASE;
	if (g_bombPlanted && is_user_connected(id) && !is_user_hltv(id))
	{
		if (g_bombIcon)
		{
			SendBombStatusIconToPlayer(id, true);
		}
		if (BombClockActive())
		{
			SendRoundTime(g_bombFrozenRoundSeconds);
		}
	}
}

public SyncBombRoundTime(taskid)
{
	if (!g_bombPlanted)
	{
		remove_task(TASK_BOMB_ROUNDTIME);
		return;
	}
	if (g_bombIcon)
	{
		SendBombStatusIcon(true);
	}
	if (BombClockActive())
	{
		SendRoundTime(g_bombFrozenRoundSeconds);
	}
}

stock RefreshRoundTimeVisibility()
{
	RefreshUserMessageIds();
	new bool:hideClock = BombClockHeld();
	if (!g_msgHideWeapon)
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		if (hideClock)
		{
			SendBombHideWeapon(id);
		}
		else
		{
			message_begin(MSG_ONE, g_msgHideWeapon, _, id);
			write_byte(g_hideWeaponFlags[id]);
			message_end();
		}
	}
}

stock SendRoundTime(seconds)
{
	RefreshUserMessageIds();
	if (!g_msgRoundTime)
	{
		return;
	}
	message_begin(MSG_ALL, g_msgRoundTime);
	write_short(seconds);
	message_end();
}

stock ClearBombState()
{
	new bool:wasBombPlanted = g_bombPlanted;
	g_bombPlanted = false;
	remove_task(TASK_BOMB_ROUNDTIME);
	if (wasBombPlanted)
	{
		if (g_bombIcon)
		{
			SendBombStatusIcon(false);
		}
		RefreshRoundTimeVisibility();
	}
}

// ---- Tactical timeout freeze/hold, buy window, and countdown ----

public CmdBlockTimeoutCombat(id)
{
	return PlayersHeld() ? PLUGIN_HANDLED : PLUGIN_CONTINUE;
}

public OnPlayerPreThinkPost(id)
{
	if (is_user_alive(id) && PlayersHeld())
	{
		FreezeTimeoutPlayer(id);
		// SDK10 has no FM_CmdStart: clear fire buttons here before weapon PostThink reads them.
		set_pev(id, pev_button, pev(id, pev_button) & ~(IN_ATTACK | IN_ATTACK2));
	}
	else if (g_phase == PH_KNIFE && is_user_alive(id) && user_has_weapon(id, CSW_C4))
	{
		// CS 1.5 strip_user_weapons leaves the C4 with its carrier: keep the knife in his hands.
		new clip, ammo;
		if (get_user_weapon(id, clip, ammo) == CSW_C4)
		{
			engclient_cmd(id, "weapon_knife");
		}
	}
	return HAM_IGNORED;
}

public OnTimeoutCmdStart(id, usercmd, seed)
{
	if (!is_user_alive(id) || !PlayersHeld())
	{
		return FMRES_IGNORED;
	}
	set_uc(usercmd, UC_Buttons, get_uc(usercmd, UC_Buttons) & ~(IN_ATTACK | IN_ATTACK2));
	return FMRES_IGNORED;
}

// Hold a player like the native CS freeze time does: maxspeed 1 (re-applied every frame).
stock FreezeTimeoutPlayer(id)
{
	new Float:speed;
	pev(id, pev_maxspeed, speed);
	if (speed != 1.0)
	{
		set_pev(id, pev_maxspeed, 1.0);
	}
}

stock Float:WeaponMaxSpeed(weapon)
{
	switch (weapon)
	{
		case CSW_P90: return 245.0;
		case CSW_M3, CSW_M4A1: return 230.0;
		case CSW_XM1014, CSW_AUG, CSW_FAMAS, CSW_GALIL: return 240.0;
		case CSW_SG552: return 235.0;
		case CSW_AK47: return 221.0;
		case CSW_M249: return 220.0;
		case CSW_AWP, CSW_G3SG1, CSW_SG550: return 210.0;
		case CSW_SCOUT: return 260.0;
	}
	return 250.0;
}

stock UnfreezeTimeoutPlayers()
{
	// In the native freeze time the game holds the players itself (maxspeed 1): leave them as they are.
	if (InFreezeTime())
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_alive(id) && !is_user_hltv(id))
		{
			if (pev(id, pev_flags) & FL_FROZEN)
			{
				set_pev(id, pev_flags, pev(id, pev_flags) & ~FL_FROZEN);
			}
			new Float:speed;
			pev(id, pev_maxspeed, speed);
			if (speed <= 1.0)
			{
				new clip, ammo;
				set_pev(id, pev_maxspeed, WeaponMaxSpeed(get_user_weapon(id, clip, ammo)));
			}
		}
	}
}

public RestorePlayerSpeeds(taskid)
{
	if (g_timeoutActive || g_timeoutBuyWindowActive || InFreezeTime())
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_alive(id) || is_user_hltv(id))
		{
			continue;
		}
		new Float:speed;
		pev(id, pev_maxspeed, speed);
		if (speed <= 1.0)
		{
			new clip, ammo;
			new Float:fixed = WeaponMaxSpeed(get_user_weapon(id, clip, ammo));
			set_pev(id, pev_maxspeed, fixed);
			DebugMatch("restored maxspeed id=%d old=%f new=%f", id, speed, fixed);
		}
	}
}

// The game plays a "go go go" radio at its own freeze end; during a timeout that comes too early.
public OnSendAudio(msgid, dest, target)
{
	new audio[32];
	get_msg_arg_string(2, audio, charsmax(audio));
	HandleBotRadio(get_msg_arg_int(1), audio);
	if (!g_timeoutActive && !g_timeoutBuyWindowActive)
	{
		return PLUGIN_CONTINUE;
	}
	if (contain(audio, "MRAD_GO") != -1 || contain(audio, "MRAD_LETSGO") != -1 || contain(audio, "MRAD_LOCKNLOAD") != -1 || contain(audio, "MRAD_MOVEOUT") != -1)
	{
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

stock ClearTimeoutBuyWindow()
{
	UnfreezeTimeoutPlayers();
	ClearHudChannel(HUD_CH_TIMEOUT, -1.0, 0.42);
	remove_task(TASK_TIMEOUT_FREEZE_FALLBACK);
	g_timeoutBuyWindowActive = false;
	g_timeoutBuySeconds = 0;
	remove_task(TASK_TIMEOUT);
	g_timeoutRoundTimePaused = false;
	g_timeoutSavedRoundSeconds = 0;
	g_timeoutCallerTeam = TEAM_NONE;
	RefreshRoundTimeVisibility();
}

stock SetBuyTimeFromNow(seconds)
{
	if (!g_hasBuyTime)
	{
		// Older CS builds without mp_buytime use a fixed 60 s buy window; CmdBlockBuy enforces g_buyUntil.
		g_buyUntil = get_gametime() + float(seconds) + 1.0;
		DebugMatch("buy window %d s from now (software)", seconds);
		return;
	}
	new Float:reference = g_roundStartedAt;
	if (reference <= 0.0)
	{
		reference = get_gametime();
	}
	new Float:buy = (get_gametime() - reference + float(seconds) + 1.0) / 60.0;
	set_cvar_float("mp_buytime", buy);
	DebugMatch("buytime set to %f min (%d s from now, reference=%f)", buy, seconds, reference);
}

stock FreezeSecondsLeft()
{
	new Float:left = g_roundFreezeTime - (get_gametime() - g_roundStartedAt);
	return left > 0.0 ? floatround(left, floatround_ceil) : 0;
}

stock StartAcceptedTimeout(bool:immediate = false)
{
	if (g_timeoutPendingTeam == TEAM_NONE)
	{
		return;
	}
	g_timeoutCallerTeam = g_timeoutPendingTeam;
	g_timeoutPendingTeam = TEAM_NONE;
	g_timeoutArmed = false;
	g_timeoutBeforePhase = g_phase;
	new callerSide[8];
	GetSideName(SideForIdentity(g_timeoutCallerTeam), callerSide, charsmax(callerSide));
	DebugMatch("timeout start team=%d immediate=%d phase=%d round_live=%d round_started_at=%f freeze_ended_at=%f",
		g_timeoutCallerTeam, immediate, g_phase, g_roundLive, g_roundStartedAt, g_freezeEndedAt);
	if (!immediate)
	{
		if (!ApplyProfile("timeout"))
		{
			g_timeoutCallerTeam = TEAM_NONE;
			AbortMatch("timeout profile verification failed");
			return;
		}
		g_timeoutArmed = true;
		g_timeoutSeconds = g_timeoutDuration;
		if (g_switchPending)
		{
			ApplySwitchFreezeTime();
		}
		remove_task(TASK_TIMEOUT_FREEZE_FALLBACK);
		set_task(CS_ROUND_RESTART_DELAY - 0.2, "TimeoutFreezeFallback", TASK_TIMEOUT_FREEZE_FALLBACK);
		client_print(0, print_chat, "[MM] %s called a TACTICAL TIMEOUT: it begins with the next round's freeze (%d seconds), then %d seconds of buy time.",
			callerSide, g_timeoutDuration, NORMAL_BUY_SECONDS);
		LogMatch("timeout armed for next round by side=%s seconds=%d", callerSide, g_timeoutDuration);
		return;
	}
	ActivateTimeout();
	client_print(0, print_chat, "[MM] %s called a TACTICAL TIMEOUT: %d seconds now, then %d seconds of buy time before LIVE.",
		callerSide, g_timeoutDuration, NORMAL_BUY_SECONDS);
}

stock ActivateTimeout()
{
	g_timeoutArmed = false;
	g_timeoutSeconds = g_timeoutDuration;
	g_timeoutRoundTimePaused = g_roundLive;
	g_timeoutSavedRoundSeconds = g_roundLive ? VisualRoundRemaining() : VisualRoundSeconds();
	RefreshRoundTimeVisibility();
	g_timeoutActive = true;
	g_timeoutBuyWindowActive = false;
	g_timeoutRestoreProfilePending = false;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_alive(id) && !is_user_hltv(id))
		{
			set_pev(id, pev_velocity, Float:{0.0, 0.0, 0.0});
			FreezeTimeoutPlayer(id);
		}
	}
	if (!SetPhase(PH_TIMEOUT, "timeout"))
	{
		g_timeoutActive = false;
		g_timeoutCallerTeam = TEAM_NONE;
		RefreshRoundTimeVisibility();
		AbortMatch("timeout profile verification failed");
		return;
	}
	SendRoundTime(g_timeoutSavedRoundSeconds);
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	remove_task(TASK_TIMEOUT_FREEZE_FALLBACK);
	g_roundLive = false;
	new callerSide[8];
	GetSideName(SideForIdentity(g_timeoutCallerTeam), callerSide, charsmax(callerSide));
	LogMatch("timeout ACTIVE side=%s seconds=%d; %d-second buy window follows", callerSide, g_timeoutDuration, NORMAL_BUY_SECONDS);
	DebugMatch("timeout profile active freeze=%f buytime=%f roundtime=%f ext=%d",
		get_cvar_float("mp_freezetime"), g_hasBuyTime ? get_cvar_float("mp_buytime") : g_buyUntil, get_cvar_float("mp_roundtime"), g_roundExtSeconds);
	StartTimeoutTimer();
}

public TimeoutCountdown(taskid)
{
	if (g_timeoutActive)
	{
		SendRoundTime(g_timeoutSavedRoundSeconds);
		g_timeoutSeconds--;
		if (g_timeoutSeconds <= 0)
		{
			EndAcceptedTimeout();
		}
		else
		{
			ShowTimeoutHud();
		}
		return;
	}
	if (g_timeoutBuyWindowActive)
	{
		SendRoundTime(g_timeoutSavedRoundSeconds);
		g_timeoutBuySeconds--;
		if (g_timeoutBuySeconds > 0)
		{
			ShowTimeoutBuyHud();
		}
		if (g_timeoutBuySeconds <= 0)
		{
			new roundSecondsToResume = g_timeoutRoundTimePaused ? g_timeoutSavedRoundSeconds : VisualRoundSeconds();
			g_timeoutBuyWindowActive = false;
			g_timeoutBuySeconds = 0;
			SendRoundTime(roundSecondsToResume);
			RefreshRoundTimeVisibility();
			g_timeoutRoundTimePaused = false;
			g_timeoutSavedRoundSeconds = 0;
			g_timeoutCallerTeam = TEAM_NONE;
			g_roundLive = true;
			g_roundLiveAt = get_gametime();
			g_roundTimeAtLive = roundSecondsToResume;
			ArmRoundExpiry();
			remove_task(TASK_TIMEOUT);
			remove_task(TASK_SPEED_RESTORE);
			set_task(0.5, "RestorePlayerSpeeds", TASK_SPEED_RESTORE);
			ClearHudChannel(HUD_CH_TIMEOUT, -1.0, 0.42);
			UnfreezeTimeoutPlayers();
			PlayRoundGoSound();
			client_print(0, print_chat, "[MM] LIVE");
			LogMatch("timeout buy window ended; round is LIVE");
		}
		return;
	}
	remove_task(TASK_TIMEOUT);
}

public TimeoutFreezeFallback(taskid)
{
	if (g_timeoutArmed || (g_timeoutActive && !task_exists(TASK_TIMEOUT)))
	{
		DebugMatch("timeout timer started by round-restart fallback (no freeze-start event)");
		if (g_awaitingFreeze || g_roundStartedAt <= 0.0)
		{
			HandleFreezeStart("timeout fallback", get_gametime());
		}
		else
		{
			StartTimeoutTimer();
		}
	}
}

stock StartTimeoutTimer()
{
	g_timeoutSeconds = g_timeoutDuration;
	// Buying allowed during the whole timeout + the 20-second window + 20 s after LIVE.
	SetBuyTimeFromNow(g_timeoutDuration + NORMAL_BUY_SECONDS * 2);
	remove_task(TASK_TIMEOUT);
	ShowTimeoutHud();
	SendRoundTime(g_timeoutSavedRoundSeconds);
	set_task(1.0, "TimeoutCountdown", TASK_TIMEOUT, "", 0, "b");
}

stock EndAcceptedTimeout()
{
	g_timeoutActive = false;
	g_timeoutBuyWindowActive = true;
	g_timeoutBuySeconds = NORMAL_BUY_SECONDS;
	new profile[24];
	copy(profile, charsmax(profile), g_timeoutBeforePhase == PH_OVERTIME ? "overtime" : "match");
	new oldName[20], newName[20];
	GetPhaseName(g_phase, oldName, charsmax(oldName));
	GetPhaseName(g_timeoutBeforePhase, newName, charsmax(newName));
	g_phase = g_timeoutBeforePhase;
	g_timeoutRestoreProfilePending = true;
	SetBuyTimeFromNow(NORMAL_BUY_SECONDS * 2);
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	SendRoundTime(g_timeoutSavedRoundSeconds);
	client_print(0, print_chat, "[MM] Timeout ended. %d seconds of buy time, then LIVE.", NORMAL_BUY_SECONDS);
	ShowTimeoutBuyHud();
	LogMatch("timeout ended; phase restored %s -> %s; %d-second buy window; %s profile restored after round", oldName, newName, NORMAL_BUY_SECONDS, profile);
	DebugMatch("timeout ended phase=%d freeze_ended_at=%f buytime=%f roundtime=%f",
		g_phase, g_freezeEndedAt, g_hasBuyTime ? get_cvar_float("mp_buytime") : g_buyUntil, get_cvar_float("mp_roundtime"));
}

stock ShowTimeoutHud()
{
	HudInvalidate(HUD_CH_TIMEOUT);
	new text[96];
	formatex(text, charsmax(text), "TACTICAL TIMEOUT CALLED BY %s^n%d SECONDS",
		SideForIdentity(g_timeoutCallerTeam) == CS_TEAM_CT ? "CT" : "TERRORISTS", g_timeoutSeconds);
	set_hudmessage(255, 255, 255, -1.0, 0.42, 0, 0.0, 1.0, 0.0, 0.0, HUD_CH_TIMEOUT);
	SendHumanHud(0, text);
}

stock ShowTimeoutBuyHud()
{
	HudInvalidate(HUD_CH_TIMEOUT);
	new text[96];
	formatex(text, charsmax(text), "BUY TIME^n%d SECONDS", g_timeoutBuySeconds);
	set_hudmessage(255, 255, 255, -1.0, 0.42, 0, 0.0, 1.0, 0.0, 0.0, HUD_CH_TIMEOUT);
	SendHumanHud(0, text);
}
