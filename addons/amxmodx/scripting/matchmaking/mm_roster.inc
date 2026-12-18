#if defined _mm_roster_included
	#endinput
#endif
#define _mm_roster_included

// ---- Client lifecycle, map-transition roster restore, live roster, reconnect grace, and bot takeover ----

public client_putinserver(id)
{
	if (g_roundEndHelper)
	{
		return;
	}
	RefreshUserMessageIds();
	g_ready[id] = false;
	g_readyRestartHudReset[id] = false;
	g_modeVote[id] = 0;
	g_mrVote[id] = 0;
	g_mapVote[id] = 0;
	g_mapMenuPage[id] = 0;
	g_sideVote[id] = 0;
	g_timeoutVote[id] = 0;
	g_cancelVote[id] = 0;
	g_hideWeaponFlags[id] = 0;
	g_rosterRestorePending[id] = false;
	g_knifeVote[id] = 0;
	g_botVote[id] = 0;
	g_kickVote[id] = 0;
	g_demoRecording[id] = false;
	get_user_name(id, g_cachedName[id], charsmax(g_cachedName[]));
	g_liveRestoreMoney[id] = -1;
	g_ecoActive[id] = false;
	g_siteApplied[id] = false;
	g_lastVoteCallAt[id] = 0.0;
	g_botJoinPending[id] = false;
	g_saveRound[id] = 0;
	g_teamMenuOpen[id] = false;
	g_menuSelectAt[id] = 0.0;
	g_pickupWeapon[id] = 0;

	if (is_user_hltv(id))
	{
		set_task(1.0, "CheckHLTVAccess", TASK_HLTV_CHECK_BASE + id);
		return;
	}
	remove_task(TASK_ALLOWSPEC_BASE + id);
	set_task(2.0, "SendAllowSpecTask", TASK_ALLOWSPEC_BASE + id);
	remove_task(TASK_CLIENT_RATES_BASE + id);
	set_task(3.0, "ApplyClientRatesTask", TASK_CLIENT_RATES_BASE + id);
	remove_task(TASK_EMPTY_SERVER);

	set_task(1.0, "RestoreRosterPlayer", TASK_RESTORE_BASE + id);
	set_task(1.0, "PromptActiveVote", TASK_PROMPT_VOTES_BASE + id);
	set_task(1.0, "RefreshWarmupHudForPlayer", TASK_JOIN_HUD_BASE + id);
	set_task(1.0, "RefreshBombHideForPlayer", TASK_BOMB_HUD_BASE + id);
	if (IsLivePhase())
	{
		g_rosterTeam[id] = TEAM_NONE;
		remove_task(TASK_LIVE_JOIN_BASE + id);
		set_task(1.0, "HandleLiveJoin", TASK_LIVE_JOIN_BASE + id);
		if (is_user_bot(id) && BotTestActive())
		{
			remove_task(TASK_BOT_FILL_BASE + id);
			set_task(1.5, "AssignFillBot", TASK_BOT_FILL_BASE + id);
		}
	}
}

public ApplyClientRatesTask(taskid)
{
	new id = taskid - TASK_CLIENT_RATES_BASE;
	if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id) || !get_cvar_num("mm_client_rates"))
	{
		return;
	}
	client_cmd(id, CLIENT_RATE_COMMANDS);
	DebugMatch("client rates applied id=%d: %s", id, CLIENT_RATE_COMMANDS);
}

#if AMXX_VERSION_NUM >= 183
public client_disconnected(id)
#else
public client_disconnect(id)
#endif
{
	if (g_roundEndHelper)
	{
		return;
	}
	remove_task(TASK_CLIENT_RATES_BASE + id);
	remove_task(TASK_BOT_FILL_BASE + id);
	remove_task(TASK_BOT_PICKUP_BASE + id);
	remove_task(TASK_ALLOWSPEC_BASE + id);
	remove_task(TASK_PROMPT_VOTES_BASE + id);
	remove_task(TASK_JOIN_HUD_BASE + id);
	remove_task(TASK_SYNC_TEAM_BASE + id);
	remove_task(TASK_RESET_HUD_BASE + id);
	remove_task(TASK_KNIFE_LOADOUT_BASE + id);
	remove_task(TASK_NO_RESPAWN_BASE + id);
	remove_task(TASK_RESULT_RESEND_BASE + id);
	remove_task(TASK_LOADOUT_BASE + id);
	remove_task(TASK_WARMUP_RESPAWN_BASE + id);
	remove_task(TASK_RESTORE_BASE + id);
	remove_task(TASK_ROSTER_RETRY_BASE + id);
	remove_task(TASK_HLTV_CHECK_BASE + id);
	remove_task(TASK_LIVE_JOIN_BASE + id);
	remove_task(TASK_BOMB_HUD_BASE + id);
	g_teamMenuOpen[id] = false;
	g_menuSelectAt[id] = 0.0;
	g_pickupWeapon[id] = 0;
	set_task(0.3, "CheckCommenceAfterLeave");
	g_rosterRetryCount[id] = 0;
	g_rosterRestorePending[id] = false;
	if (g_playerLiveEntry[id] >= 0)
	{
		new e = g_playerLiveEntry[id];
		g_liveRosterSlot[e] = 0;
		g_liveRosterMoney[e] = RealMoney(id);
		g_liveRosterDeadRound[e] = (InFreezeTime() || g_awaitingFreeze) ? -1 : g_roundSerial;
		if (IsLivePhase() && g_liveRosterKicked[e])
		{
			if (BotTestActive())
			{
				BotFillEntry(e);
			}
			else
			{
				LogMatch("voted-out player left entry=%d name=%s; slot stays empty", e, g_cachedName[id]);
			}
		}
		else if (IsLivePhase())
		{
			new stillHere;
			for (new o = 0; o < g_liveRosterCount; o++)
			{
				if (o != e && g_liveRosterSlot[o] > 0 && g_liveRosterSlot[o] != id && is_user_connected(g_liveRosterSlot[o]) && !(BotTestActive() && is_user_bot(g_liveRosterSlot[o])))
				{
					stillHere++;
				}
			}
			if (stillHere == 0)
			{
				LogMatch("last match participant disconnected entry=%d name=%s; aborting immediately", e, g_cachedName[id]);
				g_playerLiveEntry[id] = -1;
				AbortMatch("all match players left");
			}
			else
			{
				g_liveRosterGoneAt[e] = get_gametime();
				g_liveRosterLastWarn[e] = RECONNECT_GRACE_SECONDS;
				LogMatch("live roster player disconnected entry=%d name=%s; abort in %d s unless reconnected", e, g_cachedName[id], RECONNECT_GRACE_SECONDS);
				if (BotTestActive())
				{
					client_print(0, print_chat, "[MM] %s disconnected. A bot takes the slot in %d seconds if the player does not reconnect.", g_cachedName[id], RECONNECT_GRACE_SECONDS);
				}
				else
				{
					client_print(0, print_chat, "[MM] %s disconnected. Aborting the match in %d seconds if the player does not reconnect (or start a cancel vote).", g_cachedName[id], RECONNECT_GRACE_SECONDS);
				}
				if (!task_exists(TASK_RECONNECT_WATCH))
				{
					set_task(1.0, "ReconnectWatch", TASK_RECONNECT_WATCH, "", 0, "b");
				}
			}
		}
	}
	g_playerLiveEntry[id] = -1;
	g_ecoActive[id] = false;
	g_ready[id] = false;
	g_readyRestartHudReset[id] = false;
	g_modeVote[id] = 0;
	g_mrVote[id] = 0;
	g_mapVote[id] = 0;
	g_mapMenuPage[id] = 0;
	g_sideVote[id] = 0;
	g_timeoutVote[id] = 0;
	g_cancelVote[id] = 0;
	g_knifeVote[id] = 0;
	g_botVote[id] = 0;
	g_kickVote[id] = 0;
	g_rosterTeam[id] = TEAM_NONE;
	g_restoreMoneyPending[id] = false;
	g_hideWeaponFlags[id] = 0;
	if (IsPreMatch())
	{
		CheckReadyCount();
	}
	remove_task(TASK_VOTE_CHECK);
	set_task(0.2, "CheckVotesAfterDisconnect", TASK_VOTE_CHECK);
	remove_task(TASK_EMPTY_SERVER);
	set_task(30.0, "CheckEmptyServer", TASK_EMPTY_SERVER);
}

