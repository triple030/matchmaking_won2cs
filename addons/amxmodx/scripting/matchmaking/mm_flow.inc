#if defined _mm_flow_included
	#endinput
#endif
#define _mm_flow_included

// Update player model when switching sides so a swapped player does not keep the old team's skin.
stock SetUserSide(id, CsTeams:side)
{
	new CsInternalModel:model;
	cs_get_user_team(id, model);
	new bool:ct = (model == CS_CT_URBAN || model == CS_CT_GSG9 || model == CS_CT_GIGN || model == CS_CT_SAS);
	new bool:t = (model == CS_T_TERROR || model == CS_T_LEET || model == CS_T_ARCTIC || model == CS_T_GUERILLA);
	new CsInternalModel:want = CS_DONTCHANGE;
	if (side == CS_TEAM_CT && !ct)
	{
		new CsInternalModel:models[] = { CS_CT_URBAN, CS_CT_GSG9, CS_CT_GIGN, CS_CT_SAS };
		want = models[random(sizeof models)];
	}
	else if (side == CS_TEAM_T && !t)
	{
		new CsInternalModel:models[] = { CS_T_TERROR, CS_T_LEET, CS_T_ARCTIC, CS_T_GUERILLA };
		want = models[random(sizeof models)];
	}
	cs_set_user_team(id, side, want);
}

stock SwapSides(bool:preserveMoney = true)
{
	if (preserveMoney)
	{
		for (new id = 1; id <= get_maxplayers(); id++)
		{
			if (is_user_connected(id) && g_rosterTeam[id] != TEAM_NONE && !is_user_hltv(id))
			{
				g_savedMoney[id] = cs_get_user_money(id);
				g_restoreMoneyPending[id] = true;
			}
		}
	}
	g_teamASide = (g_teamASide == CS_TEAM_CT) ? CS_TEAM_T : CS_TEAM_CT;
	g_internalTeamChange = true;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && g_rosterTeam[id] != TEAM_NONE)
		{
			SetUserSide(id, SideForIdentity(g_rosterTeam[id]));
		}
	}
	g_internalTeamChange = false;
	SendTeamScores();
	if (preserveMoney)
	{
		remove_task(TASK_RESTORE_MONEY);
		set_task(2.0, "RestoreSwitchedMoney", TASK_RESTORE_MONEY);
	}
	remove_task(TASK_RESTORE_SCORE);
	set_task(1.5, "RestoreSwitchedScoreboard", TASK_RESTORE_SCORE);
}

public RestoreSwitchedMoney(taskid)
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (g_restoreMoneyPending[id] && is_user_connected(id) && g_rosterTeam[id] != TEAM_NONE)
		{
			cs_set_user_money(id, g_savedMoney[id], 1);
			g_restoreMoneyPending[id] = false;
		}
	}
}

public RestoreSwitchedScoreboard(taskid)
{
	SendTeamScores();
}

// ---- Match state resets, match flow transitions, restart-free side switch, and ready check ----

stock CancelAllVotes(bool:includePreMatch = true, bool:includeBotVote = false)
{
	g_timeoutVoteActive = false;
	g_cancelVoteActive = false;
	g_kickVoteActive = false;
	g_timeoutVoteTeam = TEAM_NONE;
	CancelKnifeVote();
	remove_task(TASK_TIMEOUT_VOTE);
	remove_task(TASK_CANCEL_VOTE);
	remove_task(TASK_KICK_VOTE);
	arrayset(g_timeoutVote, 0, sizeof g_timeoutVote);
	arrayset(g_cancelVote, 0, sizeof g_cancelVote);
	arrayset(g_kickVote, 0, sizeof g_kickVote);
	if (includePreMatch)
	{
		g_modeVoteActive = false;
		g_mrVoteActive = false;
		g_mapVoteActive = false;
		g_sideVoteActive = false;
		remove_task(TASK_MODE_VOTE);
		remove_task(TASK_MR_VOTE);
		remove_task(TASK_MAP_VOTE);
		remove_task(TASK_SIDE_VOTE);
		arrayset(g_modeVote, 0, sizeof g_modeVote);
		arrayset(g_mrVote, 0, sizeof g_mrVote);
		arrayset(g_mapVote, 0, sizeof g_mapVote);
		arrayset(g_sideVote, 0, sizeof g_sideVote);
	}
	if (includeBotVote)
	{
		g_botVoteActive = false;
		remove_task(TASK_BOT_VOTE);
		arrayset(g_botVote, 0, sizeof g_botVote);
	}
}

stock ClearTimeoutAndRoundState()
{
	ClearBombState();
	ClearTimeoutBuyWindow();
	ClearReadyRestartSequence();
	g_roundLive = false;
	remove_task(TASK_ROUND_LIVE);
	remove_task(TASK_ROUND_EXPIRY);
	g_timeoutActive = false;
	g_timeoutRestoreProfilePending = false;
	g_timeoutPendingTeam = TEAM_NONE;
	g_timeoutArmed = false;
	remove_task(TASK_TIMEOUT);
}

stock ResetMatchCounters(bool:resetSides = false)
{
	g_matchScoreA = 0;
	g_matchScoreB = 0;
	g_matchRounds = 0;
	g_halfRounds = 0;
	g_otNumber = 0;
	g_otBlockRounds = 0;
	g_otBlockA = 0;
	g_otBlockB = 0;
	g_timeoutUsedA = 0;
	g_timeoutUsedB = 0;
	g_statsRounds = 0;
	if (resetSides)
	{
		g_knifeDraws = 0;
		g_knifeWinner = TEAM_NONE;
		g_roundWinner = TEAM_NONE;
		g_roundEndScheduled = false;
		g_teamASide = CS_TEAM_CT;
		g_overtimeStartSideA = CS_TEAM_CT;
	}
}

stock bool:ReturnToWarmupCommon(bool:restartRound)
{
	ClearLiveRoster();
	ResetMatchCounters();
	ResetReady();
	if (!SetPhase(PH_WARMUP, "warmup"))
	{
		LogMatch("ERROR: warmup profile failed after match end");
		return false;
	}
	SendTeamScores();
	if (restartRound)
	{
		set_cvar_string("sv_restartround", "1");
	}
	client_print(0, print_chat, "[MM] Back to warmup (mode %dv%d). Join CT/T and type rdy for the next match.", g_mode, g_mode);
	return true;
}

