#if defined _mm_hud_included
	#endinput
#endif
#define _mm_hud_included

// ---- Shared HUD delivery, warmup HUD, live score HUD, scoreboard, damage report, and demos ----

stock SendHumanHud(target, const text[], bool:includeHltv = false)
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if ((!target || id == target) && is_user_connected(id) && !is_user_bot(id) && (includeHltv || !is_user_hltv(id)))
		{
			show_hudmessage(id, "%s", text);
		}
	}
}

stock FormatPovScore(id, bool:fallbackSide, const suffix[], out[], len)
{
	new identity = g_rosterTeam[id];
	if (identity == TEAM_NONE && g_playerLiveEntry[id] >= 0)
	{
		identity = g_liveRosterTeam[g_playerLiveEntry[id]];
	}
	if (identity == TEAM_NONE && fallbackSide)
	{
		new CsTeams:side = cs_get_user_team(id);
		if (side == CS_TEAM_CT || side == CS_TEAM_T)
		{
			identity = IdentityForSide(side);
		}
	}
	if (identity == TEAM_A || identity == TEAM_B)
	{
		new own = (identity == TEAM_A) ? g_matchScoreA : g_matchScoreB;
		new other = (identity == TEAM_A) ? g_matchScoreB : g_matchScoreA;
		formatex(out, len, "YOUR TEAM   %d : %d   ENEMY TEAM%s", own, other, suffix);
	}
	else
	{
		formatex(out, len, "TEAM A   %d : %d   TEAM B%s", g_matchScoreA, g_matchScoreB, suffix);
	}
}

stock ShowTeamScoreHud(target, const header[], const footer[], Float:hold, Float:fadeIn, Float:fadeOut, bool:includeHltv = false)
{
	new scoreLine[96], text[192];
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if ((!target || id == target) && is_user_connected(id) && !is_user_bot(id) && (includeHltv || !is_user_hltv(id)))
		{
			FormatPovScore(id, false, "", scoreLine, charsmax(scoreLine));
			formatex(text, charsmax(text), "%s^n^n%s%s", header, scoreLine, footer);
			set_hudmessage(255, 255, 255, -1.0, 0.28, 0, 0.0, hold, fadeIn, fadeOut, HUD_CH_CENTER);
			show_hudmessage(id, "%s", text);
		}
	}
}

stock HudSend(channel, r, g, b, Float:x, Float:y, const text[])
{
	// Renewed every HUD_REFRESH s with a matching display time (see HUD rule).
	new Float:now = get_gametime();
	new Float:age = now - g_hudSentAt[channel];
	new bool:due = (g_hudSentAt[channel] <= 0.0 || age < 0.0 || age >= HUD_REFRESH - 0.5);
	if (due)
	{
		g_hudSentAt[channel] = now;
		age = 0.0;
	}
	new Float:hold = HUD_REFRESH + 0.1 - age;
	if (hold < 0.2)
	{
		return;
	}
	set_hudmessage(r, g, b, x, y, 0, 0.0, hold, 0.0, 0.0, channel);
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if ((due || g_hudForce[id]) && is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id))
		{
			show_hudmessage(id, "%s", text);
		}
	}
}

stock HudInvalidate(channel)
{
	g_hudSentAt[channel] = 0.0;
}

stock ClearHudChannel(channel, Float:x, Float:y)
{
	g_hudSentAt[channel] = 0.0;
	set_hudmessage(255, 255, 255, x, y, 0, 0.0, 0.1, 0.0, 0.0, channel);
	SendHumanHud(0, " ");
}

stock ClearWarmupRosterHudMessages()
{
	ClearHudChannel(HUD_CH_READY, 0.72, 0.50);
	ClearHudChannel(HUD_CH_NOTREADY, 0.44, 0.50);
}

stock ClearWarmupHudMessages()
{
	ClearHudChannel(HUD_CH_MAIN, 0.02, 0.28);
	ClearWarmupRosterHudMessages();
}