public CheckVotesAfterDisconnect(taskid)
{
	CheckActiveVoteCompletion();
	if (IsPreMatch())
	{
		CheckReadyCount(false);
	}
}

public client_infochanged(id)
{
	if (is_user_connected(id))
	{
		new name[MAX_PLAYER_NAME];
		get_user_info(id, "name", name, charsmax(name));
		if (name[0])
		{
			copy(g_cachedName[id], charsmax(g_cachedName[]), name);
			if (g_playerLiveEntry[id] >= 0)
			{
				copy(g_liveRosterName[g_playerLiveEntry[id]], charsmax(g_liveRosterName[]), name);
			}
		}
	}
}

public CheckHLTVAccess(taskid)
{
	new id = taskid - TASK_HLTV_CHECK_BASE;
	if (!is_user_connected(id) || !is_user_hltv(id))
	{
		return;
	}
	if (!HLTVAllowed(id))
	{
		LogMatch("rejected unconfigured HLTV slot=%d", id);
		server_cmd("kick #%d ^"HLTV not allowlisted^"", get_user_userid(id));
		server_exec();
	}
}

// ---- Map-transition roster restore ----

public RestoreRosterPlayer(taskid)
{
	new id = taskid - TASK_RESTORE_BASE;
	DebugMatch("RestoreRosterPlayer begin slot=%d connected=%d phase=%d resuming=%d logical_team=%d",
		id, is_user_connected(id), g_phase, g_resumingMap, g_rosterTeam[id]);
	if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
	{
		DebugMatch("RestoreRosterPlayer skipped slot=%d", id);
		return;
	}
	if (IsLivePhase())
	{
		return;
	}
	new auth[MAX_AUTHID];
	PlayerKey(id, auth, charsmax(auth));
	if (!StableAuthId(auth))
	{
		DebugMatch("RestoreRosterPlayer no stable auth slot=%d; manual team registration required=%d", id, g_resumingMap);
		if (g_resumingMap)
		{
			g_rosterTeam[id] = TEAM_NONE;
			g_rosterAuth[id][0] = 0;
		}
		return;
	}
	if (g_rosterTeam[id] != TEAM_NONE && equal(auth, g_rosterAuth[id]))
	{
		DebugMatch("RestoreRosterPlayer set saved identity slot=%d identity=%d side=%d", id, g_rosterTeam[id], SideForIdentity(g_rosterTeam[id]));
		ApplyRestoredSide(id);
		DebugMatch("RestoreRosterPlayer same-slot team set completed slot=%d", id);
		return;
	}
	for (new slot = 1; slot <= get_maxplayers(); slot++)
	{
		if (slot != id && !is_user_connected(slot) && g_rosterTeam[slot] != TEAM_NONE && g_rosterAuth[slot][0] && equal(auth, g_rosterAuth[slot]))
		{
			g_rosterTeam[id] = g_rosterTeam[slot];
			copy(g_rosterAuth[id], MAX_AUTHID - 1, auth);
			DebugMatch("RestoreRosterPlayer copied identity slot=%d from_slot=%d identity=%d side=%d", id, slot, g_rosterTeam[id], SideForIdentity(g_rosterTeam[id]));
			ApplyRestoredSide(id);
			DebugMatch("RestoreRosterPlayer copied-slot team set completed slot=%d", id);
			g_ready[id] = false;
			return;
		}
	}
	g_rosterTeam[id] = TEAM_NONE;
	g_rosterAuth[id][0] = 0;
	for (new i = 0; i < g_savedRosterCount; i++)
	{
		if (!g_savedRosterUsed[i] && equal(auth, g_savedRosterAuth[i]))
		{
			g_savedRosterUsed[i] = true;
			g_rosterTeam[id] = g_savedRosterTeam[i];
			copy(g_rosterAuth[id], MAX_AUTHID - 1, auth);
			DebugMatch("RestoreRosterPlayer saved-file identity slot=%d identity=%d side=%d", id, g_rosterTeam[id], SideForIdentity(g_rosterTeam[id]));
			ApplyRestoredSide(id);
			DebugMatch("RestoreRosterPlayer saved-file team set completed slot=%d", id);
			g_ready[id] = false;
			LogMatch("restored map-transition roster id=%d team=%d", get_user_userid(id), g_rosterTeam[id]);
			return;
		}
	}
}

stock ApplyRestoredSide(id)
{
	g_rosterRetryCount[id] = 0;
	g_rosterRestorePending[id] = false;
	remove_task(TASK_ROSTER_RETRY_BASE + id);
	if (get_cvar_num("mm_roster_restore") <= 0)
	{
		DebugMatch("roster restore side forcing disabled (mm_roster_restore 0) slot=%d identity=%d", id, g_rosterTeam[id]);
		client_print(id, print_chat, "[MM] Your match team was restored. Please join the %s side.", SideForIdentity(g_rosterTeam[id]) == CS_TEAM_CT ? "CT" : "T");
		return;
	}
	g_rosterRestorePending[id] = true;
	TryApplyRestoredSide(id);
}