public CheckEmptyServer(taskid)
{
	if (AnyHumanConnected())
	{
		return;
	}
	KickAllBots();
	if (g_botTestCvar && file_exists(BOTMODE_FILE))
	{
		SetBotMode(false);
	}
	if (file_exists(MR_FILE))
	{
		delete_file(MR_FILE);
		set_cvar_num("mm_maxrounds", g_configMaxRounds);
		LogMatch("empty server: match length reset to MR%d (%d rounds)", HalfRoundsForMax(g_configMaxRounds), g_configMaxRounds);
	}
	ClearTimeoutAndRoundState();
	ApplyPendingMode();
	CancelAllVotes(true, true);
	g_resultShowing = false;
	g_matchOverAt = 0.0;
	g_resumingMap = false;
	ResetMatchCounters(true);
	remove_task(TASK_MATCH_END);
	remove_task(TASK_RESULT_SNAPSHOT);
	remove_task(TASK_ROUND_END);
	remove_task(TASK_VOTE_CHECK);
	ResetReady();
	for (new id = 1; id <= MAX_PLAYERS; id++)
	{
		g_rosterTeam[id] = TEAM_NONE;
		g_rosterAuth[id][0] = 0;
		g_rosterRestorePending[id] = false;
	}
	ClearLiveRoster();
	delete_file(ROSTER_FILE);
	if (!SetPhase(PH_WARMUP, "warmup"))
	{
		LogMatch("ERROR: failed to restore warmup after 30-second empty-server period");
	}
	set_cvar_string("sv_restartround", "1");
	SendTeamScores();
	LogMatch("empty server for 30 seconds; match state and roster reset to warmup");
}

stock CancelMatchToWarmup(yes, required)
{
	ClearLiveRoster();
	ResetBotSkill();
	EndAllBotEco();
	g_damageReportPending = false;
	LogMatch("match cancelled by vote yes=%d required=%d score=%d:%d; returning to warmup", yes, required, g_matchScoreA, g_matchScoreB);
	StopParticipantDemos();
	ClearTimeoutAndRoundState();
	ApplyPendingMode();
	CancelAllVotes(true, false);
	g_resumingMap = false;
	remove_task(TASK_ROUND_END);
	delete_file(ROSTER_FILE);
	ResetMatchCounters();
	g_knifeWinner = TEAM_NONE;
	g_roundWinner = TEAM_NONE;
	ResetReady();
	if (!SetPhase(PH_WARMUP, "warmup"))
	{
		LogMatch("ERROR: failed to load warmup profile after cancel vote");
		return;
	}
	SetAllParticipantMoney(g_warmupMoney);
	SendTeamScores();
	client_print(0, print_chat, "[MM] Match cancelled by vote. Back to warmup; map voting is optional. Join CT/T as needed and type rdy when ready.");
	set_cvar_string("sv_restartround", "1");
}

stock AbortMatch(const reason[])
{
	ClearLiveRoster();
	ResetBotSkill();
	EndAllBotEco();
	g_damageReportPending = false;
	LogMatch("match aborted reason=%s score=%d:%d", reason, g_matchScoreA, g_matchScoreB);
	StopParticipantDemos();
	ClearTimeoutAndRoundState();
	g_phase = PH_WARMUP;
	CancelAllVotes(true, false);
	remove_task(TASK_ROUND_END);
	ResetReady();
	if (!ApplyProfile("warmup"))
	{
		LogMatch("FATAL: warmup profile also failed after match abort");
	}
	client_print(0, print_chat, "[MM] Match aborted (%s). Check team assignments and readiness.", reason);
}

// ---- Match start, knife round, halftime, and overtime ----

stock StartMatch(bool:afterKnife = false, bool:allowSolo = false)
{
	if (!afterKnife && !AllReady(allowSolo))
	{
		AbortMatch("participant roster no longer exact/ready after knife");
		return;
	}
	if (!afterKnife || g_liveRosterCount == 0)
	{
		SnapshotLiveRoster();
	}
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		g_liveRosterMoney[e] = -1;
	}
	arrayset(g_liveRestoreMoney, -1, sizeof g_liveRestoreMoney);
	ResetReady();
	ResetBotSkill();
	ResetMatchCounters();
	g_matchHalfRounds = HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
	g_overtimeStartSideA = g_teamASide;
	g_currentStartMoney = g_matchMoney;
	if (!SetPhase(PH_MATCH, "match"))
	{
		AbortMatch("match profile verification failed");
		return;
	}
	SetAllParticipantMoney(g_matchMoney);
	SendTeamScores();
	StartParticipantDemos();
	new sideName[8];
	GetSideName(g_teamASide, sideName, charsmax(sideName));
	LogMatch("match started mode=%d mr=MR%d teams=%d per side starting A=%s money=%d", g_mode, g_matchHalfRounds, g_mode, sideName, g_matchMoney);
	client_print(0, print_chat, "[MM] Type 'cancel' to abort the match | 'timeout' for a tactical pause | 'votekick' to remove teammates.");
	BeginReadyRestartSequence(PH_MATCH);
}

stock StartHalftime()
{
	client_print(0, print_chat, "[MM] Halftime: score %d:%d. Teams switch sides at the start of the next round.", g_matchScoreA, g_matchScoreB);
	LogMatch("halftime score=%d:%d; restart-free side switch scheduled", g_matchScoreA, g_matchScoreB);
	g_halfRounds = 0;
	SendTeamScores();
	if (g_timeoutPendingTeam != TEAM_NONE)
	{
		StartAcceptedTimeout();
	}
	ScheduleSideSwitch("HALFTIME", g_matchMoney, true);
}

stock StartOvertime()
{
	g_otNumber = 0;
	client_print(0, print_chat, "[MM] Match ends %d:%d. MR3 overtime begins with $%d.", g_matchScoreA, g_matchScoreB, g_overtimeMoney);
	LogMatch("match tied score=%d:%d; overtime begins", g_matchScoreA, g_matchScoreB);
	StartOvertimeBlock();
}

stock StartOvertimeBlock()
{
	g_otNumber++;
	new bool:needSwap = (g_teamASide != g_overtimeStartSideA);
	g_otBlockRounds = 0;
	g_otBlockA = 0;
	g_otBlockB = 0;
	g_currentStartMoney = g_overtimeMoney;
	if (!SetPhase(PH_OVERTIME, "overtime"))
	{
		AbortMatch("overtime profile verification failed");
		return;
	}
	SendTeamScores();
	new sideName[8];
	GetSideName(needSwap ? (g_teamASide == CS_TEAM_CT ? CS_TEAM_T : CS_TEAM_CT) : g_teamASide, sideName, charsmax(sideName));
	client_print(0, print_chat, "[MM] OT %d: six rounds; Team A starts on %s; starting money $%d.", g_otNumber, sideName, g_overtimeMoney);
	LogMatch("overtime block=%d start sides A=%s total=%d:%d money=%d", g_otNumber, sideName, g_matchScoreA, g_matchScoreB, g_overtimeMoney);
	DebugMatch("OT block begin number=%d teamA_side=%s total=%d:%d money=%d team_size=%d", g_otNumber, sideName, g_matchScoreA, g_matchScoreB, g_overtimeMoney, g_mode);
	if (g_timeoutPendingTeam != TEAM_NONE)
	{
		StartAcceptedTimeout();
	}
	new label[48];
	formatex(label, charsmax(label), "OVERTIME %d", g_otNumber);
	ScheduleSideSwitch(label, g_overtimeMoney, needSwap);
}