stock ShowVersionHud(target, Float:hold)
{
	new text[96];
	// x = 1.0 triggers GoldSrc's per-line right-edge clamp (ScreenWidth - lineWidth),
	// right-aligning both lines cleanly across all resolutions and fonts.
	formatex(text, charsmax(text), "%s v%s  ^n%s  ", PLUGIN_NAME, PLUGIN_VERSION, PLUGIN_AUTHOR);
	set_hudmessage(140, 140, 140, 1.0, 0.85, 0, 0.0, hold, 0.0, 0.0, HUD_CH_READY);
	SendHumanHud(target, text);
}

public WarmupHud()
{
	if (IsPreMatch() || g_readyRestartActive)
	{
		if (IsPreMatch() && !g_readyRestartActive && get_cvar_num("mm_ready_hud") != 1 && ++g_statusLinePulse >= 3)
		{
			g_statusLinePulse = 0;
			WarmupStatusHud();
		}
		if (VersionHudAllowed() && ++g_versionPulse >= 3)
		{
			g_versionPulse = 0;
			g_versionSentAt = get_gametime();
			ShowVersionHud(0, HUD_REFRESH + 0.1);
		}
		if (IsPreMatch() && get_cvar_num("mm_ready_scoreboard") == 1 && ++g_scoreAttribPulse >= 2)
		{
			g_scoreAttribPulse = 0;
			SendScoreAttribAll();
		}
		if (IsPreMatch() && !g_readyRestartActive && !g_knifeVoteActive && !g_mapChangePending && get_cvar_num("mm_ready_hud") != 1 && ++g_readyFlashPulse >= 20)
		{
			// Every 20 s: show who is (not) ready for 8 s, dimmed, at the right edge.
			g_readyFlashPulse = 0;
			HudInvalidate(HUD_CH_READY);
			HudInvalidate(HUD_CH_NOTREADY);
			g_readyFlashActive = true;
			WarmupRosterHud(true);
			remove_task(TASK_READY_FLASH_END);
			set_task(9.5, "WarmupReadyFlashEnd", TASK_READY_FLASH_END);
		}
		g_warmupHudPulseCount++;
		if (g_warmupHudPulseCount >= 300)
		{
			DebugMatch("warmup HUD repeating task active phase=%d", g_phase);
			g_warmupHudPulseCount = 0;
		}
	}
	ShowWarmupHud();
}

stock ShowWarmupHud()
{
	if (!IsPreMatch() && !g_readyRestartActive)
	{
		return;
	}
	if (IsPreMatch())
	{
		SyncWarmupTeams();
		g_rosterHudCleared = false;
	}
	new text[256];
	if (g_readyRestartActive)
	{
		if (!g_rosterHudCleared)
		{
			ClearWarmupRosterHudMessages();
			ClearHudChannel(HUD_CH_CENTER, 0.02, 0.245);
			g_rosterHudCleared = true;
		}
		new title[32];
		copy(title, charsmax(title), g_readyRestartPhase == PH_KNIFE ? "KNIFE ROUND STARTING" : "MATCH STARTING");
		if (g_readyRestartStage == 0)
		{
			formatex(text, charsmax(text), "%s^n%s IN 2 SECONDS", title, g_readyRestartPhase == PH_KNIFE ? "ROUND RESTART" : "FIRST RESTART");
		}
		else if (g_readyRestartPhase == PH_KNIFE)
		{
			formatex(text, charsmax(text), "%s^nROUND RESTART", title);
		}
		else
		{
			formatex(text, charsmax(text), "%s^nROUND RESTART %d OF 3", title, g_readyRestartStage);
		}
	}
	else
	{
		formatex(text, charsmax(text), "WARMUP^n* 'rdy' to ready up^n* 'votemap' to change map^n* 'mode' to change game mode^n* 'mr' to change MR12/MR15%s",
			!g_yapbLoaded ? "" : (g_botTestCvar ? "^n* 'bots' to remove bots" : "^n* 'bots' to add bots"));
	}
	if (g_knifeVoteActive)
	{
		// The knife vote menu is drawn on the left: keep the left HUD text out of its way.
		copy(text, charsmax(text), " ");
	}
	if (!(g_readyRestartActive && get_gametime() < g_restartHudQuietUntil))
	{
		HudSend(HUD_CH_MAIN, 255, 255, 255, 0.02, 0.28, text);
	}
	if (IsPreMatch() && !g_knifeVoteActive)
	{
		WarmupModeHud();
	}
	if (IsPreMatch() && get_cvar_num("mm_ready_hud") == 1)
	{
		WarmupRosterHud();
	}
	arrayset(g_hudForce, false, sizeof g_hudForce);
}