stock TryApplyRestoredSide(id)
{
	if (!is_user_connected(id) || g_rosterTeam[id] == TEAM_NONE || !g_rosterRestorePending[id])
	{
		g_rosterRestorePending[id] = false;
		return;
	}
	new CsTeams:current = cs_get_user_team(id);
	new CsTeams:wanted = CsTeams:SideForIdentity(g_rosterTeam[id]);
	if (current != CS_TEAM_T && current != CS_TEAM_CT)
	{
		if (g_rosterRetryCount[id]++ < 15)
		{
			DebugMatch("roster restore deferred slot=%d current_team=%d try=%d", id, _:current, g_rosterRetryCount[id]);
			set_task(2.0, "RetryRestoredSide", TASK_ROSTER_RETRY_BASE + id);
		}
		else
		{
			DebugMatch("roster restore gave up slot=%d; player must join manually", id);
			g_rosterRestorePending[id] = false;
			client_print(id, print_chat, "[MM] Please join the %s side.", wanted == CS_TEAM_CT ? "CT" : "T");
		}
		return;
	}
	if (current != wanted)
	{
		DebugMatch("roster restore cs_set_user_team begin slot=%d from=%d to=%d", id, _:current, _:wanted);
		g_internalTeamChange = true;
		SetUserSide(id, wanted);
		g_internalTeamChange = false;
		DebugMatch("roster restore cs_set_user_team done slot=%d", id);
		client_print(id, print_chat, "[MM] You were moved back to your match team (%s side).", wanted == CS_TEAM_CT ? "CT" : "T");
	}
	g_rosterRestorePending[id] = false;
	g_ready[id] = false;
	LogMatch("map-transition side applied userid=%d identity=%d side=%d", get_user_userid(id), g_rosterTeam[id], _:wanted);
	if (IsPreMatch())
	{
		CheckReadyCount();
	}
}

public RetryRestoredSide(taskid)
{
	TryApplyRestoredSide(taskid - TASK_ROSTER_RETRY_BASE);
}

// ---- Team menus, warmup respawn, spawn/buy/drop hooks, and chat command routing ----

public OnWarmupHudReset(id)
{
	if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id))
	{
		return;
	}
	if (g_readyRestartActive && g_readyFinalRestartPending && !g_readyFinalRestartObserved)
	{
		DebugMatch("ResetHUD id=%d userid=%d team=%d alive=%d roster_reset=%d", id, get_user_userid(id), g_rosterTeam[id], is_user_alive(id), g_readyRestartHudReset[id]);
		if (g_rosterTeam[id] != TEAM_NONE && FinalRestartWindowOpen())
		{
			g_readyRestartHudReset[id] = true;
			CheckFinalRestartHudResets();
		}
	}
	if (g_phase == PH_POSTMATCH && g_resultShowing)
	{
		remove_task(TASK_RESULT_RESEND_BASE + id);
		set_task(0.3, "ResendMatchResultTask", TASK_RESULT_RESEND_BASE + id);
	}
	else if (g_phase == PH_POSTMATCH && g_matchOverAt > 0.0)
	{
		remove_task(TASK_RESULT_RESEND_BASE + id);
		set_task(0.3, "ResendMatchOverTask", TASK_RESULT_RESEND_BASE + id);
	}
	if (IsPreMatch() || g_readyRestartActive)
	{
		remove_task(TASK_RESET_HUD_BASE + id);
		set_task(0.2, "RefreshWarmupHudAfterReset", TASK_RESET_HUD_BASE + id);
	}
}

public WarmupLateJoinSpawn(taskid)
{
	new id = taskid - TASK_WARMUP_RESPAWN_BASE;
	if (!is_user_connected(id) || is_user_alive(id) || !IsPreMatch() || g_readyRestartActive || g_mapChangePending || ++g_warmupRespawnTries[id] > 8)
	{
		remove_task(taskid);
		return;
	}
	new CsTeams:side = cs_get_user_team(id);
	if (side != CS_TEAM_CT && side != CS_TEAM_T)
	{
		remove_task(taskid);
		return;
	}
	dllfunc(DLLFunc_Spawn, id);
	DebugMatch("warmup late-join spawn id=%d try=%d alive=%d", id, g_warmupRespawnTries[id], is_user_alive(id));
	if (is_user_alive(id))
	{
		remove_task(taskid);
	}
}

public WarmupRespawnTick(taskid)
{
	new id = taskid - TASK_WARMUP_RESPAWN_BASE;
	if (!is_user_connected(id) || is_user_alive(id) || !IsPreMatch() || g_readyRestartActive || g_mapChangePending || ++g_warmupRespawnTries[id] > 15)
	{
		remove_task(taskid);
		return;
	}
	new CsTeams:side = cs_get_user_team(id);
	if (side != CS_TEAM_CT && side != CS_TEAM_T)
	{
		remove_task(taskid);
		return;
	}
	set_pev(id, pev_deadflag, DEAD_RESPAWNABLE);
	dllfunc(DLLFunc_Think, id);
	if (is_user_bot(id) && pev(id, pev_deadflag) == DEAD_RESPAWNABLE)
	{
		dllfunc(DLLFunc_Spawn, id);
	}
	if (is_user_alive(id))
	{
		DebugMatch("warmup late-join respawn id=%d after %d tries", id, g_warmupRespawnTries[id]);
		remove_task(taskid);
	}
}

// ---- Live roster: reconnect grace and bot slot takeover ----

stock ClearLiveRoster()
{
	g_switchPending = false;
	g_switchActive = false;
	g_switchBuyFix = false;
	remove_task(TASK_SIDE_SWITCH);
	g_liveRosterCount = 0;
	remove_task(TASK_RECONNECT_WATCH);
	for (new e = 0; e < MAX_LIVE_ROSTER; e++)
	{
		g_liveRosterGoneAt[e] = 0.0;
		g_liveRosterBotFill[e] = false;
		g_liveRosterHumanKey[e][0] = 0;
		g_liveRosterKicked[e] = false;
	}
	g_kickedKeyCount = 0;
	for (new id = 0; id <= MAX_PLAYERS; id++)
	{
		g_playerLiveEntry[id] = -1;
		remove_task(TASK_LIVE_JOIN_BASE + id);
	}
}