stock StartKnifeRound()
{
	SnapshotLiveRoster();
	g_knifeWinner = TEAM_NONE;
	g_knifeDraws = 0;
	delete_file(ROSTER_FILE);
	if (!SetPhase(PH_KNIFE, "knife"))
	{
		AbortMatch("knife profile verification failed");
		return;
	}
	RemoveMapWeapons();
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_alive(id) && g_rosterTeam[id] != TEAM_NONE)
		{
			ScheduleKnifeLoadout(id);
		}
	}
	client_print(0, print_chat, "[MM] Knife round: knives only; the winning team chooses the starting side.");
	LogMatch("knife round started mode=%d draw_count=%d", g_mode, g_knifeDraws);
	BeginReadyRestartSequence(PH_KNIFE);
}

// ---- Side switch WITHOUT sv_restartround (keeps scores/frags): halftime, OT start, OT halftime ----

stock ScheduleSideSwitch(const label[], money, bool:swapSides)
{
	g_switchPending = true;
	g_switchActive = false;
	g_switchSwap = swapSides;
	g_switchMoney = money;
	copy(g_switchLabel, charsmax(g_switchLabel), label);
	ApplySwitchFreezeTime();
	if (swapSides)
	{
		ShowSwitchAnnounceHud(label);
	}
	LogMatch("side switch scheduled label=%s swap=%d money=%d", label, swapSides, money);
}

stock ShowSwitchAnnounceHud(const label[])
{
	HudInvalidate(HUD_CH_CENTER);
	ShowTeamScoreHud(0, label, "^n^nTEAMS SWITCH SIDES NEXT ROUND", 4.5, 0.3, 0.6, false);
}

stock ApplySwitchFreezeTime()
{
	new Float:freeze = float(SIDE_SWITCH_SECONDS + 1 + (g_timeoutArmed ? g_timeoutDuration + NORMAL_BUY_SECONDS : MatchFreezeSeconds()));
	SetFreezeTime(freeze);
	DebugMatch("side switch freeze time set to %f (timeout_armed=%d)", get_cvar_float("mp_freezetime"), g_timeoutArmed);
}

stock BeginSideSwitch()
{
	g_switchPending = false;
	g_switchActive = true;
	g_switchSeconds = SIDE_SWITCH_SECONDS;
	remove_task(TASK_SIDE_SWITCH);
	set_task(1.0, "SideSwitchTick", TASK_SIDE_SWITCH, "", 0, "b");
}

stock ShowHalfStartHud()
{
	new title[48];
	if (equal(g_switchLabel, "HALFTIME"))
	{
		copy(title, charsmax(title), "SECOND HALF");
	}
	else if (contain(g_switchLabel, "HALFTIME") != -1)
	{
		formatex(title, charsmax(title), "OVERTIME %d - SECOND HALF", g_otNumber);
	}
	else
	{
		formatex(title, charsmax(title), "OVERTIME %d - FIRST HALF", g_otNumber);
	}
	HudInvalidate(HUD_CH_CENTER);
	ShowTeamScoreHud(0, title, "", 5.0, 0.3, 0.8, false);
}

public SideSwitchTick(taskid)
{
	if (!g_switchActive)
	{
		remove_task(TASK_SIDE_SWITCH);
		return;
	}
	g_switchSeconds--;
	if (g_switchSeconds > 0)
	{
		return;
	}
	remove_task(TASK_SIDE_SWITCH);
	DoSideSwitch();
}

stock DoSideSwitch()
{
	if (g_switchSwap)
	{
		g_teamASide = (g_teamASide == CS_TEAM_CT) ? CS_TEAM_T : CS_TEAM_CT;
	}
	g_internalTeamChange = true;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		new CsTeams:side = SideForIdentity(g_rosterTeam[id]);
		if (g_switchSwap && cs_get_user_team(id) != side)
		{
			SetUserSide(id, side);
		}
		if (is_user_alive(id))
		{
			new bool:hadC4 = (!g_switchSwap && side == CS_TEAM_T && user_has_weapon(id, CSW_C4) != 0);
			strip_user_weapons(id);
			dllfunc(DLLFunc_Spawn, id);
			if (hadC4 && !user_has_weapon(id, CSW_C4))
			{
				give_item(id, "weapon_c4");
				cs_set_user_plant(id, 1);
			}
		}
	}
	g_internalTeamChange = false;
	set_task(0.2, "FinishSideSwitch", TASK_SIDE_SWITCH);
}

public FinishSideSwitch(taskid)
{
	new tCount, tPlayers[MAX_PLAYERS];
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (LiveEntryFree(e) && g_liveRosterMoney[e] >= 0)
		{
			g_liveRosterMoney[e] = g_switchMoney;
		}
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		if (g_liveRestoreMoney[id] >= 0)
		{
			g_liveRestoreMoney[id] = g_switchMoney;
		}
		if (g_ecoActive[id])
		{
			g_ecoSavedMoney[id] = 0;
		}
		cs_set_user_money(id, g_switchMoney, 1);
		if (!is_user_alive(id))
		{
			continue;
		}
		new bool:hadC4 = (cs_get_user_team(id) == CS_TEAM_T && user_has_weapon(id, CSW_C4) != 0);
		strip_user_weapons(id);
		give_item(id, "weapon_knife");
		if (cs_get_user_team(id) == CS_TEAM_CT)
		{
			give_item(id, "weapon_usp");
			cs_set_user_bpammo(id, CSW_USP, 24);
		}
		else
		{
			give_item(id, "weapon_glock18");
			cs_set_user_bpammo(id, CSW_GLOCK18, 40);
			tPlayers[tCount++] = id;
			if (hadC4)
			{
				if (!user_has_weapon(id, CSW_C4))
				{
					give_item(id, "weapon_c4");
				}
				cs_set_user_plant(id, 1);
			}
		}
		cs_set_user_armor(id, 0, CS_ARMOR_NONE);
		cs_set_user_defuse(id, 0);
	}
	if (g_bombMap && tCount > 0)
	{
		for (new p = 1; p <= get_maxplayers(); p++)
		{
			if (is_user_alive(p) && cs_get_user_team(p) == CS_TEAM_CT && user_has_weapon(p, CSW_C4))
			{
				engclient_cmd(p, "drop", "weapon_c4");
				DebugMatch("side switch: CT id=%d dropped the C4", p);
			}
		}
		new ent = -1, removed;
		while ((ent = find_ent_by_class(ent, "weaponbox")) > 0)
		{
			remove_entity(ent);
			removed++;
		}
		ent = -1;
		while ((ent = find_ent_by_class(ent, "weapon_c4")) > 0)
		{
			new owner = pev(ent, pev_owner);
			if (owner < 1 || owner > get_maxplayers())
			{
				remove_entity(ent);
				ent = -1;
				removed++;
			}
		}
		new bool:tHasC4;
		for (new i = 0; i < tCount; i++)
		{
			if (user_has_weapon(tPlayers[i], CSW_C4))
			{
				tHasC4 = true;
				cs_set_user_plant(tPlayers[i], 1);
			}
		}
		if (!tHasC4)
		{
			new carrier = tPlayers[random(tCount)];
			give_item(carrier, "weapon_c4");
			cs_set_user_plant(carrier, 1);
			DebugMatch("side switch: C4 given to id=%d (removed %d dropped items)", carrier, removed);
		}
		new msgIcon = get_user_msgid("StatusIcon");
		for (new i = 0; i < tCount; i++)
		{
			if (user_has_weapon(tPlayers[i], CSW_C4))
			{
				if (msgIcon > 0)
				{
					message_begin(MSG_ONE, msgIcon, _, tPlayers[i]);
					write_byte(1);
					write_string("c4");
					write_byte(0);
					write_byte(160);
					write_byte(0);
					message_end();
				}
				set_pev(tPlayers[i], pev_body, 1);
				DebugMatch("side switch: C4 icon sent to carrier id=%d", tPlayers[i]);
			}
		}
	}
	SetBuyTimeFromNow(FreezeSecondsLeft() + NORMAL_BUY_SECONDS);
	g_switchBuyFix = true;
	g_switchActive = false;
	ClearHudChannel(HUD_CH_CENTER, -1.0, 0.30);
	SendTeamScores();
	new sideName[8];
	GetSideName(g_teamASide, sideName, charsmax(sideName));
	client_print(0, print_chat, "[MM] %s: Team A now plays %s. Money $%d, equipment reset; scores and frags are kept.", g_switchLabel, sideName, g_switchMoney);
	LogMatch("side switch done label=%s teamA_side=%s money=%d score=%d:%d", g_switchLabel, sideName, g_switchMoney, g_matchScoreA, g_matchScoreB);
	ShowHalfStartHud();
	AnnounceRoundStartInfo();
	UpdateScoreHudAll();
	SetFreezeTime(float(MatchFreezeSeconds()));
	if (g_damageReportPending)
	{
		ShowDamageSummary();
	}
	if (g_timeoutArmed)
	{
		ActivateTimeout();
	}
	else
	{
		UnfreezeTimeoutPlayers();
	}
}