stock WarmupModeHud()
{
	new text[96];
	new mr = HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
	if (g_pendingMode > 0)
	{
		formatex(text, charsmax(text), "CURRENT MODE: %dv%d (MR%d)     NEXT MATCH: %dv%d", g_mode, g_mode, mr, g_pendingMode, g_pendingMode);
	}
	else
	{
		formatex(text, charsmax(text), "CURRENT MODE: %dv%d (MR%d)", g_mode, g_mode, mr);
	}
	HudSend(HUD_CH_CENTER, 255, 200, 0, 0.02, 0.245, text);
}

stock WarmupStatusHud()
{
	if (g_readyFlashActive)
	{
		return;
	}
	new ctReady, tReady;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!IsMatchClient(id) || !g_ready[id] || g_rosterTeam[id] == TEAM_NONE)
		{
			continue;
		}
		new CsTeams:side = cs_get_user_team(id);
		if (side == CS_TEAM_CT) ctReady++;
		else if (side == CS_TEAM_T) tReady++;
	}
	new text[128];
	formatex(text, charsmax(text), "[MM] Warmup: Choose team, 'rdy' in chat - Ready: T %d/%d, CT %d/%d", tReady, g_mode, ctReady, g_mode);
	set_hudmessage(170, 170, 170, 0.02, 0.76, 0, 0.0, 3.1, 0.0, 0.0, HUD_CH_NOTREADY);
	SendHumanHud(0, text);
}

stock WarmupRosterHud(bool:subtle = false)
{
	if (!IsPreMatch())
	{
		return;
	}
	new readyList[768], notReadyList[768], playerName[MAX_PLAYER_NAME], status[32];
	copy(readyList, charsmax(readyList), subtle ? "READY" : "PLAYERS / READY");
	copy(notReadyList, charsmax(notReadyList), "NOT READY");
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id))
		{
			continue;
		}
		get_user_name(id, playerName, charsmax(playerName));
		if (g_rosterTeam[id] != TEAM_NONE && g_ready[id])
		{
			AppendPlayerStatus(readyList, charsmax(readyList), playerName, "READY");
		}
		else
		{
			if (subtle)
			{
				copy(status, charsmax(status), g_rosterTeam[id] == TEAM_NONE ? "NO TEAM" : "NOT READY");
			}
			else
			{
				copy(status, charsmax(status), g_rosterTeam[id] == TEAM_NONE ? "NOT READY - JOIN CT/T" : "NOT READY");
			}
			AppendPlayerStatus(notReadyList, charsmax(notReadyList), playerName, status);
		}
	}
	if (subtle)
	{
		for (new p = 1; p <= get_maxplayers(); p++)
		{
			if (is_user_connected(p) && !is_user_hltv(p) && !is_user_bot(p))
			{
				set_hudmessage(70, 150, 70, 0.78, 0.30, 0, 0.0, 8.0, 0.3, 1.0, HUD_CH_READY);
				show_hudmessage(p, "%s", readyList);
				set_hudmessage(160, 70, 70, 0.78, 0.48, 0, 0.0, 8.0, 0.3, 1.0, HUD_CH_NOTREADY);
				show_hudmessage(p, "%s", notReadyList);
			}
		}
		return;
	}
	HudSend(HUD_CH_READY, 0, 255, 0, 0.72, 0.50, readyList);
	HudSend(HUD_CH_NOTREADY, 255, 0, 0, 0.44, 0.50, notReadyList);
}

public WarmupReadyFlashEnd(taskid)
{
	g_readyFlashActive = false;
}

stock AppendPlayerStatus(destination[], maxLength, const playerName[], const status[])
{
	new line[72];
	if (destination[0])
	{
		add(destination, maxLength, "^n");
	}
	formatex(line, charsmax(line), "%s / %s", playerName, status);
	add(destination, maxLength, line);
}