stock SnapshotLiveRoster()
{
	ClearLiveRoster();
	for (new id = 1; id <= get_maxplayers() && g_liveRosterCount < MAX_LIVE_ROSTER; id++)
	{
		if (!IsMatchClient(id) || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		new e = g_liveRosterCount++;
		PlayerKey(id, g_liveRosterKey[e], charsmax(g_liveRosterKey[]));
		g_liveRosterTeam[e] = g_rosterTeam[id];
		g_liveRosterSlot[e] = id;
		get_user_name(id, g_liveRosterName[e], charsmax(g_liveRosterName[]));
		g_liveRosterMoney[e] = -1;
		g_liveRosterDeadRound[e] = -1;
		g_entryKills[e] = 0;
		g_entryDeaths[e] = 0;
		g_entryDamage[e] = 0;
		g_playerLiveEntry[id] = e;
		LogMatch("live roster entry=%d team=%d name=%s key=%s", e, g_liveRosterTeam[e], g_liveRosterName[e], g_liveRosterKey[e]);
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id) && g_playerLiveEntry[id] < 0 && cs_get_user_team(id) != CS_TEAM_SPECTATOR)
		{
			ScheduleLiveTeamCheck(id);
		}
	}
}

public ReconnectWatch(taskid)
{
	if (!IsLivePhase())
	{
		remove_task(TASK_RECONNECT_WATCH);
		return;
	}
	new bool:anyGone;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (g_liveRosterGoneAt[e] <= 0.0)
		{
			continue;
		}
		anyGone = true;
		new left = RECONNECT_GRACE_SECONDS - floatround(get_gametime() - g_liveRosterGoneAt[e], floatround_floor);
		if (left <= 0 && BotTestActive())
		{
			BotFillEntry(e);
			continue;
		}
		if (left <= 0)
		{
			new reason[96];
			formatex(reason, charsmax(reason), "%s did not reconnect within %d seconds", g_liveRosterName[e], RECONNECT_GRACE_SECONDS);
			LogMatch("reconnect grace expired entry=%d name=%s", e, g_liveRosterName[e]);
			AbortMatch(reason);
			return;
		}
		if ((left == 30 || left == 10 || left == 5) && g_liveRosterLastWarn[e] != left)
		{
			g_liveRosterLastWarn[e] = left;
			client_print(0, print_chat, BotTestActive() ? "[MM] A bot takes the slot in %d seconds if %s does not reconnect." : "[MM] Aborting the match in %d seconds if %s does not reconnect.",
				left, g_liveRosterName[e]);
		}
	}
	if (!anyGone)
	{
		remove_task(TASK_RECONNECT_WATCH);
	}
}

stock FindLiveEntry(const key[], const name[])
{
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (LiveEntryFree(e) && equal(g_liveRosterKey[e], key) && equali(g_liveRosterName[e], name))
		{
			return e;
		}
	}
	new found = -1, candidates;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		if (LiveEntryFree(e) && equal(g_liveRosterKey[e], key))
		{
			found = e;
			candidates++;
		}
	}
	return (candidates == 1) ? found : -1;
}

public BlockReconnectRespawn(taskid)
{
	new id = taskid - TASK_NO_RESPAWN_BASE;
	if (is_user_alive(id) && IsLivePhase())
	{
		g_suppressDeathStats = true;
		user_kill(id, 1);
		g_suppressDeathStats = false;
		client_print(id, print_chat, "[MM] You already died this round. You play again from the next round.");
		LogMatch("blocked same-round respawn after reconnect name=%s", g_cachedName[id]);
	}
}

public HandleLiveJoin(taskid)
{
	new id = taskid - TASK_LIVE_JOIN_BASE;
	if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || !IsLivePhase())
	{
		return;
	}
	new key[48];
	PlayerKey(id, key, charsmax(key));
	g_playerLiveEntry[id] = -1;
	if (IsKickedKey(key))
	{
		g_rosterTeam[id] = TEAM_NONE;
		client_print(id, print_chat, "[MM] You were voted out of your team: you can only spectate this match.");
		LogMatch("voted-out player rejoined as spectator name=%s", g_cachedName[id]);
		return;
	}
	new e = FindLiveEntry(key, g_cachedName[id]);
	new bool:replacedBot;
	g_botJoinPending[id] = false;
	if (e < 0 && BotTestActive())
	{
		if (OwnSlotHeldByBot(key))
		{
			e = TakeOverBotEntry(id, key);
			replacedBot = (e >= 0);
		}
		else if (LiveRosterBotCount(TEAM_NONE) > 0)
		{
			g_botJoinPending[id] = true;
			g_rosterTeam[id] = TEAM_NONE;
			LogMatch("live bot match join name=%s key=%s - may replace a bot", g_cachedName[id], key);
			client_print(id, print_chat, "[MM] Bot match running: pick T or CT to replace a bot on that side, or spectate.");
			return;
		}
	}
	if (e >= 0)
	{
		AssignLiveEntry(id, e, key, replacedBot);
	}
	if (g_playerLiveEntry[id] < 0)
	{
		g_rosterTeam[id] = TEAM_NONE;
		LogMatch("live join (spectate only) name=%s key=%s", g_cachedName[id], key);
		client_print(id, print_chat, "[MM] A live match is running: choose Spectate in the team menu.");
		return;
	}
	g_liveJoinTries[id] = 0;
	remove_task(TASK_LIVE_JOIN_BASE + id);
	set_task(1.0, "LiveJoinTick", TASK_LIVE_JOIN_BASE + id, "", 0, "b");
}

stock LiveRosterBotCount(team)
{
	new n;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new slot = g_liveRosterSlot[e];
		if ((team == TEAM_NONE || g_liveRosterTeam[e] == team) && slot > 0 && is_user_connected(slot) && is_user_bot(slot))
		{
			n++;
		}
	}
	return n;
}

stock bool:OwnSlotHeldByBot(const key[])
{
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new slot = g_liveRosterSlot[e];
		if (g_liveRosterHumanKey[e][0] && equal(g_liveRosterHumanKey[e], key) && slot > 0 && is_user_connected(slot) && is_user_bot(slot))
		{
			return true;
		}
	}
	return false;
}

stock bool:BotJoinCandidate(id)
{
	return g_botJoinPending[id] && BotTestActive() && IsLivePhase() && g_playerLiveEntry[id] < 0 && !is_user_bot(id) && !is_user_hltv(id);
}