// ---- Ready restart confirmation sequence (3x sv_restartround 1, or 1x for knife) ----

stock BeginReadyRestartSequence(phase)
{
	remove_task(TASK_READY_RESTART);
	remove_task(TASK_READY_LIVE);
	remove_task(TASK_READY_RESTART_DELAY);
	g_readyRestartActive = true;
	SendScoreAttribAll();
	g_readyRestartStage = 0;
	g_restartHudQuietUntil = 0.0;
	g_readyRestartPhase = phase;
	g_readyRestartRoundStarts = 0;
	g_readyFinalRestartPending = false;
	g_readyFinalRestartObserved = false;
	g_readyRestartCountdownSeen = false;
	g_readyRestartLastCvarValue = -1;
	g_readyFinalConsumedAt = 0.0;
	g_readyFinalDueAt = 0.0;
	g_awaitingFreeze = false;
	remove_task(TASK_FREEZE_FALLBACK);
	remove_task(TASK_READY_OBSERVE);
	remove_task(TASK_READY_FALLBACK);
	arrayset(g_readyRestartHudReset, false, sizeof g_readyRestartHudReset);
	ShowWarmupHud();
	LogMatch("ready countdown started phase=%d; round restarts scheduled at 2, 6 and 10 seconds; HUD updates follow each accepted restart; LIVE waits for the final round-start/participant respawns", phase);
	DebugMatch("ready sequence begin phase=%d mode=%dv%d expected_participants=%d restart_cvar=%f",
		phase, g_mode, g_mode, g_mode == 1 ? 1 : g_mode * 2, get_cvar_float("sv_restartround"));
	set_task(2.0, "ReadyRestartStep", TASK_READY_RESTART_DELAY);
	set_task(20.0, "AnnounceReadyLive", TASK_READY_LIVE);
}

public ReadyRestartStep(taskid)
{
	if (!g_readyRestartActive || g_phase != g_readyRestartPhase)
	{
		return;
	}
	if (g_readyRestartPhase == PH_KNIFE && !AllReady())
	{
		AbortMatch("ready countdown roster changed");
		return;
	}
	g_readyRestartStage = (g_readyRestartPhase == PH_KNIFE) ? 3 : g_readyRestartStage + 1;
	DebugMatch("restart stage begin stage=%d phase=%d sv_restartround=%f", g_readyRestartStage, g_phase, get_cvar_float("sv_restartround"));
	if (!cvar_exists("sv_restartround"))
	{
		LogMatch("ERROR: sv_restartround missing; refusing LIVE start");
		AbortMatch("restart cvar missing");
		return;
	}
	if (g_readyRestartStage <= 2)
	{
		server_cmd("sv_restartround 1");
		server_exec();
		if (!CheckCvar("sv_restartround", 1.0))
		{
			AbortMatch("round restart cvar was not accepted");
			return;
		}
		g_restartHudQuietUntil = get_gametime() + 1.05;
		ShowWarmupHud();
		DebugMatch("restart stage accepted stage=%d sv_restartround=%f", g_readyRestartStage, get_cvar_float("sv_restartround"));
		LogMatch("ready restart command issued stage=%d delay=1 phase=%d", g_readyRestartStage, g_phase);
		set_task(4.0, "ReadyRestartStep", TASK_READY_RESTART);
		return;
	}
	DebugMatch("requesting final restart with pending=%d current_cvar=%f", g_readyFinalRestartPending, get_cvar_float("sv_restartround"));
	server_cmd("sv_restartround 1");
	server_exec();
	if (!CheckCvar("sv_restartround", 1.0))
	{
		AbortMatch("final restart cvar was not accepted");
		return;
	}
	g_restartHudQuietUntil = get_gametime() + 1.05;
	g_readyFinalRestartPending = true;
	g_readyRestartCountdownSeen = false;
	g_readyFinalConsumedAt = 0.0;
	g_readyFinalDueAt = 0.0;
	arrayset(g_readyRestartHudReset, false, sizeof g_readyRestartHudReset);
	g_readyRestartLastCvarValue = 1;
	remove_task(TASK_READY_OBSERVE);
	set_task(0.1, "ObserveFinalRestartCvar", TASK_READY_OBSERVE, "", 0, "b");
	ShowWarmupHud();
	DebugMatch("final restart accepted pending=%d sv_restartround=%f; awaiting engine confirmation", g_readyFinalRestartPending, get_cvar_float("sv_restartround"));
	LogMatch("ready restart command issued stage=3 delay=1 phase=%d; LIVE follows only after the game consumed the cvar and the 1-second restart actually happened", g_phase);
}