public RefreshWarmupHudForPlayer(taskid)
{
	new id = taskid - TASK_JOIN_HUD_BASE;
	g_hudForce[id] = true;
	if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id) || (!IsPreMatch() && !g_readyRestartActive))
	{
		return;
	}
	if (IsPreMatch())
	{
		SyncWarmupTeams();
		client_print(id, print_chat, "[MM] Warmup %dv%d: join CT or T, then type rdy. Map voting with votemap is optional.", g_mode, g_mode);
	}
	ShowWarmupHud();
}

public RefreshWarmupHudAfterReset(taskid)
{
	new id = taskid - TASK_RESET_HUD_BASE;
	g_hudForce[id] = true;
	if (is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id) && (IsPreMatch() || g_readyRestartActive))
	{
		if (IsPreMatch())
		{
			SyncMatchTeamFromCurrentSide(id, false);
		}
		ShowWarmupHud();
		new Float:rest = HUD_REFRESH + 0.1 - (get_gametime() - g_versionSentAt);
		if (VersionHudAllowed() && rest > 0.3)
		{
			ShowVersionHud(id, rest);
		}
	}
}

stock ShowMatchLiveHud()
{
	HudInvalidate(HUD_CH_CENTER);
	// Channel 3 is left alone: it carries the score line during the match.
	ClearHudChannel(HUD_CH_MAIN, 0.02, 0.28);
	ClearHudChannel(HUD_CH_READY, 0.72, 0.50);
	set_hudmessage(255, 255, 255, -1.0, 0.30, 0, 0.0, 4.0, 0.3, 1.0, HUD_CH_CENTER);
	SendHumanHud(0, g_phase == PH_KNIFE ? "KNIFE ROUND - LIVE^nKnives only, the winner picks the side" : "GAME LIVE");
	remove_task(TASK_CENTER_HUD_CLEAR);
	set_task(5.2, "ClearCenterHud", TASK_CENTER_HUD_CLEAR);
	UpdateScoreHudAll();
}

public ClearCenterHud(taskid)
{
	ClearHudChannel(HUD_CH_CENTER, -1.0, 0.30);
}

// ---- Live score line, scoreboard, and round start info ----

stock UpdateScoreHud(id)
{
	if (!is_user_connected(id) || is_user_bot(id) || !ScoreHudPhase())
	{
		return;
	}
	new text[96], suffix[24];
	suffix[0] = 0;
	if (g_phase == PH_OVERTIME || (g_phase == PH_TIMEOUT && g_timeoutBeforePhase == PH_OVERTIME))
	{
		formatex(suffix, charsmax(suffix), "   (OT %d)", g_otNumber);
	}
	FormatPovScore(id, true, suffix, text, charsmax(text));
	new scoreHold = max(5, MatchFreezeSeconds());
	set_hudmessage(255, 255, 255, -1.0, 0.02, 0, 0.0, float(scoreHold), 0.3, 1.0, HUD_CH_SCORE);
	show_hudmessage(id, "%s", text);
}

stock UpdateScoreHudAll()
{
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		UpdateScoreHud(id);
	}
}

public RoundStartScoreTask(taskid)
{
	UpdateScoreHudAll();
}

// The game keeps its own per-SIDE win counters; rewrite every TeamScore so it matches after side switches.
public OnTeamScoreMsg(msgid, dest, target)
{
	if ((!IsLivePhase() && g_phase != PH_POSTMATCH) || get_msg_args() < 2)
	{
		return PLUGIN_CONTINUE;
	}
	new team[16];
	get_msg_arg_string(1, team, charsmax(team));
	new ctScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreA : g_matchScoreB;
	new tScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreB : g_matchScoreA;
	if (equali(team, "CT"))
	{
		set_msg_arg_int(2, ARG_SHORT, ctScore);
	}
	else if (equali(team, "TERRORIST"))
	{
		set_msg_arg_int(2, ARG_SHORT, tScore);
	}
	return PLUGIN_CONTINUE;
}