stock BotJoinPickSide(id, key)
{
	new team;
	if (key == 1 || key == 2)
	{
		new CsTeams:side = (key == 1) ? CS_TEAM_T : CS_TEAM_CT;
		team = (SideForIdentity(TEAM_A) == side) ? TEAM_A : TEAM_B;
	}
	else
	{
		team = (LiveRosterBotCount(TEAM_A) >= LiveRosterBotCount(TEAM_B)) ? TEAM_A : TEAM_B;
	}
	new sideName[8];
	GetSideName(SideForIdentity(team), sideName, charsmax(sideName));
	if (LiveRosterBotCount(team) == 0)
	{
		client_print(id, print_chat, "[MM] No bot to replace on the %s side.", sideName);
		return 0;
	}
	new pkey[48];
	PlayerKey(id, pkey, charsmax(pkey));
	new e = TakeOverBotEntry(id, pkey, team);
	if (e < 0)
	{
		client_print(id, print_chat, "[MM] No bot to replace on the %s side.", sideName);
		return 0;
	}
	g_botJoinPending[id] = false;
	AssignLiveEntry(id, e, pkey, true);
	g_liveJoinTries[id] = 0;
	remove_task(TASK_LIVE_JOIN_BASE + id);
	set_task(2.0, "LiveJoinTick", TASK_LIVE_JOIN_BASE + id, "", 0, "b");
	return (SideForIdentity(team) == CS_TEAM_CT) ? 2 : 1;
}