public AnnounceReadyLive(taskid)
{
	if (!g_readyRestartActive || g_phase != g_readyRestartPhase)
	{
		return;
	}
	if (!g_readyFinalRestartPending || !g_readyFinalRestartObserved)
	{
		LogMatch("ERROR: third round restart was not observed before LIVE deadline; match start blocked");
		AbortMatch("final restart was not observed");
		return;
	}
	DebugMatch("announcing GAME LIVE phase=%d stage=%d sv_restartround=%f round_start_events=%d",
		g_phase, g_readyRestartStage, get_cvar_float("sv_restartround"), g_readyRestartRoundStarts);
	remove_task(TASK_READY_OBSERVE);
	remove_task(TASK_READY_FALLBACK);
	g_readyFinalConsumedAt = 0.0;
	g_readyFinalDueAt = 0.0;
	g_readyRestartActive = false;
	g_readyRestartStage = 0;
	g_readyRestartPhase = PH_KNIFE;
	g_readyFinalRestartPending = false;
	g_readyFinalRestartObserved = false;
	g_readyRestartCountdownSeen = false;
	arrayset(g_readyRestartHudReset, false, sizeof g_readyRestartHudReset);
	ShowMatchLiveHud();
	client_print(0, print_chat, "[MM] ** LIVE ** LIVE ** LIVE **");
	LogMatch("ready countdown complete; phase=%d is LIVE", g_phase);
}

stock ClearReadyRestartSequence()
{
	g_readyRestartActive = false;
	g_readyRestartStage = 0;
	g_readyFinalRestartPending = false;
	g_readyFinalRestartObserved = false;
	g_readyRestartCountdownSeen = false;
	g_readyFinalConsumedAt = 0.0;
	g_readyFinalDueAt = 0.0;
	remove_task(TASK_READY_OBSERVE);
	remove_task(TASK_READY_FALLBACK);
	arrayset(g_readyRestartHudReset, false, sizeof g_readyRestartHudReset);
	remove_task(TASK_READY_RESTART);
	remove_task(TASK_READY_LIVE);
	remove_task(TASK_READY_RESTART_DELAY);
	ClearWarmupHudMessages();
}

stock MarkFinalReadyRestartObserved(const source[])
{
	if (!g_readyRestartActive || !g_readyFinalRestartPending || g_readyFinalRestartObserved)
	{
		return;
	}
	if (!FinalRestartWindowOpen())
	{
		DebugMatch("ignored early final-restart confirmation source=%s now=%f due_at=%f", source, get_gametime(), g_readyFinalDueAt);
		return;
	}
	g_readyFinalRestartObserved = true;
	HandleFreezeStart("final ready restart", g_readyFinalDueAt > 0.0 ? g_readyFinalDueAt : get_gametime());
	remove_task(TASK_READY_FALLBACK);
	remove_task(TASK_READY_LIVE);
	remove_task(TASK_READY_OBSERVE);
	set_task(1.5, "AnnounceReadyLive", TASK_READY_LIVE);
	LogMatch("final ready restart observed via %s; LIVE queued after 1.5-second settle", source);
	DebugMatch("final restart confirmed source=%s phase=%d sv_restartround=%f live_delay=1.5", source, g_phase, get_cvar_float("sv_restartround"));
}

stock CheckFinalRestartHudResets()
{
	if (!g_readyRestartActive || !g_readyFinalRestartPending || g_readyFinalRestartObserved)
	{
		return;
	}
	new participants, resetPlayers;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		participants++;
		if (g_readyRestartHudReset[id])
		{
			resetPlayers++;
		}
	}
	DebugMatch("ResetHUD participant count=%d expected=%d reset=%d", participants, (g_mode == 1) ? 1 : g_mode * 2, resetPlayers);
	if (ReadyRestartSpawnCountComplete(g_mode, participants, resetPlayers))
	{
		MarkFinalReadyRestartObserved("ResetHUD respawn for every match participant");
	}
	else
	{
		DebugMatch("final ResetHUD count participants=%d/%d reset=%d", participants, (g_mode == 1) ? 1 : g_mode * 2, resetPlayers);
	}
}

public ObserveFinalRestartCvar(taskid)
{
	if (!g_readyRestartActive || g_phase != g_readyRestartPhase || !g_readyFinalRestartPending || g_readyFinalRestartObserved)
	{
		remove_task(TASK_READY_OBSERVE);
		return;
	}
	new Float:remaining = get_cvar_float("sv_restartround");
	new value = floatround(remaining);
	if (value != g_readyRestartLastCvarValue)
	{
		DebugMatch("sv_restartround changed old=%d new=%d seen_positive=%d stage=%d", g_readyRestartLastCvarValue, value, g_readyRestartCountdownSeen, g_readyRestartStage);
		g_readyRestartLastCvarValue = value;
	}
	if (remaining > 0.0)
	{
		g_readyRestartCountdownSeen = true;
		return;
	}
	if (!FinalRestartCountdownComplete(g_readyRestartCountdownSeen, remaining))
	{
		return;
	}
	remove_task(TASK_READY_OBSERVE);
	MarkFinalRestartConsumed("sv_restartround poll");
}

stock MarkFinalRestartConsumed(const source[])
{
	if (!g_readyRestartActive || !g_readyFinalRestartPending || g_readyFinalRestartObserved || g_readyFinalConsumedAt > 0.0)
	{
		return;
	}
	g_readyFinalConsumedAt = get_gametime();
	g_readyFinalDueAt = g_readyFinalConsumedAt + READY_FINAL_RESTART_DELAY;
	arrayset(g_readyRestartHudReset, false, sizeof g_readyRestartHudReset);
	remove_task(TASK_READY_FALLBACK);
	set_task(READY_FINAL_RESTART_DELAY + READY_EVENT_TOLERANCE, "FinalRestartDelayElapsed", TASK_READY_FALLBACK);
	LogMatch("final restart consumed by game via %s; restart due in %.1f seconds", source, READY_FINAL_RESTART_DELAY);
	DebugMatch("final restart consumed source=%s at=%f due_at=%f", source, g_readyFinalConsumedAt, g_readyFinalDueAt);
}

public FinalRestartDelayElapsed(taskid)
{
	DebugMatch("final restart delay elapsed now=%f due_at=%f", get_gametime(), g_readyFinalDueAt);
	MarkFinalReadyRestartObserved("restart delay elapsed after cvar consumption");
}

public OnRestartRoundLog()
{
	new arg[64];
	read_logargv(1, arg, charsmax(arg));
	HandleRestartRoundLog(arg);
}

stock HandleRestartRoundLog(const arg[])
{
	DebugMatch("log event %s stage=%d final_pending=%d consumed_at=%f", arg, g_readyRestartStage, g_readyFinalRestartPending, g_readyFinalConsumedAt);
	if (!g_hasStartMoney)
	{
		new pos = contain(arg, "Restart_Round_(");
		if (pos != -1)
		{
			new n = max(1, str_to_num(arg[pos + 15]));
			g_legacyRestartDue = get_gametime() + float(n);
		}
	}
	if (g_readyRestartActive && g_readyFinalRestartPending && !g_readyFinalRestartObserved && contain(arg, "Restart_Round_(1") != -1)
	{
		remove_task(TASK_READY_OBSERVE);
		MarkFinalRestartConsumed("Restart_Round log event");
	}
}