stock SendTeamScores()
{
	if (!g_msgTeamScore)
	{
		return;
	}
	new tScore = (g_teamASide == CS_TEAM_T) ? g_matchScoreA : g_matchScoreB;
	new ctScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreA : g_matchScoreB;
	message_begin(MSG_ALL, g_msgTeamScore);
	write_string("TERRORIST");
	write_short(tScore);
	message_end();
	message_begin(MSG_ALL, g_msgTeamScore);
	write_string("CT");
	write_short(ctScore);
	message_end();
}

stock AnnounceScore()
{
	new ctScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreA : g_matchScoreB;
	new tScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreB : g_matchScoreA;
	if (g_phase == PH_OVERTIME)
	{
		client_print(0, print_chat, "[MM] OT %d Round %d: CT [%d:%d] T", g_otNumber, g_otBlockRounds, ctScore, tScore);
	}
	else
	{
		client_print(0, print_chat, "[MM] Match round %d: CT [%d:%d] T", g_matchRounds, ctScore, tScore);
	}
}

public OnScoreAttrib(msgid, dest, target)
{
	if (!ReadyScoreboardActive())
	{
		return PLUGIN_CONTINUE;
	}
	new id = get_msg_arg_int(1);
	if (id < 1 || id > MAX_PLAYERS)
	{
		return PLUGIN_CONTINUE;
	}
	new flags = get_msg_arg_int(2) & 1;
	if (g_ready[id] && g_rosterTeam[id] != TEAM_NONE)
	{
		flags |= 4;
	}
	set_msg_arg_int(2, ARG_BYTE, flags);
	return PLUGIN_CONTINUE;
}

stock SendScoreAttribAll()
{
	new msg = get_user_msgid("ScoreAttrib");
	if (msg <= 0)
	{
		return;
	}
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			continue;
		}
		new flags = is_user_alive(id) ? 0 : 1;
		if (ReadyScoreboardActive())
		{
			if (g_ready[id] && g_rosterTeam[id] != TEAM_NONE)
			{
				flags |= 4;
			}
		}
		else if (is_user_alive(id) && user_has_weapon(id, CSW_C4))
		{
			flags |= 2;
		}
		message_begin(MSG_ALL, msg);
		write_byte(id);
		write_byte(flags);
		message_end();
	}
}

// The VGUI team menu only shows the "Spectate" button if the client got AllowSpec = 1 from the server.
public OnAllowSpec(msgid, dest, target)
{
	set_msg_arg_int(1, ARG_BYTE, get_cvar_num("allow_spectators") ? 1 : 0);
	return PLUGIN_CONTINUE;
}

public SendAllowSpecTask(taskid)
{
	new id = taskid - TASK_ALLOWSPEC_BASE;
	new msg = get_user_msgid("AllowSpec");
	if (msg > 0 && is_user_connected(id) && !is_user_bot(id))
	{
		message_begin(MSG_ONE, msg, _, id);
		write_byte(get_cvar_num("allow_spectators") ? 1 : 0);
		message_end();
	}
}

stock AnnounceRoundStartInfo()
{
	new ctScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreA : g_matchScoreB;
	new tScore = (g_teamASide == CS_TEAM_CT) ? g_matchScoreB : g_matchScoreA;
	new text[160];
	if (g_phase == PH_OVERTIME)
	{
		formatex(text, charsmax(text), "[MM] OT %d - round %d of 6 | CT %d : %d T", g_otNumber, g_otBlockRounds + 1, ctScore, tScore);
	}
	else
	{
		formatex(text, charsmax(text), "[MM] Round %d | CT %d : %d T", g_matchRounds + 1, ctScore, tScore);
	}
	client_print(0, print_chat, "%s", text);
	client_print(0, print_chat, "[MM] Type 'cancel' to abort the match | 'timeout' for a tactical pause (A %d, B %d left) | 'votekick' to remove teammates.",
		g_timeoutsPerTeam - g_timeoutUsedA, g_timeoutsPerTeam - g_timeoutUsedB);
}

public RoundStartInfoTask(taskid)
{
	if ((g_phase == PH_MATCH || g_phase == PH_OVERTIME) && !g_readyRestartActive && !g_switchActive)
	{
		AnnounceRoundStartInfo();
		if (g_damageReportPending)
		{
			ShowDamageSummary();
		}
	}
}