// Shared bot-join side selection for menuselect and jointeam.
stock TryBotJoinSelect(id, k, const cmdName[], bool:clearMenuOpen)
{
	new allowed = BotJoinPickSide(id, k);
	if (!allowed)
	{
		return PLUGIN_HANDLED;
	}
	if (clearMenuOpen)
	{
		g_teamMenuOpen[id] = false;
	}
	if (allowed != k)
	{
		new key2[4];
		num_to_str(allowed, key2, charsmax(key2));
		g_allowTeamCmd[id] = true;
		engclient_cmd(id, cmdName, key2);
		g_allowTeamCmd[id] = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

stock AssignLiveEntry(id, e, const key[], bool:replacedBot)
{
	g_liveRosterSlot[e] = id;
	g_playerLiveEntry[id] = e;
	g_rosterTeam[id] = g_liveRosterTeam[e];
	if (g_liveRosterGoneAt[e] > 0.0)
	{
		g_liveRosterGoneAt[e] = 0.0;
		client_print(0, print_chat, "[MM] %s is back - match abort cancelled.", g_cachedName[id]);
	}
	new teamName[8], sideName[8];
	GetTeamName(g_rosterTeam[id], teamName, charsmax(teamName));
	GetSideName(SideForIdentity(g_rosterTeam[id]), sideName, charsmax(sideName));
	LogMatch("live rejoin entry=%d name=%s team=%s side=%s key=%s", e, g_cachedName[id], teamName, sideName, key);
	if (!replacedBot)
	{
		client_print(0, print_chat, "[MM] %s reconnected and rejoins Team %s (%s).", g_cachedName[id], teamName, sideName);
	}
	g_liveRestoreMoney[id] = g_liveRosterMoney[e];
}

stock TakeOverBotEntry(id, const key[], forcedTeam = TEAM_NONE)
{
	new botsA, botsB, humansA, humansB;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new slot = g_liveRosterSlot[e];
		new bool:bot = slot > 0 && is_user_connected(slot) && is_user_bot(slot);
		if (g_liveRosterTeam[e] == TEAM_A) { if (bot) botsA++; else humansA++; }
		else if (g_liveRosterTeam[e] == TEAM_B) { if (bot) botsB++; else humansB++; }
	}
	if (botsA + botsB == 0)
	{
		return -1;
	}
	new team = (botsA > botsB || (botsA == botsB && humansA <= humansB)) ? TEAM_A : TEAM_B;
	if ((team == TEAM_A && !botsA) || (team == TEAM_B && !botsB))
	{
		team = (team == TEAM_A) ? TEAM_B : TEAM_A;
	}
	if (forcedTeam != TEAM_NONE)
	{
		if ((forcedTeam == TEAM_A && !botsA) || (forcedTeam == TEAM_B && !botsB))
		{
			return -1;
		}
		team = forcedTeam;
	}
	new pick = -1;
	for (new e = 0; e < g_liveRosterCount; e++)
	{
		new slot = g_liveRosterSlot[e];
		if (g_liveRosterHumanKey[e][0] && equal(g_liveRosterHumanKey[e], key) && slot > 0 && is_user_connected(slot) && is_user_bot(slot)
			&& (forcedTeam == TEAM_NONE || g_liveRosterTeam[e] == forcedTeam))
		{
			pick = e;
			team = g_liveRosterTeam[e];
			break;
		}
	}
	for (new pass = 0; pass < 2 && pick < 0; pass++)
	{
		for (new e = 0; e < g_liveRosterCount; e++)
		{
			new slot = g_liveRosterSlot[e];
			if (g_liveRosterTeam[e] == team && slot > 0 && is_user_connected(slot) && is_user_bot(slot) && (pass == 1 || !is_user_alive(slot)))
			{
				pick = e;
				break;
			}
		}
	}
	if (pick < 0)
	{
		return -1;
	}
	new bot = g_liveRosterSlot[pick];
	new botName[MAX_PLAYER_NAME];
	get_user_name(bot, botName, charsmax(botName));
	g_liveRosterMoney[pick] = RealMoney(bot);
	g_liveRosterHumanKey[pick][0] = 0;
	g_liveRosterKicked[pick] = false;
	g_ecoActive[bot] = false;
	g_liveRosterDeadRound[pick] = (InFreezeTime() || g_awaitingFreeze) ? -1 : g_roundSerial;
	copy(g_liveRosterKey[pick], charsmax(g_liveRosterKey[]), key);
	copy(g_liveRosterName[pick], charsmax(g_liveRosterName[]), g_cachedName[id]);
	g_liveRosterGoneAt[pick] = 0.0;
	g_playerLiveEntry[bot] = -1;
	g_rosterTeam[bot] = TEAM_NONE;
	g_liveRosterSlot[pick] = 0;
	server_cmd("kick #%d", get_user_userid(bot));
	set_cvar_num("yb_quota", max(0, get_cvar_num("yb_quota") - 1));
	new teamName[8];
	GetTeamName(team, teamName, charsmax(teamName));
	LogMatch("bot match: %s replaces bot %s (entry=%d team=%s money=%d)", g_cachedName[id], botName, pick, teamName, g_liveRosterMoney[pick]);
	client_print(0, print_chat, "[MM] %s replaces the bot %s in Team %s.", g_cachedName[id], botName, teamName);
	return pick;
}

// ---- Team menu guard (live phases) ----

public OnShowMenu(msgid, dest, target)
{
	if (target < 1 || target > MAX_PLAYERS)
	{
		return PLUGIN_CONTINUE;
	}
	new text[64];
	get_msg_arg_string(4, text, charsmax(text));
	g_teamMenuOpen[target] = (contain(text, "Team_Select") != -1 || contain(text, "Select a team") != -1);
	if (g_teamMenuOpen[target])
	{
		LogMatch("team menu (text) sent id=%d keys=%d text=%s phase=%d alive=%d", target, get_msg_arg_int(1), text, g_phase, is_user_alive(target));
	}
	return PLUGIN_CONTINUE;
}

public OnVGUIMenu(msgid, dest, target)
{
	if (target < 1 || target > MAX_PLAYERS)
	{
		return PLUGIN_CONTINUE;
	}
	g_teamMenuOpen[target] = (get_msg_arg_int(1) == 2);
	if (g_teamMenuOpen[target])
	{
		LogMatch("team menu (VGUI) sent id=%d keys=%d args=%d phase=%d alive=%d", target, get_msg_arg_int(2), get_msg_args(), g_phase, is_user_alive(target));
	}
	if (g_teamMenuOpen[target] && get_msg_args() >= 2 && !(get_msg_arg_int(2) & (1 << 5)))
	{
		set_msg_arg_int(2, ARG_SHORT, get_msg_arg_int(2) | (1 << 5));
	}
	return PLUGIN_CONTINUE;
}

public CmdMenuSelect(id)
{
	new sel[4], menuId, menuKeys;
	read_argv(1, sel, charsmax(sel));
	new pressed = str_to_num(sel);
	g_menuSelectAt[id] = get_gametime();
	if (get_user_menu(id, menuId, menuKeys) && menuId > 0)
	{
		g_teamMenuOpen[id] = false;
		if (pressed >= 1 && pressed <= 10 && (menuKeys & (1 << (pressed - 1))))
		{
			return PLUGIN_CONTINUE;
		}
	}
	if (g_teamMenuOpen[id] && !is_user_hltv(id) && is_user_alive(id))
	{
		if (pressed == 6 && (!IsLivePhase() || g_playerLiveEntry[id] < 0))
		{
			QuietRemoveFromRound(id);
		}
	}
	if (!g_teamMenuOpen[id] || g_allowTeamCmd[id] || !IsLivePhase() || is_user_hltv(id) || (is_user_bot(id) && BotTestActive()))
	{
		if (g_teamMenuOpen[id] && (g_allowTeamCmd[id] || !IsLivePhase()))
		{
			g_teamMenuOpen[id] = false;
		}
		return PLUGIN_CONTINUE;
	}
	if (BotJoinCandidate(id))
	{
		if (pressed == 1 || pressed == 2 || pressed == 5)
		{
			return TryBotJoinSelect(id, pressed, "menuselect", true);
		}
		g_teamMenuOpen[id] = false;
		return PLUGIN_CONTINUE;
	}
	if (pressed == 10 || pressed == 0)
	{
		g_teamMenuOpen[id] = false;
		return PLUGIN_CONTINUE;
	}
	if (g_playerLiveEntry[id] >= 0 && g_rosterTeam[id] != TEAM_NONE)
	{
		new wanted = (SideForIdentity(g_rosterTeam[id]) == CS_TEAM_CT) ? 2 : 1;
		if (pressed == wanted)
		{
			g_teamMenuOpen[id] = false;
			return PLUGIN_CONTINUE;
		}
		new sideName[8];
		GetSideName(SideForIdentity(g_rosterTeam[id]), sideName, charsmax(sideName));
		client_print(id, print_chat, "[MM] Live match: you play on the %s side (key %d).", sideName, wanted);
		return PLUGIN_HANDLED;
	}
	if (pressed == 6)
	{
		g_teamMenuOpen[id] = false;
		return PLUGIN_CONTINUE;
	}
	client_print(id, print_chat, "[MM] A live match is running: you can only spectate.");
	return PLUGIN_HANDLED;
}

public LiveJoinTick(taskid)
{
	new id = taskid - TASK_LIVE_JOIN_BASE;
	if (!is_user_connected(id) || !IsLivePhase() || ++g_liveJoinTries[id] > 30)
	{
		remove_task(taskid);
		return;
	}
	new CsTeams:side = cs_get_user_team(id);
	g_allowTeamCmd[id] = true;
	if (g_playerLiveEntry[id] >= 0)
	{
		new CsTeams:wanted = SideForIdentity(g_rosterTeam[id]);
		if (side == wanted)
		{
			if (g_liveRestoreMoney[id] >= 0)
			{
				cs_set_user_money(id, g_liveRestoreMoney[id], 1);
				LogMatch("live rejoin money restored name=%s money=%d", g_cachedName[id], g_liveRestoreMoney[id]);
				g_liveRestoreMoney[id] = -1;
			}
			g_allowTeamCmd[id] = false;
			remove_task(taskid);
			return;
		}
		engclient_cmd(id, "chooseteam");
		engclient_cmd(id, "menuselect", wanted == CS_TEAM_CT ? "2" : "1");
		engclient_cmd(id, "menuselect", "5");
	}
	else
	{
		if (side == CS_TEAM_SPECTATOR)
		{
			g_allowTeamCmd[id] = false;
			remove_task(taskid);
			return;
		}
		if ((side == CS_TEAM_T || side == CS_TEAM_CT) && g_liveJoinTries[id] > 12)
		{
			LogMatch("outsider could not be moved to spectator, kicking name=%s", g_cachedName[id]);
			g_allowTeamCmd[id] = false;
			remove_task(taskid);
			server_cmd("kick #%d ^"Live match in progress - spectate only^"", get_user_userid(id));
			return;
		}
		if ((side == CS_TEAM_T || side == CS_TEAM_CT) && g_liveJoinTries[id] > 3)
		{
			QuietRemoveFromRound(id);
			cs_set_user_team(id, CS_TEAM_SPECTATOR);
			LogMatch("outsider moved to spectator directly name=%s", g_cachedName[id]);
			client_print(id, print_chat, "[MM] A live match is running: you were moved to spectator.");
			g_allowTeamCmd[id] = false;
			return;
		}
		engclient_cmd(id, "chooseteam");
		engclient_cmd(id, "menuselect", "6");
	}
	g_allowTeamCmd[id] = false;
}

stock ScheduleLiveTeamCheck(id)
{
	g_liveJoinTries[id] = 0;
	remove_task(TASK_LIVE_JOIN_BASE + id);
	set_task(0.3, "LiveJoinTick", TASK_LIVE_JOIN_BASE + id, "", 0, "b");
}

stock bool:LiveTeamCommandAllowed(id)
{
	new cmd[16], arg[8];
	read_argv(0, cmd, charsmax(cmd));
	read_argv(1, arg, charsmax(arg));
	if (equali(cmd, "joinclass"))
	{
		return true;
	}
	if (g_playerLiveEntry[id] >= 0 && g_rosterTeam[id] != TEAM_NONE)
	{
		new wanted[4];
		copy(wanted, charsmax(wanted), SideForIdentity(g_rosterTeam[id]) == CS_TEAM_CT ? "2" : "1");
		if (equali(cmd, "jointeam") && equal(arg, wanted))
		{
			return true;
		}
		new sideName[8];
		GetSideName(SideForIdentity(g_rosterTeam[id]), sideName, charsmax(sideName));
		client_print(id, print_chat, "[MM] Live match: you play on the %s side and cannot switch teams.", sideName);
		return false;
	}
	if (BotJoinCandidate(id) && equali(cmd, "jointeam") && (equal(arg, "1") || equal(arg, "2") || equal(arg, "5")))
	{
		return true;
	}
	if (equali(cmd, "spectate") || (equali(cmd, "jointeam") && equal(arg, "6")))
	{
		return true;
	}
	client_print(id, print_chat, "[MM] A live match is running: you can only spectate.");
	return false;
}

// ---- Chat commands, spectate, team join, and TeamInfo registration ----

public CmdSay(id)
{
	if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id))
	{
		return PLUGIN_CONTINUE;
	}
	new text[192];
	read_args(text, charsmax(text));
	remove_quotes(text);
	trim(text);
	strtolower(text);

	if (get_cvar_num("mm_chat_vote") != 0)
	{
		new pick[8];
		copy(pick, charsmax(pick), text[(text[0] == '/' || text[0] == '!') ? 1 : 0]);
		if (strlen(pick) == 1 && isdigit(pick[0]) && ChatVote(id, pick[0] - '0'))
		{
			return PLUGIN_HANDLED;
		}
		if ((equal(pick, "yes") || equal(pick, "no")) && ChatVoteYesNo(id, equal(pick, "yes") != 0))
		{
			return PLUGIN_HANDLED;
		}
		if (equal(text, "votekick ", 9) || equal(text, "/votekick ", 10))
		{
			VoteKickByName(id, text[(text[0] == '/') ? 10 : 9]);
			return PLUGIN_HANDLED;
		}
	}
	if (equal(text, "/mode") || equal(text, "mode"))
	{
		OpenModeMenu(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "/mr") || equal(text, "mr"))
	{
		OpenMrMenu(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "spec") || equal(text, "/spec") || equal(text, "spectate") || equal(text, "/spectate"))
	{
		CmdGoSpectator(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "/mmdebug") || equal(text, "mmdebug"))
	{
		ToggleDebugMode(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "rdy") || equal(text, "/rdy") || equal(text, "ready"))
	{
		CmdReady(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "/botskill", 9) || equal(text, "botskill", 8))
	{
		CmdBotSkill(id, text);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "votekick") || equal(text, "/votekick"))
	{
		OpenKickMenu(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "bots") || equal(text, "/bots"))
	{
		StartBotVote(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "vote") || equal(text, "/vote"))
	{
		OpenCurrentVote(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "votemap") || equal(text, "/votemap"))
	{
		OpenMapVote(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "/timeout") || equal(text, "timeout"))
	{
		StartTimeoutVote(id);
		return PLUGIN_HANDLED;
	}
	if (equal(text, "/cancelvote") || equal(text, "cancelvote") || equal(text, "/cancel") || equal(text, "cancel"))
	{
		StartCancelVote(id);
		return PLUGIN_HANDLED;
	}
	if (BotTestActive())
	{
		new site, cmd[192];
		copy(cmd, charsmax(cmd), text[(text[0] == '/') ? 1 : 0]);
		if (IsSiteCall(text, site))
		{
			CmdSiteCall(id, site);
		}
		else if (equal(cmd, "eco"))
		{
			CmdEcoCall(id);
		}
		else if (equal(cmd, "drop") || equal(cmd, "drop ", 5))
		{
			CmdBotDrop(id, cmd);
		}
	}
	return PLUGIN_CONTINUE;
}