// ---- Ready check and Game Commencing priming ----

stock CmdReady(id)
{
	if (g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] The server is changing maps; ready up after the map loads.");
		return;
	}
	if (g_phase == PH_MAPVOTE && g_mapVoteActive)
	{
		client_print(id, print_chat, "[MM] The map vote is still open. Type rdy after it finishes.");
		return;
	}
	if (g_phase != PH_WARMUP && g_phase != PH_READY)
	{
		client_print(id, print_chat, "[MM] Ready is only available during warmup/ready check.");
		return;
	}
	SyncMatchTeamFromCurrentSide(id, true);
	if (g_rosterTeam[id] == TEAM_NONE)
	{
		client_print(id, print_chat, "[MM] Join CT or T first; your in-game team determines your match team.");
		return;
	}
	g_ready[id] = true;
	if (g_mode == 1)
	{
		client_print(0, print_chat, "[MM] %s is ready for 1v1.", g_cachedName[id]);
	}
	else
	{
		client_print(0, print_chat, "[MM] %s is ready (%d players required on each team).", g_cachedName[id], g_mode);
	}
	if (g_phase == PH_WARMUP)
	{
		SetPhase(PH_READY, "warmup");
	}
	if (!g_readyTimerActive)
	{
		g_readyTimerActive = true;
		set_task(float(g_readyDuration), "ReadyCheckTimeout", TASK_READY_TIMEOUT);
	}
	CheckReadyCount(true);
}

public ReadyCheckTimeout(taskid)
{
	if (g_phase == PH_READY && !AllReady())
	{
		ResetReady();
		SetPhase(PH_WARMUP, "warmup");
		client_print(0, print_chat, "[MM] Ready check expired; readiness was reset.");
		LogMatch("ready check timed out");
	}
	else
	{
		g_readyTimerActive = false;
	}
}

stock CheckReadyCount(bool:allowSolo = false)
{
	if (!IsPreMatch() || g_mapVoteActive || g_knifeVoteActive || g_modeVoteActive || g_mrVoteActive || g_botVoteActive)
	{
		return;
	}
	new countA, countB, readyA, readyB, extras;
	GetRosterCounts(countA, countB, readyA, readyB, extras);
	if (allowSolo && g_mode == 1 && countA + countB == 1 && readyA + readyB == 1 && extras == 0 && !BotTestActive())
	{
		g_resumingMap = false;
		delete_file(ROSTER_FILE);
		client_print(0, print_chat, "[MM] Starting a solo 1v1 with one connected player; knife round and side vote are skipped.");
		StartMatch(false, true);
		return;
	}
	if (countA != g_mode || countB != g_mode || extras > 0 || readyA != g_mode || readyB != g_mode)
	{
		return;
	}
	if (g_resumingMap)
	{
		g_resumingMap = false;
		delete_file(ROSTER_FILE);
	}
	PrimeGameCommencing();
	StartKnifeVote();
}

public CheckCommenceAfterLeave()
{
	new t, ct;
	CountSidePlayers(t, ct);
	if (g_commencePrimed && (t == 0 || ct == 0))
	{
		g_commencePrimed = false;
		LogMatch("game commencing check re-armed (T=%d CT=%d phase=%d)", t, ct, g_phase);
	}
}

public OnGameCommencing()
{
	g_commencePrimed = true;
	if (IsLivePhase())
	{
		LogMatch("WARNING: Game Commencing (complete reset by the game) during live phase=%d score=%d:%d", g_phase, g_matchScoreA, g_matchScoreB);
	}
	else
	{
		LogMatch("Game Commencing seen phase=%d (warmup, harmless)", g_phase);
	}
}

stock PrimeGameCommencing()
{
	if (g_commencePrimed)
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && is_user_alive(id) && !is_user_hltv(id))
		{
			new CsTeams:side = cs_get_user_team(id);
			if (side == CS_TEAM_T || side == CS_TEAM_CT)
			{
				LogMatch("priming game commencing check with a quiet warmup death userid=%d", get_user_userid(id));
				QuietRemoveFromRound(id);
				g_commencePrimed = true;
				g_warmupRespawnTries[id] = 0;
				remove_task(TASK_WARMUP_RESPAWN_BASE + id);
				set_task(4.0, "WarmupLateJoinSpawn", TASK_WARMUP_RESPAWN_BASE + id, "", 0, "b");
				return;
			}
		}
	}
	LogMatch("WARNING: could not prime game commencing check (no living T/CT player)");
}

// ---- Damage tracking, FACEIT-style report, and demo recording ----

public OnDamage(victim)
{
	if (!IsScoringPhase() || !is_user_connected(victim))
	{
		return;
	}
	new attacker = get_user_attacker(victim);
	new damage = read_data(2);
	if (attacker < 1 || attacker > MAX_PLAYERS || damage <= 0)
	{
		DebugMatch("damage ignored victim=%d attacker=%d dmg=%d armor=%d", victim, attacker, damage, read_data(1));
	}
	if (attacker < 1 || attacker > MAX_PLAYERS || attacker == victim || damage <= 0 || !is_user_connected(attacker))
	{
		return;
	}
	if ((g_phase == PH_MATCH || g_phase == PH_OVERTIME) && g_playerLiveEntry[attacker] >= 0 && cs_get_user_team(attacker) != cs_get_user_team(victim))
	{
		new counted = damage;
		if (g_damage[attacker][victim] + counted > 100)
		{
			counted = 100 - g_damage[attacker][victim];
		}
		if (counted > 0)
		{
			g_entryDamage[g_playerLiveEntry[attacker]] += counted;
		}
	}
	g_damage[attacker][victim] += damage;
	g_hits[attacker][victim]++;
	DebugMatch("damage attacker=%d victim=%d dmg=%d total=%d hits=%d", attacker, victim, damage, g_damage[attacker][victim], g_hits[attacker][victim]);
	get_user_name(attacker, g_cachedName[attacker], charsmax(g_cachedName[]));
	get_user_name(victim, g_cachedName[victim], charsmax(g_cachedName[]));
}

stock SnapshotDamageReport()
{
	for (new id = 1; id <= MAX_PLAYERS; id++)
	{
		if (id <= get_maxplayers() && is_user_connected(id) && !is_user_hltv(id))
		{
			g_hpAtEnd[id] = (is_user_alive(id) || g_roundEndFlagged[id]) ? get_user_health(id) : 0;
			g_sideAtEnd[id] = cs_get_user_team(id);
			get_user_name(id, g_cachedName[id], charsmax(g_cachedName[]));
		}
		else
		{
			g_hpAtEnd[id] = 0;
			g_sideAtEnd[id] = CS_TEAM_UNASSIGNED;
		}
	}
	g_damageReportPending = true;
}