stock CmdGoSpectator(id)
{
	if (IsLivePhase() && g_playerLiveEntry[id] >= 0)
	{
		client_print(id, print_chat, "[MM] Match players cannot switch to spectator during a live match.");
		return;
	}
	if (cs_get_user_team(id) == CS_TEAM_SPECTATOR)
	{
		client_print(id, print_chat, "[MM] You are already a spectator.");
		return;
	}
	QuietRemoveFromRound(id);
	g_allowTeamCmd[id] = true;
	engclient_cmd(id, "chooseteam");
	engclient_cmd(id, "menuselect", "6");
	g_allowTeamCmd[id] = false;
	if (cs_get_user_team(id) != CS_TEAM_SPECTATOR)
	{
		QuietRemoveFromRound(id);
		cs_set_user_team(id, CS_TEAM_SPECTATOR);
	}
	client_print(id, print_chat, "[MM] You are now a spectator. Type 'chooseteam' or press M to play again.");
}

public CmdCancelVoteCommand(id)
{
	StartCancelVote(id);
	return PLUGIN_HANDLED;
}

public CmdJoinTeam(id)
{
	if (is_user_hltv(id))
	{
		return PLUGIN_CONTINUE;
	}
	new cmd[16], arg[8];
	read_argv(0, cmd, charsmax(cmd));
	read_argv(1, arg, charsmax(arg));
	if (IsLivePhase())
	{
		if (!g_allowTeamCmd[id] && BotJoinCandidate(id) && equali(cmd, "jointeam"))
		{
			new k = str_to_num(arg);
			if (k == 1 || k == 2 || k == 5)
			{
				return TryBotJoinSelect(id, k, "jointeam", false);
			}
		}
		if (g_allowTeamCmd[id] || LiveTeamCommandAllowed(id))
		{
			if (is_user_alive(id) && g_playerLiveEntry[id] < 0 && (equali(cmd, "spectate") || (equali(cmd, "jointeam") && equal(arg, "6"))))
			{
				QuietRemoveFromRound(id);
			}
			return PLUGIN_CONTINUE;
		}
		return PLUGIN_HANDLED;
	}
	if (g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] Team changes are unavailable during the map-change countdown.");
		return PLUGIN_HANDLED;
	}
	if (is_user_alive(id) && (equali(cmd, "spectate") || (equali(cmd, "jointeam") && equal(arg, "6"))))
	{
		QuietRemoveFromRound(id);
	}
	if (IsPreMatch())
	{
		remove_task(TASK_SYNC_TEAM_BASE + id);
		set_task(0.25, "SyncPlayerTeamAfterJoin", TASK_SYNC_TEAM_BASE + id);
	}
	return PLUGIN_CONTINUE;
}

public SyncPlayerTeamAfterJoin(taskid)
{
	new id = taskid - TASK_SYNC_TEAM_BASE;
	if (is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id) && IsPreMatch())
	{
		SyncMatchTeamFromCurrentSide(id, true);
		ShowWarmupHud();
	}
}

stock RegisterWarmupTeam(id, CsTeams:side, identity, bool:announce, bool:deferReady)
{
	new previousIdentity = g_rosterTeam[id];
	g_rosterTeam[id] = identity;
	g_ready[id] = false;
	if (identity == TEAM_NONE)
	{
		g_rosterAuth[id][0] = 0;
		if (announce && previousIdentity != TEAM_NONE)
		{
			client_print(id, print_chat, "[MM] Join CT or T to register for the match.");
		}
	}
	else
	{
		StoreStableAuth(id);
		if (announce)
		{
			new identityName[8], sideName[8];
			GetTeamName(identity, identityName, charsmax(identityName));
			GetSideName(side, sideName, charsmax(sideName));
			client_print(id, print_chat, "[MM] Registered as Match Team %s (%s). Type rdy when ready.", identityName, sideName);
		}
	}
	if (deferReady)
	{
		remove_task(TASK_READY_CHECK);
		set_task(0.1, "DeferredReadyCheck", TASK_READY_CHECK);
	}
	else if (IsPreMatch())
	{
		CheckReadyCount();
	}
}

public OnTeamInfo(msgid, dest, target)
{
	if (g_internalTeamChange)
	{
		return PLUGIN_CONTINUE;
	}
	new id = get_msg_arg_int(1);
	if (id < 1 || id > get_maxplayers() || !is_user_connected(id) || is_user_hltv(id))
	{
		return PLUGIN_CONTINUE;
	}
	new team[16];
	get_msg_arg_string(2, team, charsmax(team));
	new bool:isCt = equali(team, "CT") != 0;
	new bool:isT = equali(team, "TERRORIST") != 0;
	if (IsPreMatch() && !g_readyRestartActive && !g_mapChangePending && !is_user_alive(id) && (isCt || isT))
	{
		g_warmupRespawnTries[id] = 0;
		remove_task(TASK_WARMUP_RESPAWN_BASE + id);
		set_task(1.0, "WarmupLateJoinSpawn", TASK_WARMUP_RESPAWN_BASE + id, "", 0, "b");
	}
	if (g_rosterRestorePending[id] && IsPreMatch())
	{
		remove_task(TASK_ROSTER_RETRY_BASE + id);
		set_task(0.5, "RetryRestoredSide", TASK_ROSTER_RETRY_BASE + id);
		return PLUGIN_CONTINUE;
	}
	if (IsPreMatch() || g_phase == PH_POSTMATCH)
	{
		new CsTeams:side = isCt ? CS_TEAM_CT : (isT ? CS_TEAM_T : CS_TEAM_SPECTATOR);
		new identity = (isCt || isT) ? IdentityForSide(side) : TEAM_NONE;
		if (identity != g_rosterTeam[id])
		{
			LogMatch("TeamInfo registration userid=%d side=%s identity=%d phase=%d", get_user_userid(id), team, identity, g_phase);
			RegisterWarmupTeam(id, side, identity, true, true);
		}
		return PLUGIN_CONTINUE;
	}
	if (!IsLivePhase())
	{
		return PLUGIN_CONTINUE;
	}
	if (g_playerLiveEntry[id] >= 0 && g_rosterTeam[id] != TEAM_NONE)
	{
		new CsTeams:wanted = SideForIdentity(g_rosterTeam[id]);
		if ((isCt && wanted != CS_TEAM_CT) || (isT && wanted != CS_TEAM_T) || equali(team, "SPECTATOR"))
		{
			ScheduleLiveTeamCheck(id);
		}
	}
	else if ((isCt || isT) && !g_internalTeamChange && !(is_user_bot(id) && task_exists(TASK_BOT_FILL_BASE + id)))
	{
		ScheduleLiveTeamCheck(id);
	}
	return PLUGIN_CONTINUE;
}

public DeferredReadyCheck(taskid)
{
	if (IsPreMatch())
	{
		CheckReadyCount();
	}
	if (IsPreMatch())
	{
		ShowWarmupHud();
	}
}

stock SyncWarmupTeams()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsMatchClient(id))
		{
			SyncMatchTeamFromCurrentSide(id, !is_user_bot(id));
		}
	}
}

stock SyncMatchTeamFromCurrentSide(id, bool:announce)
{
	if (!IsMatchClient(id) || (!IsPreMatch() && g_phase != PH_POSTMATCH) || g_rosterRestorePending[id])
	{
		return;
	}
	new CsTeams:side = cs_get_user_team(id);
	new identity = (side == CS_TEAM_CT || side == CS_TEAM_T) ? IdentityForSide(side) : TEAM_NONE;
	if (identity == g_rosterTeam[id])
	{
		if (identity != TEAM_NONE && !g_rosterAuth[id][0])
		{
			StoreStableAuth(id);
		}
		return;
	}
	LogMatch("team sync userid=%d side=%d identity=%d previous=%d phase=%d", get_user_userid(id), side, identity, g_rosterTeam[id], g_phase);
	RegisterWarmupTeam(id, side, identity, announce, false);
}

public CmdChooseTeam(id)
{
	if (g_allowTeamCmd[id])
	{
		return PLUGIN_CONTINUE;
	}
	if (IsLivePhase() && !is_user_hltv(id) && g_playerLiveEntry[id] >= 0)
	{
		client_print(id, print_chat, "[MM] Live match: you play on your side and cannot change teams.");
		return PLUGIN_HANDLED;
	}
	if (g_mapChangePending && !is_user_hltv(id))
	{
		client_print(id, print_chat, "[MM] Team changes are unavailable during the map-change countdown.");
		return PLUGIN_HANDLED;
	}
	if (IsPreMatch() && !is_user_hltv(id) && !is_user_bot(id))
	{
		remove_task(TASK_SYNC_TEAM_BASE + id);
		set_task(0.25, "SyncPlayerTeamAfterJoin", TASK_SYNC_TEAM_BASE + id);
	}
	return PLUGIN_CONTINUE;
}