stock ShowDamageSummary()
{
	g_damageReportPending = false;
	if (!get_cvar_num("mm_damage_report"))
	{
		ResetRoundDamage();
		return;
	}
	new line[160];
	for (new viewer = 1; viewer <= get_maxplayers(); viewer++)
	{
		if (!is_user_connected(viewer) || is_user_bot(viewer) || is_user_hltv(viewer))
		{
			continue;
		}
		new CsTeams:viewerSide = g_sideAtEnd[viewer];
		if (viewerSide != CS_TEAM_T && viewerSide != CS_TEAM_CT)
		{
			continue;
		}
		new lines;
		for (new enemy = 1; enemy <= get_maxplayers(); enemy++)
		{
			new CsTeams:enemySide = g_sideAtEnd[enemy];
			if (enemy == viewer || (enemySide != CS_TEAM_T && enemySide != CS_TEAM_CT) || enemySide == viewerSide)
			{
				continue;
			}
			formatex(line, charsmax(line), "To: [%d / %d hits] From: [%d / %d hits] - %s (%d hp)",
				g_damage[viewer][enemy], g_hits[viewer][enemy], g_damage[enemy][viewer], g_hits[enemy][viewer], g_cachedName[enemy], g_hpAtEnd[enemy]);
			client_print(viewer, print_chat, "[MM] %s", line);
			lines++;
		}
		DebugMatch("damage report viewer=%d side=%d lines=%d", viewer, _:viewerSide, lines);
	}
	ResetRoundDamage();
}

stock StartParticipantDemos()
{
	new map[MAX_MAP_NAME], timestamp[24], playerName[MAX_PLAYER_NAME], demoName[96];
	get_mapname(map, charsmax(map));
	get_time("%Y%m%d-%H%M%S", timestamp, charsmax(timestamp));
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		get_user_name(id, playerName, charsmax(playerName));
		for (new i = 0; playerName[i]; i++)
		{
			if (!isalnum(playerName[i]) && playerName[i] != '_' && playerName[i] != '-')
			{
				playerName[i] = '_';
			}
		}
		formatex(demoName, charsmax(demoName), "mm_%s_%s_%s", map, playerName, timestamp);
		if (g_demoRecording[id])
		{
			client_cmd(id, "stop");
		}
		client_cmd(id, "record ^"%s^"", demoName);
		g_demoRecording[id] = true;
		copy(g_demoName[id], charsmax(g_demoName[]), demoName);
		client_print(id, print_chat, "[MM] Automatic demo recording started: %s.dem", demoName);
		LogMatch("demo recording started userid=%d file=%s.dem", get_user_userid(id), demoName);
	}
}

stock StopParticipantDemos()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (g_demoRecording[id] && is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id))
		{
			client_cmd(id, "stop");
			client_print(id, print_chat, "[MM] Automatic demo recording stopped: %s.dem", g_demoName[id]);
			LogMatch("demo recording stopped userid=%d file=%s.dem", get_user_userid(id), g_demoName[id]);
		}
		g_demoRecording[id] = false;
		g_demoName[id][0] = 0;
	}
}

// ---- Match end, optional K/D/ADR result screen, and return to warmup ----

stock FormatTeamResult(team, out[], len)
{
	new CsTeams:side = SideForIdentity(team);
	new teamName[8], sideName[8];
	GetTeamName(team, teamName, charsmax(teamName));
	GetSideName(side, sideName, charsmax(sideName));
	new pos = formatex(out, len, "TEAM %s (%s)   %d^n", teamName, sideName, team == TEAM_A ? g_matchScoreA : g_matchScoreB);
	pos += formatex(out[pos], len - pos, "PLAYER  -  K / D  -  K/D  -  ADR^n");
	new order[MAX_LIVE_ROSTER], count;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (g_liveRosterTeam[e] == team)
		{
			order[count++] = e;
		}
	}
	for (new i = 0; i < count; i++)
	{
		for (new j = i + 1; j < count; j++)
		{
			if (g_entryDamage[order[j]] > g_entryDamage[order[i]])
			{
				new t = order[i];
				order[i] = order[j];
				order[j] = t;
			}
		}
	}
	new rounds = g_statsRounds > 0 ? g_statsRounds : 1;
	for (new i = 0; i < count && pos < len - 1; i++)
	{
		new e = order[i];
		new Float:kd = g_entryDeaths[e] > 0 ? float(g_entryKills[e]) / float(g_entryDeaths[e]) : float(g_entryKills[e]);
		new Float:adr = float(g_entryDamage[e]) / float(rounds);
		pos += formatex(out[pos], len - pos, "%s  -  %d / %d  -  %.2f  -  %.1f^n", g_liveRosterName[e], g_entryKills[e], g_entryDeaths[e], kd, adr);
	}
}

stock ShowMatchResult(winner)
{
	g_resultWinner = winner;
	g_resultShowing = true;
	g_resultShownAt = get_gametime();
	ShowMatchResultHud(0);
	ShowResultCountdown();
	remove_task(TASK_RESULT_SNAPSHOT);
	set_task(2.0, "MatchResultSnapshot", TASK_RESULT_SNAPSHOT);
	ShowMatchResultChat();
}

stock ShowResultCountdown()
{
	new left = max(0, MATCH_RESULT_SECONDS - floatround(get_gametime() - g_resultShownAt, floatround_floor));
	HudInvalidate(HUD_CH_CENTER);
	new text[48];
	formatex(text, charsmax(text), "BACK TO WARMUP IN %d SECONDS", left);
	set_hudmessage(255, 200, 0, -1.0, 0.04, 0, 0.0, float(left), 0.0, 0.0, HUD_CH_CENTER);
	SendHumanHud(0, text, true);
}

public ResendMatchResultTask(taskid)
{
	if (g_phase == PH_POSTMATCH && g_resultShowing)
	{
		ShowMatchResultHud(taskid - TASK_RESULT_RESEND_BASE);
	}
}

public MatchResultSnapshot(taskid)
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id))
		{
			client_cmd(id, "snapshot");
		}
	}
	LogMatch("match result snapshot requested on all clients");
}

stock ShowMatchResultHud(target)
{
	HudInvalidate(HUD_CH_MAIN);
	HudInvalidate(HUD_CH_READY);
	HudInvalidate(HUD_CH_NOTREADY);
	new winner = g_resultWinner;
	new header[160], teamA[448], teamB[448], winnerName[8];
	GetTeamName(winner, winnerName, charsmax(winnerName));
	formatex(header, charsmax(header), "MATCH RESULT^nTeam A  %d : %d  Team B^nTEAM %s WINS  (%d rounds)", g_matchScoreA, g_matchScoreB, winnerName, g_statsRounds);
	FormatTeamResult(TEAM_A, teamA, charsmax(teamA));
	FormatTeamResult(TEAM_B, teamB, charsmax(teamB));
	new rA = SideForIdentity(TEAM_A) == CS_TEAM_CT ? 120 : 255, gA = SideForIdentity(TEAM_A) == CS_TEAM_CT ? 170 : 90, bA = SideForIdentity(TEAM_A) == CS_TEAM_CT ? 255 : 90;
	new rB = SideForIdentity(TEAM_B) == CS_TEAM_CT ? 120 : 255, gB = SideForIdentity(TEAM_B) == CS_TEAM_CT ? 170 : 90, bB = SideForIdentity(TEAM_B) == CS_TEAM_CT ? 255 : 90;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_bot(id) || (target && id != target))
		{
			continue;
		}
		new Float:resultLeft = float(MATCH_RESULT_SECONDS) - (get_gametime() - g_resultShownAt) + 0.5;
		if (resultLeft < 1.0) resultLeft = 1.0;
		set_hudmessage(255, 255, 255, -1.0, 0.12, 0, 0.0, resultLeft, 0.0, 0.0, HUD_CH_MAIN);
		show_hudmessage(id, "%s", header);
		set_hudmessage(rA, gA, bA, -1.0, 0.30, 0, 0.0, resultLeft, 0.0, 0.0, HUD_CH_READY);
		show_hudmessage(id, "%s", teamA);
		set_hudmessage(rB, gB, bB, -1.0, 0.55, 0, 0.0, resultLeft, 0.0, 0.0, HUD_CH_NOTREADY);
		show_hudmessage(id, "%s", teamB);
	}
}

stock ShowMatchResultChat()
{
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new rounds = g_statsRounds > 0 ? g_statsRounds : 1;
		new Float:kd = g_entryDeaths[e] > 0 ? float(g_entryKills[e]) / float(g_entryDeaths[e]) : float(g_entryKills[e]);
		new teamName[8];
		GetTeamName(g_liveRosterTeam[e], teamName, charsmax(teamName));
		client_print(0, print_chat, "[MM] %s (Team %s): %d/%d  K/D %.2f  ADR %.1f",
			g_liveRosterName[e], teamName, g_entryKills[e], g_entryDeaths[e], kd, float(g_entryDamage[e]) / float(rounds));
		LogMatch("STATS name=%s team=%s kills=%d deaths=%d damage=%d rounds=%d",
			g_liveRosterName[e], teamName, g_entryKills[e], g_entryDeaths[e], g_entryDamage[e], g_statsRounds);
	}
}

public ReturnToWarmupAfterMatch(taskid)
{
	if (g_phase != PH_POSTMATCH)
	{
		return;
	}
	g_resultShowing = false;
	ClearHudChannel(HUD_CH_MAIN, -1.0, 0.12);
	ClearHudChannel(HUD_CH_READY, -1.0, 0.30);
	ClearHudChannel(HUD_CH_NOTREADY, -1.0, 0.55);
	set_hudmessage(255, 255, 255, -1.0, 0.30, 0, 0.0, 3.0, 0.0, 0.5, HUD_CH_CENTER);
	SendHumanHud(0, "SWITCHING BACK TO WARMUP", true);
	HudInvalidate(HUD_CH_CENTER);
	remove_task(TASK_CENTER_HUD_CLEAR);
	set_task(4.0, "ClearCenterHud", TASK_CENTER_HUD_CLEAR);
	UnfreezeTimeoutPlayers();
	if (ReturnToWarmupCommon(true))
	{
		LogMatch("match end: returned to warmup after %d seconds", MATCH_RESULT_SECONDS);
	}
}

stock EndMatch(winner, const reason[])
{
	ResetBotSkill();
	EndAllBotEco();
	g_switchPending = false;
	g_switchActive = false;
	g_switchBuyFix = false;
	remove_task(TASK_SIDE_SWITCH);
	remove_task(TASK_RECONNECT_WATCH);
	if (g_damageReportPending)
	{
		ShowDamageSummary();
	}
	StopParticipantDemos();
	ClearTimeoutAndRoundState();
	if (!SetPhase(PH_POSTMATCH, "postmatch"))
	{
		g_phase = PH_POSTMATCH;
	}
	CancelAllVotes(false, false);
	new winnerName[8];
	GetTeamName(winner, winnerName, charsmax(winnerName));
	client_print(0, print_chat, "[MM] Match over: Team %s wins %d:%d (%s).", winnerName, g_matchScoreA, g_matchScoreB, reason);
	LogMatch("RESULT mode=%d winner=%s score=%d:%d overtime_blocks=%d reason=%s", g_mode, winnerName, g_matchScoreA, g_matchScoreB, g_otNumber, reason);
	ApplyPendingMode(true);
	ResetReady();
	if (get_cvar_num("mm_result_screen") == 1)
	{
		SetFreezeTime(float(MATCH_RESULT_SECONDS + 10));
		ShowMatchResult(winner);
		remove_task(TASK_MATCH_END);
		set_task(float(MATCH_RESULT_SECONDS), "ReturnToWarmupAfterMatch", TASK_MATCH_END);
		return;
	}
	LogMatchStats();
	g_matchOverAt = get_gametime();
	ShowMatchOverHud(0);
	client_print(0, print_chat, "[MM] Back to warmup in %d seconds.", MATCH_END_DELAY_SECONDS);
	remove_task(TASK_MATCH_END);
	set_task(float(MATCH_END_DELAY_SECONDS), "SimpleReturnToWarmup", TASK_MATCH_END);
}

stock ShowMatchOverHud(target)
{
	new Float:hold = float(MATCH_END_DELAY_SECONDS) - (get_gametime() - g_matchOverAt) - 0.5;
	if (hold < 1.0)
	{
		return;
	}
	ShowTeamScoreHud(target, "MATCH OVER", "", hold, 0.0, 0.8, true);
	ShowVersionHud(target, hold);
}

stock LogMatchStats()
{
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new teamName[8];
		GetTeamName(g_liveRosterTeam[e], teamName, charsmax(teamName));
		LogMatch("STATS name=%s team=%s kills=%d deaths=%d damage=%d rounds=%d",
			g_liveRosterName[e], teamName, g_entryKills[e], g_entryDeaths[e], g_entryDamage[e], g_statsRounds);
	}
}

public ResendMatchOverTask(taskid)
{
	if (g_phase == PH_POSTMATCH)
	{
		ShowMatchOverHud(taskid - TASK_RESULT_RESEND_BASE);
	}
}

public SimpleReturnToWarmup(taskid)
{
	g_matchOverAt = 0.0;
	if (g_phase != PH_POSTMATCH)
	{
		return;
	}
	new bool:restart = get_cvar_num("mm_warmup_restart") == 1;
	if (ReturnToWarmupCommon(restart))
	{
		LogMatch("match end: back to warmup%s", restart ? ", sv_restartround 1" : " (no restart)");
	}
}
