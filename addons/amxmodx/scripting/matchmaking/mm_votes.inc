#if defined _mm_votes_included
	#endinput
#endif
#define _mm_votes_included

// ---- Shared vote helpers, chat voting, prompt routing, and knife-round vote ----

stock bool:VoteCallAllowed(id)
{
	new Float:cooldown = get_cvar_float("mm_vote_cooldown");
	new Float:since = get_gametime() - g_lastVoteCallAt[id];
	if (g_lastVoteCallAt[id] > 0.0 && since < cooldown)
	{
		client_print(id, print_chat, "[MM] Vote spam protection: you can call the next vote in %d s.", floatround(cooldown - since, floatround_ceil));
		return false;
	}
	return true;
}

stock VoteFailedPenalty()
{
	new id = g_voteCallerId;
	if (id >= 1 && id <= MAX_PLAYERS && is_user_connected(id))
	{
		g_lastVoteCallAt[id] = get_gametime();
	}
}

stock SetVoteCaller(id, const what[])
{
	g_voteCallerId = id;
	copy(g_voteCaller, charsmax(g_voteCaller), g_cachedName[id]);
	client_print(0, print_chat, "[MM] %s vote called by %s.", what, g_cachedName[id]);
	LogMatch("%s vote called by %s", what, g_cachedName[id]);
}

stock ShowYesNoMenu(id, const title[], const handler[], const yesLabel[] = "Yes", const noLabel[] = "No")
{
	new menu = menu_create(title, handler);
	menu_additem(menu, yesLabel, "1");
	menu_additem(menu, noLabel, "2");
	menu_display(id, menu, 0);
}

stock ReadMenuChoice(menu, item)
{
	new info[8], label[4], access, callback;
	menu_item_getinfo(menu, item, access, info, charsmax(info), label, charsmax(label), callback);
	return str_to_num(info);
}

stock bool:IsMapVoter(id)
{
	if (!is_user_connected(id) || is_user_hltv(id) || is_user_bot(id))
	{
		return false;
	}
	new CsTeams:side = cs_get_user_team(id);
	return side == CS_TEAM_T || side == CS_TEAM_CT;
}

stock bool:IsBotVoter(id)
{
	return IsMapVoter(id);
}

stock bool:IsKickVoter(id)
{
	if (!g_kickVoteActive || !is_user_connected(id) || is_user_bot(id) || is_user_hltv(id) || id == g_kickTarget)
	{
		return false;
	}
	new e = g_playerLiveEntry[id];
	return e >= 0 && g_liveRosterTeam[e] == g_kickVoteTeam;
}

stock bool:IsEligibleVoter(id, scope)
{
	switch (scope)
	{
		case VOTER_MAP: return IsMapVoter(id);
		case VOTER_SIDE_HUMAN: return is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id) && g_rosterTeam[id] == g_knifeWinner;
		case VOTER_SIDE_ALL: return is_user_connected(id) && g_rosterTeam[id] == g_knifeWinner;
		case VOTER_TIMEOUT: return is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id) && g_rosterTeam[id] == g_timeoutVoteTeam;
		case VOTER_ROSTER: return is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id) && g_rosterTeam[id] != TEAM_NONE;
		case VOTER_KICK: return IsKickVoter(id);
	}
	return false;
}

stock CountVoteArray(const votes[], scope, &total, &yes, &no)
{
	total = 0;
	yes = 0;
	no = 0;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsEligibleVoter(id, scope))
		{
			total++;
			if (votes[id] == 1) yes++;
			else if (votes[id] == 2) no++;
		}
	}
}

stock bool:AllVotersVoted(const votes[], scope, bool:requireNonEmpty = false)
{
	new total;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsEligibleVoter(id, scope))
		{
			total++;
			if (votes[id] == 0)
			{
				return false;
			}
		}
	}
	return requireNonEmpty ? (total > 0) : true;
}

stock CheckActiveVoteCompletion()
{
	if (g_modeVoteActive && AllVotersVoted(g_modeVote, VOTER_MAP, true))
	{
		FinishModeVote();
	}
	if (g_mrVoteActive && AllVotersVoted(g_mrVote, VOTER_MAP, true))
	{
		FinishMrVote();
	}
	if (g_mapVoteActive && AllVotersVoted(g_mapVote, VOTER_MAP, true))
	{
		FinishMapVote();
	}
	if (g_sideVoteActive && AllVotersVoted(g_sideVote, VOTER_SIDE_HUMAN))
	{
		FinishSideVote();
	}
	if (g_timeoutVoteActive && AllVotersVoted(g_timeoutVote, VOTER_TIMEOUT))
	{
		FinishTimeoutVote();
	}
	if (g_cancelVoteActive && AllVotersVoted(g_cancelVote, VOTER_ROSTER))
	{
		FinishCancelVote();
	}
	if (g_knifeVoteActive && AllVotersVoted(g_knifeVote, VOTER_ROSTER))
	{
		FinishKnifeVote();
	}
	if (g_botVoteActive && AllVotersVoted(g_botVote, VOTER_MAP))
	{
		FinishBotVote();
	}
	if (g_kickVoteActive && AllVotersVoted(g_kickVote, VOTER_KICK))
	{
		FinishKickVote();
	}
}

stock OpenCurrentVote(id, bool:quiet = false)
{
	if (g_modeVoteActive)
	{
		ShowModeMenu(id);
	}
	else if (g_mrVoteActive)
	{
		ShowMrMenu(id);
	}
	else if (g_mapVoteActive)
	{
		ShowMapMenu(id);
	}
	else if (g_sideVoteActive && g_rosterTeam[id] == g_knifeWinner)
	{
		ShowSideMenu(id);
	}
	else if (g_timeoutVoteActive && g_rosterTeam[id] == g_timeoutVoteTeam)
	{
		ShowTimeoutMenu(id);
	}
	else if (g_cancelVoteActive && g_rosterTeam[id] != TEAM_NONE)
	{
		ShowCancelVoteMenu(id);
	}
	else if (g_knifeVoteActive && g_rosterTeam[id] != TEAM_NONE && g_knifeVote[id] == 0)
	{
		ShowKnifeVoteMenu(id);
	}
	else if (g_botVoteActive)
	{
		ShowBotVoteMenu(id);
	}
	else if (g_kickVoteActive && IsKickVoter(id))
	{
		ShowKickVoteMenu(id);
	}
	else if (!quiet)
	{
		client_print(id, print_chat, "[MM] You are not eligible for an open vote.");
	}
}

public PromptActiveVote(taskid)
{
	new id = taskid - TASK_PROMPT_VOTES_BASE;
	if (is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id))
	{
		OpenCurrentVote(id, true);
	}
}

// Optional chat-number voting fallback (for HL 1.0.x.x clients or players preferring chat).
stock bool:ChatVote(id, n)
{
	if (g_modeVoteActive && IsMapVoter(id))
	{
		if (n < 0 || n > 5)
		{
			return false;
		}
		g_modeVote[id] = n ? n : -1;
		if (n)
		{
			client_print(0, print_chat, "[MM] %s voted %dv%d.", g_cachedName[id], n, n);
		}
		else
		{
			client_print(0, print_chat, "[MM] %s abstained from the mode vote.", g_cachedName[id]);
		}
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_mrVoteActive && IsMapVoter(id))
	{
		if (n < 0 || n > 2)
		{
			return false;
		}
		g_mrVote[id] = n ? n : -1;
		if (n == 1)
		{
			client_print(0, print_chat, "[MM] %s voted MR12 (24 rounds).", g_cachedName[id]);
		}
		else if (n == 2)
		{
			client_print(0, print_chat, "[MM] %s voted MR15 (30 rounds).", g_cachedName[id]);
		}
		else
		{
			client_print(0, print_chat, "[MM] %s abstained from the match length vote.", g_cachedName[id]);
		}
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_mapVoteActive && IsMapVoter(id))
	{
		if (n == 0)
		{
			MapVoteMenuHandler(id, 9);
			return true;
		}
		if (n > g_mapVoteChoiceCount)
		{
			return false;
		}
		new mapIndex = g_mapVoteChoices[n - 1];
		g_mapVote[id] = mapIndex + 1;
		client_print(0, print_chat, "[MM] %s voted for %s.", g_cachedName[id], g_maps[mapIndex]);
		CheckActiveVoteCompletion();
		return true;
	}
	if (n != 1 && n != 2)
	{
		return false;
	}
	if (g_sideVoteActive && g_rosterTeam[id] == g_knifeWinner)
	{
		g_sideVote[id] = n;
		client_print(0, print_chat, "[MM] %s voted to %s sides.", g_cachedName[id], n == 2 ? "switch" : "keep");
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_timeoutVoteActive && g_rosterTeam[id] == g_timeoutVoteTeam && g_timeoutVote[id] == 0)
	{
		g_timeoutVote[id] = n;
		client_print(0, print_chat, "[MM] %s voted %s on the timeout.", g_cachedName[id], n == 1 ? "YES" : "NO");
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_cancelVoteActive && g_rosterTeam[id] != TEAM_NONE)
	{
		g_cancelVote[id] = n;
		client_print(0, print_chat, "[MM] %s voted %s on cancelling the match.", g_cachedName[id], n == 1 ? "YES" : "NO");
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_knifeVoteActive && g_rosterTeam[id] != TEAM_NONE)
	{
		KnifeVoteMenuKey(id, n - 1);
		return true;
	}
	if (g_botVoteActive && IsBotVoter(id))
	{
		g_botVote[id] = n;
		client_print(0, print_chat, "[MM] %s voted %s.", g_cachedName[id], n == 1 ? "YES" : "NO");
		CheckActiveVoteCompletion();
		return true;
	}
	if (g_kickVoteActive && IsKickVoter(id))
	{
		g_kickVote[id] = n;
		client_print(0, print_chat, "[MM] %s voted %s on removing %s.", g_cachedName[id], n == 1 ? "YES" : "NO", g_kickTargetName);
		CheckActiveVoteCompletion();
		return true;
	}
	return false;
}

stock bool:ChatVoteYesNo(id, bool:yes)
{
	if (g_modeVoteActive || g_mrVoteActive || g_mapVoteActive || g_sideVoteActive)
	{
		return false;
	}
	if (g_knifeVoteActive)
	{
		return ChatVote(id, yes ? 2 : 1);
	}
	return ChatVote(id, yes ? 1 : 2);
}

// ---- Knife-round vote: runs after everyone is ready and BEFORE any restart. Default is NO. ----

stock StartKnifeVote()
{
	if (g_knifeVoteActive)
	{
		return;
	}
	g_knifeVoteActive = true;
	g_knifeVoteSeconds = KNIFE_VOTE_SECONDS;
	arrayset(g_knifeVote, 0, sizeof g_knifeVote);
	remove_task(TASK_READY_TIMEOUT);
	g_readyTimerActive = false;
	client_print(0, print_chat, "[MM] Everyone is ready. Vote now: KNIFE ROUND? (%d seconds, no vote = NO). Type /vote to reopen the menu.", KNIFE_VOTE_SECONDS);
	LogMatch("knife vote opened mode=%d seconds=%d", g_mode, KNIFE_VOTE_SECONDS);
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsEligibleVoter(id, VOTER_ROSTER))
		{
			ShowKnifeVoteMenu(id);
		}
	}
	ShowKnifeVoteHud();
	remove_task(TASK_KNIFE_VOTE);
	set_task(1.0, "KnifeVoteTick", TASK_KNIFE_VOTE, "", 0, "b");
}

stock ShowKnifeVoteMenu(id)
{
	if (!g_knifeVoteActive || !IsEligibleVoter(id, VOTER_ROSTER))
	{
		return;
	}
	new body[256];
	formatex(body, charsmax(body), "^n^n^n^n^n^nKNIFE ROUND?^n^n1. No - start the match directly^n2. Yes - knife round decides the sides^n^nNo vote = NO");
	show_menu(id, MENU_KEY_1 | MENU_KEY_2, body, g_knifeVoteSeconds > 0 ? g_knifeVoteSeconds : 1, "Knife Round Vote");
}

public KnifeVoteMenuKey(id, key)
{
	if (!g_knifeVoteActive || g_rosterTeam[id] == TEAM_NONE || !is_user_connected(id))
	{
		return PLUGIN_HANDLED;
	}
	// key 0 = "1. No", key 1 = "2. Yes"
	g_knifeVote[id] = (key == 1) ? 1 : 2;
	client_print(0, print_chat, "[MM] %s voted %s on the knife round.", g_cachedName[id], g_knifeVote[id] == 1 ? "YES" : "NO");
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

stock ShowKnifeVoteHud()
{
	HudInvalidate(HUD_CH_CENTER);
	new text[96];
	formatex(text, charsmax(text), "KNIFE ROUND?  %d SECONDS TO VOTE^n(no vote = NO)", g_knifeVoteSeconds);
	set_hudmessage(255, 200, 0, -1.0, 0.30, 0, 0.0, float(g_knifeVoteSeconds), 0.0, 0.0, HUD_CH_CENTER);
	SendHumanHud(0, text);
}

public KnifeVoteTick(taskid)
{
	if (!g_knifeVoteActive)
	{
		remove_task(TASK_KNIFE_VOTE);
		return;
	}
	g_knifeVoteSeconds--;
	if (g_knifeVoteSeconds <= 0)
	{
		FinishKnifeVote();
	}
}

stock CancelKnifeVote()
{
	if (!g_knifeVoteActive)
	{
		return;
	}
	g_knifeVoteActive = false;
	remove_task(TASK_KNIFE_VOTE);
	arrayset(g_knifeVote, 0, sizeof g_knifeVote);
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id))
		{
			show_menu(id, 0, "^n", 1);
		}
	}
}

stock FinishKnifeVote()
{
	if (!g_knifeVoteActive)
	{
		return;
	}
	new total, yes, explicitNo;
	CountVoteArray(g_knifeVote, VOTER_ROSTER, total, yes, explicitNo);
	new no = total - yes;
	CancelKnifeVote();
	ClearHudChannel(HUD_CH_CENTER, -1.0, 0.30);
	if (!IsPreMatch() || !AllReady())
	{
		client_print(0, print_chat, "[MM] Knife vote cancelled: the ready roster changed. Type rdy again.");
		LogMatch("knife vote cancelled; roster or readiness changed yes=%d no=%d", yes, no);
		return;
	}
	if (yes > no)
	{
		client_print(0, print_chat, "[MM] Knife vote: YES %d : NO %d -> KNIFE ROUND first; the winner picks the side.", yes, no);
		LogMatch("knife vote result yes=%d no=%d -> knife round", yes, no);
		StartKnifeRound();
		return;
	}
	new sideName[8];
	GetSideName(g_teamASide, sideName, charsmax(sideName));
	client_print(0, print_chat, "[MM] Knife vote: YES %d : NO %d -> NO knife round. Match starts on the current sides.", yes, no);
	LogMatch("knife vote result yes=%d no=%d -> no knife; teamA_side=%s", yes, no, sideName);
	StartMatch();
}

// ---- Chat "bots" in warmup: vote to add / remove the YaPB bots ----

stock LoadBotModeChoice()
{
	if (!g_yapbLoaded || !file_exists(BOTMODE_FILE))
	{
		return;
	}
	new f = fopen(BOTMODE_FILE, "rt");
	if (!f)
	{
		return;
	}
	new line[8];
	if (fgets(f, line, charsmax(line)))
	{
		trim(line);
		if (line[0] == '0' || line[0] == '1')
		{
			g_botTestCvar = (line[0] == '1');
		}
	}
	fclose(f);
}

stock SetBotMode(bool:enable)
{
	new f = fopen(BOTMODE_FILE, "wt");
	if (f)
	{
		fputs(f, enable ? "1^n" : "0^n");
		fclose(f);
	}
	if (enable)
	{
		g_botTestCvar = true;
		set_cvar_num("mm_yapb", 1);
		StartBotTestMode();
	}
	else
	{
		set_cvar_num("yb_quota", 0);
		g_botTestCvar = false;
		set_cvar_num("mm_yapb", 0);
		remove_task(TASK_BOT_BALANCE);
		remove_task(TASK_BOT_ROUND);
		for (new id = 1; id <= get_maxplayers(); id++)
		{
			if (is_user_connected(id) && is_user_bot(id))
			{
				g_ready[id] = false;
				g_rosterTeam[id] = TEAM_NONE;
			}
		}
		set_cvar_num("yb_difficulty", g_botDifficulty);
		if (IsPreMatch())
		{
			CheckReadyCount();
		}
	}
	LogMatch("bot mode %s by vote", enable ? "on" : "off");
}

stock StartBotVote(id)
{
	if (!g_yapbLoaded)
	{
		client_print(id, print_chat, "[MM] Bots are not available on this server.");
		return;
	}
	if (!IsBotVoter(id))
	{
		client_print(id, print_chat, "[MM] Only players on T or CT can vote on the bots.");
		return;
	}
	if (g_botVoteActive)
	{
		ShowBotVoteMenu(id);
		return;
	}
	if (!IsPreMatch() || g_readyRestartActive || g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] Bots can only be added or removed during warmup.");
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already running.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, g_botTestCvar ? "Remove-bots" : "Add-bots");
	g_botVoteActive = true;
	g_botVoteEnable = !g_botTestCvar;
	arrayset(g_botVote, 0, sizeof g_botVote);
	remove_task(TASK_BOT_VOTE);
	set_task(float(BOT_VOTE_SECONDS), "EndBotVote", TASK_BOT_VOTE);
	g_botVote[id] = 1;
	if (AllVotersVoted(g_botVote, VOTER_MAP))
	{
		FinishBotVote();
		return;
	}
	client_print(0, print_chat, "[MM] Vote to %s the bots (%d s, majority needed). Type /vote to reopen the menu.",
		g_botVoteEnable ? "ADD" : "REMOVE", BOT_VOTE_SECONDS);
	for (new p = 1; p <= get_maxplayers(); p++)
	{
		if (p != id && IsBotVoter(p))
		{
			ShowBotVoteMenu(p);
		}
	}
}

stock ShowBotVoteMenu(id)
{
	if (!g_botVoteActive || !IsBotVoter(id))
	{
		return;
	}
	new title[160];
	formatex(title, charsmax(title), "%s%s^nVote called by %s", MENU_PAD,
		g_botVoteEnable ? "Add bots (fill both teams to the mode)?" : "Remove all bots?", g_voteCaller);
	ShowYesNoMenu(id, title, "BotVoteMenuHandler");
}

public BotVoteMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT || !g_botVoteActive || !IsBotVoter(id))
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	g_botVote[id] = ReadMenuChoice(menu, item);
	client_print(0, print_chat, "[MM] %s voted %s.", g_cachedName[id], g_botVote[id] == 1 ? "YES" : "NO");
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndBotVote(taskid)
{
	FinishBotVote();
}

stock FinishBotVote()
{
	if (!g_botVoteActive)
	{
		return;
	}
	g_botVoteActive = false;
	remove_task(TASK_BOT_VOTE);
	new total, yes, no;
	CountVoteArray(g_botVote, VOTER_MAP, total, yes, no);
	if (total > 0 && yes * 2 > total && IsPreMatch() && !g_readyRestartActive && !g_mapChangePending)
	{
		client_print(0, print_chat, "[MM] Bot vote passed (%d/%d): bots %s.", yes, total, g_botVoteEnable ? "added" : "removed");
		SetBotMode(g_botVoteEnable);
	}
	else
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Bot vote failed (%d/%d).", yes, total);
		if (IsPreMatch())
		{
			CheckReadyCount();
		}
	}
	arrayset(g_botVote, 0, sizeof g_botVote);
}

// ---- Pre-match votes: mode vote, map vote, and warmup bots vote ----

stock OpenModeMenu(id)
{
	if (g_botVoteActive)
	{
		ShowBotVoteMenu(id);
		return;
	}
	if (is_user_hltv(id) || is_user_bot(id))
	{
		return;
	}
	if (!IsMapVoter(id))
	{
		client_print(id, print_chat, "[MM] Only players on T or CT can vote.");
		return;
	}
	if (g_cancelVoteActive)
	{
		client_print(id, print_chat, "[MM] Wait until the cancel vote ends before starting another vote.");
		return;
	}
	if (g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] A map change is already scheduled.");
		return;
	}
	if (g_modeVoteActive)
	{
		ShowModeMenu(id);
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already open. Finish it before starting a mode vote.");
		return;
	}
	if (g_phase == PH_POSTMATCH)
	{
		client_print(id, print_chat, "[MM] Mode voting is closed until the next warmup.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Mode");
	g_modeVoteActive = true;
	arrayset(g_modeVote, 0, sizeof g_modeVote);
	remove_task(TASK_MODE_VOTE);
	set_task(float(MODE_VOTE_SECONDS), "EndModeVote", TASK_MODE_VOTE);
	new pendingText[40];
	pendingText[0] = 0;
	if (g_pendingMode > 0)
	{
		copy(pendingText, charsmax(pendingText), " (next match mode queued)");
	}
	client_print(0, print_chat, "[MM] Mode vote open (%d s). Players on T/CT choose a mode; it ends early when all of them have voted. Type /vote to reopen the menu. Active: %dv%d%s.",
		MODE_VOTE_SECONDS, g_mode, g_mode, pendingText);
	new phaseName[20];
	GetPhaseName(g_phase, phaseName, charsmax(phaseName));
	LogMatch("mode vote opened phase=%s active=%d pending=%d", phaseName, g_mode, g_pendingMode);
	for (new player = 1; player <= get_maxplayers(); player++)
	{
		if (is_user_connected(player) && !is_user_hltv(player) && !is_user_bot(player))
		{
			ShowModeMenu(player);
		}
	}
}

stock ShowModeMenu(id)
{
	if (!g_modeVoteActive || !IsMapVoter(id))
	{
		return;
	}
	new title[160];
	formatex(title, charsmax(title), "%sChoose match mode^nVote called by %s", MENU_PAD, g_voteCaller);
	new menu = menu_create(title, "ModeMenuHandler");
	new info[4], label[32];
	for (new mode = 1; mode <= 5; mode++)
	{
		num_to_str(mode, info, charsmax(info));
		formatex(label, charsmax(label), "%dv%d%s", mode, mode, (g_modeVote[id] == mode) ? " [your vote]" : "");
		menu_additem(menu, label, info);
	}
	menu_setprop(menu, MPROP_EXITNAME, "Abstain (no vote)");
	menu_display(id, menu, 0);
}

public ModeMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT && g_menuSelectAt[id] == get_gametime() && g_modeVoteActive && IsMapVoter(id))
	{
		menu_destroy(menu);
		g_modeVote[id] = -1;
		client_print(0, print_chat, "[MM] %s abstained from the mode vote.", g_cachedName[id]);
		CheckActiveVoteCompletion();
		return PLUGIN_HANDLED;
	}
	if (item == MENU_EXIT || !g_modeVoteActive || !IsMapVoter(id))
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new mode = ReadMenuChoice(menu, item);
	if (mode >= 1 && mode <= 5)
	{
		g_modeVote[id] = mode;
		client_print(0, print_chat, "[MM] %s voted %dv%d.", g_cachedName[id], mode, mode);
	}
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndModeVote(taskid)
{
	FinishModeVote();
}

stock FinishModeVote()
{
	if (!g_modeVoteActive)
	{
		return;
	}
	g_modeVoteActive = false;
	remove_task(TASK_MODE_VOTE);
	new counts[6], winner, high, tied;
	arrayset(counts, 0, sizeof counts);
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsMapVoter(id) && g_modeVote[id] >= 1 && g_modeVote[id] <= 5)
		{
			counts[g_modeVote[id]]++;
		}
	}
	for (new mode = 1; mode <= 5; mode++)
	{
		if (counts[mode] > high)
		{
			high = counts[mode];
			winner = mode;
			tied = false;
		}
		else if (counts[mode] == high && high > 0)
		{
			tied = true;
		}
	}
	if (high == 0 || tied)
	{
		winner = g_mode;
		g_pendingMode = 0;
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Mode vote result: no clear choice; %dv%d remains active.", g_mode, g_mode);
		if (IsPreMatch())
		{
			CheckReadyCount();
		}
	}
	else if (IsPreMatch() || g_phase == PH_POSTMATCH)
	{
		new oldMode = g_mode;
		g_mode = winner;
		g_pendingMode = 0;
		ResetReady();
		if (g_phase == PH_MAPVOTE)
		{
			g_mapVoteActive = false;
			remove_task(TASK_MAP_VOTE);
			SetPhase(PH_WARMUP, "warmup");
		}
		if (oldMode == g_mode)
		{
			VoteFailedPenalty();
			client_print(0, print_chat, "[MM] Mode vote result: %dv%d stays active. Type rdy again.", g_mode, g_mode);
		}
		else
		{
			client_print(0, print_chat, "[MM] Mode vote result: %dv%d is now active. Type rdy again.", g_mode, g_mode);
		}
		LogMatch("warmup mode changed old=%d new=%d readiness reset", oldMode, g_mode);
		SavePersistentMode();
	}
	else
	{
		g_pendingMode = (winner == g_mode) ? 0 : winner;
		if (g_pendingMode > 0)
		{
			client_print(0, print_chat, "[MM] Mode vote result: %dv%d is queued for the next match; this match stays %dv%d.", winner, winner, g_mode, g_mode);
		}
		else
		{
			VoteFailedPenalty();
			client_print(0, print_chat, "[MM] Mode vote result: %dv%d stays active; nothing is queued.", g_mode, g_mode);
		}
		LogMatch("live mode vote result=%d active=%d pending=%d", winner, g_mode, g_pendingMode);
		SavePersistentMode();
	}
	arrayset(g_modeVote, 0, sizeof g_modeVote);
}

// ---- Warmup match length vote (MR12 / MR15) ----

stock OpenMrMenu(id)
{
	if (is_user_hltv(id) || is_user_bot(id))
	{
		return;
	}
	if (!IsMapVoter(id))
	{
		client_print(id, print_chat, "[MM] Only players on T or CT can vote.");
		return;
	}
	if (g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] A map change is already scheduled.");
		return;
	}
	if (g_mrVoteActive)
	{
		ShowMrMenu(id);
		return;
	}
	if (!IsPreMatch() || g_readyRestartActive)
	{
		client_print(id, print_chat, "[MM] Match length vote is only available during warmup.");
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already open. Finish it before starting a match length vote.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Match length");
	g_mrVoteActive = true;
	arrayset(g_mrVote, 0, sizeof g_mrVote);
	remove_task(TASK_MR_VOTE);
	set_task(float(MR_VOTE_SECONDS), "EndMrVote", TASK_MR_VOTE);
	new curHalf = HalfRoundsForMax(get_cvar_num("mm_maxrounds"));
	client_print(0, print_chat, "[MM] Match length vote open (%d s). Players on T/CT choose MR12 or MR15. Type /vote to reopen the menu. Active: MR%d.",
		MR_VOTE_SECONDS, curHalf);
	LogMatch("mr vote opened active=MR%d maxrounds=%d", curHalf, get_cvar_num("mm_maxrounds"));
	for (new player = 1; player <= get_maxplayers(); player++)
	{
		if (is_user_connected(player) && !is_user_hltv(player) && !is_user_bot(player))
		{
			ShowMrMenu(player);
		}
	}
}

stock ShowMrMenu(id)
{
	if (!g_mrVoteActive || !IsMapVoter(id))
	{
		return;
	}
	new title[160];
	formatex(title, charsmax(title), "%sChoose match length^nVote called by %s", MENU_PAD, g_voteCaller);
	new menu = menu_create(title, "MrMenuHandler");
	new label[48];
	formatex(label, charsmax(label), "MR12 (24 rounds)%s", (g_mrVote[id] == 1) ? " [your vote]" : "");
	menu_additem(menu, label, "1");
	formatex(label, charsmax(label), "MR15 (30 rounds)%s", (g_mrVote[id] == 2) ? " [your vote]" : "");
	menu_additem(menu, label, "2");
	menu_setprop(menu, MPROP_EXITNAME, "Abstain (no vote)");
	menu_display(id, menu, 0);
}

public MrMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT && g_menuSelectAt[id] == get_gametime() && g_mrVoteActive && IsMapVoter(id))
	{
		menu_destroy(menu);
		g_mrVote[id] = -1;
		client_print(0, print_chat, "[MM] %s abstained from the match length vote.", g_cachedName[id]);
		CheckActiveVoteCompletion();
		return PLUGIN_HANDLED;
	}
	if (item == MENU_EXIT || !g_mrVoteActive || !IsMapVoter(id))
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new choice = ReadMenuChoice(menu, item);
	if (choice == 1 || choice == 2)
	{
		g_mrVote[id] = choice;
		client_print(0, print_chat, "[MM] %s voted %s.", g_cachedName[id], choice == 1 ? "MR12 (24 rounds)" : "MR15 (30 rounds)");
	}
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndMrVote(taskid)
{
	FinishMrVote();
}

stock FinishMrVote()
{
	if (!g_mrVoteActive)
	{
		return;
	}
	g_mrVoteActive = false;
	remove_task(TASK_MR_VOTE);
	new mr12Votes, mr15Votes;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsMapVoter(id))
		{
			if (g_mrVote[id] == 1) mr12Votes++;
			else if (g_mrVote[id] == 2) mr15Votes++;
		}
	}
	new currentRounds = get_cvar_num("mm_maxrounds");
	new currentHalf = HalfRoundsForMax(currentRounds);
	if ((mr12Votes == 0 && mr15Votes == 0) || mr12Votes == mr15Votes || !IsPreMatch() || g_readyRestartActive || g_mapChangePending)
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Match length vote: no clear choice, MR%d (%d rounds) remains active.", currentHalf, currentRounds);
		LogMatch("mr vote unchanged mr12=%d mr15=%d active=%d", mr12Votes, mr15Votes, currentRounds);
		if (IsPreMatch())
		{
			CheckReadyCount();
		}
	}
	else
	{
		new targetRounds = (mr15Votes > mr12Votes) ? 30 : 24;
		new targetHalf = targetRounds / 2;
		if (targetRounds == currentRounds)
		{
			VoteFailedPenalty();
			client_print(0, print_chat, "[MM] Match length vote: MR%d (%d rounds) stays active.", targetHalf, targetRounds);
			LogMatch("mr vote kept active mr12=%d mr15=%d rounds=%d", mr12Votes, mr15Votes, targetRounds);
			if (IsPreMatch())
			{
				CheckReadyCount();
			}
		}
		else
		{
			set_cvar_num("mm_maxrounds", targetRounds);
			SavePersistentMr(targetRounds);
			ResetReady();
			if (g_phase == PH_READY)
			{
				SetPhase(PH_WARMUP, "warmup");
			}
			client_print(0, print_chat, "[MM] Match length set to MR%d (%d rounds). Type rdy again.", targetHalf, targetRounds);
			LogMatch("warmup mr changed old=%d new=%d mr12=%d mr15=%d readiness reset", currentRounds, targetRounds, mr12Votes, mr15Votes);
		}
	}
	arrayset(g_mrVote, 0, sizeof g_mrVote);
}

// ---- Map vote ----

stock MapVoteProgress(&voted)
{
	new total;
	voted = 0;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsMapVoter(id))
		{
			total++;
			if (g_mapVote[id] != 0)
			{
				voted++;
			}
		}
	}
	return total;
}

stock OpenMapVote(id)
{
	if (g_botVoteActive)
	{
		ShowBotVoteMenu(id);
		return;
	}
	if (g_mapChangePending)
	{
		client_print(id, print_chat, "[MM] A map change is already scheduled.");
		return;
	}
	if (g_phase == PH_MAPVOTE && g_mapVoteActive)
	{
		ShowMapMenu(id);
		return;
	}
	if (!IsPreMatch())
	{
		client_print(id, print_chat, "[MM] votemap is only available during warmup and cannot be used in-game.");
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already open. Finish it before starting a map vote.");
		return;
	}
	if (g_mapCount <= 0)
	{
		client_print(id, print_chat, "[MM] No valid map pool is loaded.");
		return;
	}
	if (!IsMapVoter(id))
	{
		client_print(id, print_chat, "[MM] Only players on T or CT can vote.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Map");
	StartMapVote();
}

stock StartMapVote()
{
	if (g_mapCount <= 0)
	{
		LogMatch("ERROR: map pool empty; refusing match start");
		client_print(0, print_chat, "[MM] Map pool is missing or invalid; match start is blocked.");
		return;
	}
	new currentMap[MAX_MAP_NAME];
	get_mapname(currentMap, charsmax(currentMap));
	g_mapVoteChoiceCount = 0;
	for (new i = 0; i < g_mapCount; i++)
	{
		if (!equal(g_maps[i], currentMap) && is_map_valid(g_maps[i]))
		{
			g_mapVoteChoices[g_mapVoteChoiceCount++] = i;
		}
	}
	if (g_mapVoteChoiceCount == 0)
	{
		client_print(0, print_chat, "[MM] No other valid maps are available to vote for.");
		LogMatch("map vote not opened: no alternative valid maps");
		return;
	}
	g_mapVoteActive = true;
	ResetReady();
	arrayset(g_mapVote, 0, sizeof g_mapVote);
	arrayset(g_mapMenuPage, 0, sizeof g_mapMenuPage);
	if (!SetPhase(PH_MAPVOTE, "warmup"))
	{
		g_mapVoteActive = false;
		return;
	}
	remove_task(TASK_MAP_VOTE);
	set_task(float(MAP_VOTE_SECONDS), "EndMapVote", TASK_MAP_VOTE);
	client_print(0, print_chat, "[MM] Map vote open. Players on T/CT choose a map; it ends when all of them have voted. Type votemap or /vote to reopen the menu.");
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (is_user_connected(id) && !is_user_hltv(id) && !is_user_bot(id))
		{
			ShowMapMenu(id);
		}
	}
}

stock ShowMapMenu(id)
{
	if (!g_mapVoteActive || !IsMapVoter(id))
	{
		return;
	}
	new menuBody[512], mapName[MAX_MAP_NAME], line[64];
	new start = g_mapMenuPage[id] * 6;
	if (start >= g_mapVoteChoiceCount)
	{
		g_mapMenuPage[id] = 0;
		start = 0;
	}
	new pages = (g_mapVoteChoiceCount + 5) / 6;
	new end = min(start + 6, g_mapVoteChoiceCount);
	new keys = MENU_KEY_0;
	new length = formatex(menuBody, charsmax(menuBody), "%sChoose a match map (%d/%d)^nVote called by %s^n^n", MENU_PAD, g_mapMenuPage[id] + 1, pages, g_voteCaller);
	new slot;
	for (new choice = start; choice < end; choice++)
	{
		new mapIndex = g_mapVoteChoices[choice];
		copy(mapName, charsmax(mapName), g_maps[mapIndex]);
		formatex(line, charsmax(line), "%d. %s%s^n", slot + 1, mapName, g_mapVote[id] == mapIndex + 1 ? " [your vote]" : "");
		length += add(menuBody[length], charsmax(menuBody) - length, line);
		keys |= (1 << slot);
		slot++;
	}
	if (g_mapMenuPage[id] > 0)
	{
		length += add(menuBody[length], charsmax(menuBody) - length, "^n7. Previous page^n");
		keys |= MENU_KEY_7;
	}
	if (end < g_mapVoteChoiceCount)
	{
		length += add(menuBody[length], charsmax(menuBody) - length, "8. Next page^n");
		keys |= MENU_KEY_8;
	}
	add(menuBody[length], charsmax(menuBody) - length, "^n0. Abstain (no vote)");
	show_menu(id, keys, menuBody, -1, "Match Map Vote");
}

public MapVoteMenuHandler(id, key)
{
	if (!g_mapVoteActive || !IsMapVoter(id))
	{
		return PLUGIN_HANDLED;
	}
	if (key == 9)
	{
		g_mapVote[id] = -1;
		client_print(0, print_chat, "[MM] %s abstained from the map vote.", g_cachedName[id]);
		CheckActiveVoteCompletion();
		return PLUGIN_HANDLED;
	}
	if (key == 6 && g_mapMenuPage[id] > 0)
	{
		g_mapMenuPage[id]--;
		ShowMapMenu(id);
		return PLUGIN_HANDLED;
	}
	if (key == 7 && (g_mapMenuPage[id] + 1) * 6 < g_mapVoteChoiceCount)
	{
		g_mapMenuPage[id]++;
		ShowMapMenu(id);
		return PLUGIN_HANDLED;
	}
	if (key >= 0 && key < 6)
	{
		new choice = g_mapMenuPage[id] * 6 + key;
		if (choice < g_mapVoteChoiceCount)
		{
			new mapIndex = g_mapVoteChoices[choice];
			g_mapVote[id] = mapIndex + 1;
			client_print(0, print_chat, "[MM] %s voted for %s.", g_cachedName[id], g_maps[mapIndex]);
			new voted, total = MapVoteProgress(voted);
			client_print(id, print_center, "[MM] Your vote: %s (%d/%d voted)", g_maps[mapIndex], voted, total);
			CheckActiveVoteCompletion();
		}
		return PLUGIN_HANDLED;
	}
	return PLUGIN_HANDLED;
}

public EndMapVote(taskid)
{
	FinishMapVote();
}

stock FinishMapVote()
{
	if (!g_mapVoteActive)
	{
		return;
	}
	g_mapVoteActive = false;
	remove_task(TASK_MAP_VOTE);
	new counts[MAX_MAPS], high, totalVotes, winnerIndex = -1, tied;
	arrayset(counts, 0, sizeof counts);
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsMapVoter(id) && g_mapVote[id] > 0 && g_mapVote[id] <= g_mapCount)
		{
			counts[g_mapVote[id] - 1]++;
			totalVotes++;
		}
	}
	for (new i = 0; i < g_mapCount; i++)
	{
		if (counts[i] > high)
		{
			high = counts[i];
			winnerIndex = i;
			tied = false;
		}
		else if (counts[i] == high && high > 0)
		{
			tied = true;
		}
	}
	new chosen[MAX_MAP_NAME];
	get_mapname(chosen, charsmax(chosen));
	if (high > 0 && tied && g_mapTiePolicy == 1)
	{
		for (new i = 0; i < g_mapCount; i++)
		{
			if (counts[i] == high)
			{
				winnerIndex = i;
				break;
			}
		}
	}
	if (high > 0 && (!tied || g_mapTiePolicy == 1) && winnerIndex >= 0 && is_map_valid(g_maps[winnerIndex]))
	{
		copy(chosen, charsmax(chosen), g_maps[winnerIndex]);
	}
	else if (high == 0 && g_mapNoVotePolicy == 1 && g_mapCount > 0 && is_map_valid(g_maps[0]))
	{
		copy(chosen, charsmax(chosen), g_maps[0]);
	}
	else
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] No clear map winner (tie or no votes); keeping %s.", chosen);
	}
	new chosenIndex = FindMapIndex(chosen);
	new chosenVotes = (chosenIndex >= 0) ? counts[chosenIndex] : 0;
	new actualCurrentMap[MAX_MAP_NAME];
	get_mapname(actualCurrentMap, charsmax(actualCurrentMap));
	client_print(0, print_chat, "[MM] Map vote result: %s was selected.", chosen);
	LogMatch("map vote result map=%s chosen_votes=%d ballots=%d top_votes=%d tie=%d", chosen, chosenVotes, totalVotes, high, tied);
	DebugMatch("map vote decision current=%s cached=%s selected=%s votes=%d/%d top=%d tie=%d roster=%d",
		actualCurrentMap, g_currentMap, chosen, chosenVotes, totalVotes, high, tied, g_resumingMap);
	arrayset(g_mapVote, 0, sizeof g_mapVote);
	copy(g_currentMap, charsmax(g_currentMap), actualCurrentMap);
	if (!equali(chosen, actualCurrentMap))
	{
		new bool:rosterSaved = PersistRosterForMap();
		DebugMatch("map transition roster saved=%d current=%s selected=%s", rosterSaved, actualCurrentMap, chosen);
		if (!rosterSaved)
		{
			client_print(0, print_chat, "[MM] Map change cancelled: stable player IDs are unavailable; an admin must check team assignments.");
			SetPhase(PH_READY, "warmup");
			return;
		}
		g_resumingMap = true;
		SavePersistentMode();
		copy(g_pendingMap, charsmax(g_pendingMap), chosen);
		g_mapChangePending = true;
		g_mapChangeSeconds = 10;
		if (!SetPhase(PH_MAPCHANGE, "warmup"))
		{
			g_mapChangePending = false;
			g_resumingMap = false;
			delete_file(ROSTER_FILE);
			return;
		}
		client_print(0, print_chat, "[MM] Map vote selected %s. Changing map in %d seconds.", g_pendingMap, g_mapChangeSeconds);
		client_print(0, print_center, "[MM] Switching to ^"%s^" in %d seconds.", g_pendingMap, g_mapChangeSeconds);
		set_task(1.0, "MapChangeCountdown", TASK_MAP_CHANGE, "", 0, "b");
		LogMatch("map change scheduled map=%s delay=%d seconds roster_saved=%d", g_pendingMap, g_mapChangeSeconds, g_resumingMap);
		DebugMatch("map change countdown scheduled map=%s delay=%d phase=%d pending=%d", g_pendingMap, g_mapChangeSeconds, g_phase, g_mapChangePending);
		return;
	}
	g_resumingMap = false;
	ResetReady();
	SetPhase(PH_WARMUP, "warmup");
	client_print(0, print_chat, "[MM] Map vote complete. Check your CT/T team and type rdy to start the match.");
}

public MapChangeCountdown(taskid)
{
	if (!g_mapChangePending)
	{
		remove_task(TASK_MAP_CHANGE);
		return;
	}
	g_mapChangeSeconds--;
	DebugMatch("map change countdown map=%s remaining=%d pending=%d", g_pendingMap, g_mapChangeSeconds, g_mapChangePending);
	if (g_mapChangeSeconds <= 0)
	{
		remove_task(TASK_MAP_CHANGE);
		g_mapChangePending = false;
		LogMatch("map change command issued map=%s", g_pendingMap);
		DebugMatch("changelevel command issued map=%s", g_pendingMap);
		// NO server_exec() here: running changelevel synchronously inside a task callback crashes JIT return.
		server_cmd("changelevel %s", g_pendingMap);
		return;
	}
	client_print(0, print_center, "[MM] Switching to ^"%s^" in %d seconds.", g_pendingMap, g_mapChangeSeconds);
}

// ---- Live votes: side vote, timeout vote, cancel vote, and team votekick ----

stock StartSideVote()
{
	g_sideVoteActive = true;
	arrayset(g_sideVote, 0, sizeof g_sideVote);
	if (!SetPhase(PH_SIDEVOTE, "sidevote"))
	{
		g_sideVoteActive = false;
		AbortMatch("knife side-vote profile failed");
		return;
	}
	remove_task(TASK_SIDE_VOTE);
	set_task(float(SIDE_VOTE_SECONDS), "EndSideVote", TASK_SIDE_VOTE);
	new teamName[8];
	GetTeamName(g_knifeWinner, teamName, charsmax(teamName));
	client_print(0, print_chat, "[MM] Knife-round winner Team %s chooses: keep side or switch side.", teamName);
	new humansInWinner;
	for (new id = 1; id <= get_maxplayers(); id++)
	{
		if (IsEligibleVoter(id, VOTER_SIDE_HUMAN))
		{
			humansInWinner++;
			ShowSideMenu(id);
		}
	}
	client_print(0, print_chat, "[MM] Side vote ends after %d seconds or when every player on the knife-winning team has voted (no vote = keep). Type /vote to reopen the menu.", SIDE_VOTE_SECONDS);
	if (BotTestActive() && humansInWinner == 0)
	{
		new choice = random_num(1, 2);
		for (new id = 1; id <= get_maxplayers(); id++)
		{
			if (is_user_connected(id) && is_user_bot(id) && g_rosterTeam[id] == g_knifeWinner)
			{
				g_sideVote[id] = choice;
			}
		}
		client_print(0, print_chat, "[MM] The bots won the knife round and choose to %s sides.", choice == 2 ? "switch" : "keep");
		remove_task(TASK_SIDE_VOTE);
		set_task(2.0, "EndSideVote", TASK_SIDE_VOTE);
	}
}

stock ShowSideMenu(id)
{
	if (!g_sideVoteActive || g_rosterTeam[id] != g_knifeWinner)
	{
		return;
	}
	ShowYesNoMenu(id, "Choose starting side", "SideMenuHandler", "Keep side", "Switch side");
}

public SideMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT || !g_sideVoteActive || g_rosterTeam[id] != g_knifeWinner)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	g_sideVote[id] = ReadMenuChoice(menu, item);
	client_print(0, print_chat, "[MM] %s voted to %s sides.", g_cachedName[id], g_sideVote[id] == 2 ? "switch" : "keep");
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndSideVote(taskid)
{
	FinishSideVote();
}

stock FinishSideVote()
{
	remove_task(TASK_SIDE_VOTE);
	if (!g_sideVoteActive || g_phase != PH_SIDEVOTE)
	{
		g_sideVoteActive = false;
		if (g_phase == PH_SIDEVOTE)
		{
			AbortMatch("participants changed during side vote");
		}
		return;
	}
	g_sideVoteActive = false;
	new voters, keep, swap;
	CountVoteArray(g_sideVote, VOTER_SIDE_ALL, voters, keep, swap);
	new teamName[8], sideName[8];
	GetTeamName(g_knifeWinner, teamName, charsmax(teamName));
	if (swap > keep)
	{
		SwapSides(false);
		GetSideName(g_teamASide, sideName, charsmax(sideName));
		client_print(0, print_chat, "[MM] Team %s voted to switch sides. Sides have switched; Team A now starts on %s.", teamName, sideName);
		LogMatch("side vote result team=%s switch=%d keep=%d voters=%d action=switched teamA_side=%s", teamName, swap, keep, voters, sideName);
	}
	else
	{
		GetSideName(g_teamASide, sideName, charsmax(sideName));
		client_print(0, print_chat, "[MM] Team %s voted to keep sides. Team A remains on %s.%s", teamName, sideName, swap == keep ? " (tie fallback)" : "");
		LogMatch("side vote result team=%s switch=%d keep=%d voters=%d action=kept teamA_side=%s", teamName, swap, keep, voters, sideName);
	}
	StartMatch(true);
}

// ---- Tactical timeout vote ----

stock StartTimeoutVote(id)
{
	if (g_phase != PH_MATCH && g_phase != PH_OVERTIME)
	{
		client_print(id, print_chat, "[MM] Timeouts are available only during a live match or overtime.");
		return;
	}
	new team = g_rosterTeam[id];
	if (team == TEAM_NONE)
	{
		client_print(id, print_chat, "[MM] Only active match players may request a timeout.");
		return;
	}
	if (g_bombPlanted)
	{
		client_print(id, print_chat, "[MM] A timeout cannot start after the bomb is planted.");
		return;
	}
	if (g_timeoutVoteActive)
	{
		if (g_timeoutVoteTeam == team && g_timeoutVote[id] == 0)
		{
			ShowTimeoutMenu(id);
		}
		else if (g_timeoutVoteTeam == team)
		{
			client_print(id, print_chat, "[MM] Your timeout vote has already been recorded.");
		}
		else
		{
			client_print(id, print_chat, "[MM] The other team's timeout vote is still open.");
		}
		return;
	}
	if (g_readyRestartActive)
	{
		client_print(id, print_chat, "[MM] The match is starting. Timeouts are available after the LIVE signal.");
		return;
	}
	if (g_timeoutActive || g_timeoutBuyWindowActive)
	{
		client_print(id, print_chat, "[MM] A timeout or its 20-second buy window is active.");
		return;
	}
	if (g_timeoutRestoreProfilePending)
	{
		client_print(id, print_chat, "[MM] The previous timeout is still finishing this round.");
		return;
	}
	if (g_timeoutPendingTeam != TEAM_NONE || g_timeoutArmed)
	{
		client_print(id, print_chat, "[MM] An accepted timeout is queued for the next round.");
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already running.");
		return;
	}
	if (TimeoutsUsed(team) >= g_timeoutsPerTeam)
	{
		client_print(id, print_chat, "[MM] Your team has no timeouts remaining.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Timeout");
	g_timeoutVoteActive = true;
	g_timeoutVoteTeam = team;
	g_timeoutVoteInFreeze = InFreezeTime() || BuyTimeOpen();
	arrayset(g_timeoutVote, 0, sizeof g_timeoutVote);
	remove_task(TASK_TIMEOUT_VOTE);
	set_task(float(TIMEOUT_VOTE_SECONDS), "EndTimeoutVote", TASK_TIMEOUT_VOTE);
	new teamName[8];
	GetTeamName(team, teamName, charsmax(teamName));
	client_print(0, print_chat, "[MM] Team %s requests a timeout. At least 80%% (rounded up) must vote yes within %d seconds (no vote = no). Type /vote to reopen the menu.",
		teamName, TIMEOUT_VOTE_SECONDS);
	for (new player = 1; player <= get_maxplayers(); player++)
	{
		if (IsEligibleVoter(player, VOTER_TIMEOUT))
		{
			ShowTimeoutMenu(player);
		}
	}
}

stock ShowTimeoutMenu(id)
{
	if (!g_timeoutVoteActive || g_rosterTeam[id] != g_timeoutVoteTeam || g_timeoutVote[id] != 0)
	{
		return;
	}
	new title[96];
	formatex(title, charsmax(title), "Call a tactical timeout?^nVote called by %s", g_voteCaller);
	ShowYesNoMenu(id, title, "TimeoutMenuHandler");
}

public TimeoutMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT || !g_timeoutVoteActive || g_rosterTeam[id] != g_timeoutVoteTeam || g_timeoutVote[id] != 0)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	g_timeoutVote[id] = ReadMenuChoice(menu, item);
	client_print(0, print_chat, "[MM] %s voted %s on the timeout.", g_cachedName[id], g_timeoutVote[id] == 1 ? "YES" : "NO");
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndTimeoutVote(taskid)
{
	if (g_timeoutVoteActive)
	{
		FinishTimeoutVote();
	}
}

stock FinishTimeoutVote()
{
	if (!g_timeoutVoteActive)
	{
		return;
	}
	g_timeoutVoteActive = false;
	remove_task(TASK_TIMEOUT_VOTE);
	new teamCount, yes, no, teamName[8];
	CountVoteArray(g_timeoutVote, VOTER_TIMEOUT, teamCount, yes, no);
	new threshold = TimeoutThreshold(teamCount);
	GetTeamName(g_timeoutVoteTeam, teamName, charsmax(teamName));
	DebugMatch("timeout vote complete team=%s yes=%d team_players=%d threshold=%d bomb_planted=%d phase=%d",
		teamName, yes, teamCount, threshold, g_bombPlanted, g_phase);
	if (g_bombPlanted)
	{
		client_print(0, print_chat, "[MM] The timeout vote was cancelled because the bomb is planted; no timeout was used.");
		LogMatch("timeout vote canceled because bomb planted team=%s yes=%d", teamName, yes);
		g_timeoutVoteTeam = TEAM_NONE;
		arrayset(g_timeoutVote, 0, sizeof g_timeoutVote);
		return;
	}
	if (teamCount > 0 && yes >= threshold)
	{
		if (g_timeoutVoteTeam == TEAM_A) g_timeoutUsedA++;
		else g_timeoutUsedB++;
		g_timeoutPendingTeam = g_timeoutVoteTeam;
		if (!g_roundEndScheduled && g_awaitingFreeze)
		{
			client_print(0, print_chat, "[MM] Timeout vote passed. It starts with the next round's freeze time.");
			LogMatch("timeout accepted team=%s yes=%d required=%d timing=before_next_round", teamName, yes, threshold);
			StartAcceptedTimeout();
		}
		else if (!g_roundEndScheduled && !g_awaitingFreeze && !g_switchActive && g_timeoutVoteInFreeze && !g_bombPlanted && ImmediateTimeoutSupported())
		{
			LogMatch("timeout accepted team=%s yes=%d required=%d timing=immediate_freeze", teamName, yes, threshold);
			StartAcceptedTimeout(true);
		}
		else if (!g_roundEndScheduled)
		{
			client_print(0, print_chat, "[MM] Timeout vote passed. It will start in the next round's pre-round freeze.");
			LogMatch("timeout accepted team=%s yes=%d required=%d timing=next_round round_live=%d", teamName, yes, threshold, g_roundLive);
			DebugMatch("timeout deferred to next round round_started_at=%f round_live=%d", g_roundStartedAt, g_roundLive);
		}
		else
		{
			client_print(0, print_chat, "[MM] Timeout vote passed. It will start in the next round's pre-round freeze.");
			LogMatch("timeout accepted team=%s yes=%d required=%d timing=next_round", teamName, yes, threshold);
		}
	}
	else
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Timeout vote failed. No timeout was taken.");
		LogMatch("timeout rejected team=%s yes=%d required=%d", teamName, yes, threshold);
	}
	g_timeoutVoteTeam = TEAM_NONE;
	arrayset(g_timeoutVote, 0, sizeof g_timeoutVote);
}

// ---- Match cancel vote ----

stock StartCancelVote(id)
{
	if (!IsLivePhase() || g_phase == PH_SIDEVOTE)
	{
		client_print(id, print_chat, "[MM] No cancellable live match is in progress.");
		return;
	}
	if (g_rosterTeam[id] == TEAM_NONE || is_user_hltv(id) || is_user_bot(id))
	{
		client_print(id, print_chat, "[MM] Only active match participants may request a cancel vote.");
		return;
	}
	if (g_cancelVoteActive)
	{
		ShowCancelVoteMenu(id);
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already running.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Cancel-match");
	g_cancelVoteActive = true;
	arrayset(g_cancelVote, 0, sizeof g_cancelVote);
	remove_task(TASK_CANCEL_VOTE);
	set_task(float(CANCEL_VOTE_SECONDS), "EndCancelVote", TASK_CANCEL_VOTE);
	for (new player = 1; player <= get_maxplayers(); player++)
	{
		if (IsEligibleVoter(player, VOTER_ROSTER))
		{
			ShowCancelVoteMenu(player);
		}
	}
	client_print(0, print_chat, "[MM] Match-cancel vote opened; a strict majority returns everyone to warmup. Voting ends after %d seconds or when every match player has voted (no vote = no). Type /vote to reopen the menu.", CANCEL_VOTE_SECONDS);
	LogMatch("cancel vote opened mode=%d score=%d:%d", g_mode, g_matchScoreA, g_matchScoreB);
}

stock ShowCancelVoteMenu(id)
{
	if (!g_cancelVoteActive || !IsEligibleVoter(id, VOTER_ROSTER))
	{
		return;
	}
	new title[96];
	formatex(title, charsmax(title), "Cancel the match and return to warmup?^nVote called by %s", g_voteCaller);
	ShowYesNoMenu(id, title, "CancelVoteMenuHandler", "Yes - cancel match", "No - keep playing");
}

public CancelVoteMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT || !g_cancelVoteActive || !IsEligibleVoter(id, VOTER_ROSTER))
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	g_cancelVote[id] = ReadMenuChoice(menu, item);
	client_print(0, print_chat, "[MM] %s voted %s on cancelling the match.", g_cachedName[id], g_cancelVote[id] == 1 ? "YES" : "NO");
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndCancelVote(taskid)
{
	FinishCancelVote();
}

stock FinishCancelVote()
{
	if (!g_cancelVoteActive)
	{
		return;
	}
	g_cancelVoteActive = false;
	CancelKnifeVote();
	remove_task(TASK_CANCEL_VOTE);
	new total, yes, no;
	CountVoteArray(g_cancelVote, VOTER_ROSTER, total, yes, no);
	new required = CancelVoteThreshold(total);
	if (total > 0 && yes >= required)
	{
		client_print(0, print_chat, "[MM] Cancel vote passed. Returning everyone to warmup.");
		CancelMatchToWarmup(yes, required);
	}
	else
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Cancel vote failed. The match continues.");
		LogMatch("cancel vote rejected yes=%d required=%d participants=%d", yes, required, total);
	}
	arrayset(g_cancelVote, 0, sizeof g_cancelVote);
}

// ---- Chat "votekick" (live match) ----

stock OpenKickMenu(id)
{
	if (g_kickVoteActive)
	{
		ShowKickVoteMenu(id);
		return;
	}
	new e = g_playerLiveEntry[id];
	if (!IsLivePhase() || e < 0 || is_user_bot(id))
	{
		client_print(id, print_chat, "[MM] votekick is only available for match players during a live match.");
		return;
	}
	new team = g_liveRosterTeam[e];
	new menu = menu_create("^n^n^n^n^n^n^n^n^n^nRemove from your team:", "KickMenuHandler");
	new count;
	for (new o = 0; o < g_liveRosterCount; o++)
	{
		new slot = g_liveRosterSlot[o];
		if (o == e || g_liveRosterTeam[o] != team || slot <= 0 || !is_user_connected(slot))
		{
			continue;
		}
		if (is_user_bot(slot) && !g_liveRosterHumanKey[o][0])
		{
			continue;
		}
		new label[48], info[8];
		formatex(label, charsmax(label), "%s%s", g_cachedName[slot], is_user_bot(slot) ? " (bot)" : "");
		num_to_str(get_user_userid(slot), info, charsmax(info));
		menu_additem(menu, label, info);
		count++;
	}
	if (!count)
	{
		menu_destroy(menu);
		client_print(id, print_chat, "[MM] Nobody in your team can be voted out.");
		return;
	}
	menu_display(id, menu, 0);
}

public KickMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new userid = ReadMenuChoice(menu, item);
	menu_destroy(menu);
	new target = find_player("k", userid);
	if (target)
	{
		StartKickVote(id, target);
	}
	return PLUGIN_HANDLED;
}

stock VoteKickByName(id, const part[])
{
	new e = g_playerLiveEntry[id];
	if (!IsLivePhase() || e < 0 || is_user_bot(id))
	{
		client_print(id, print_chat, "[MM] votekick is only available for match players during a live match.");
		return;
	}
	new found, count;
	for (new o = 0; o < g_liveRosterCount; o++)
	{
		new slot = g_liveRosterSlot[o];
		if (o == e || g_liveRosterTeam[o] != g_liveRosterTeam[e] || slot <= 0 || !is_user_connected(slot))
		{
			continue;
		}
		if (is_user_bot(slot) && !g_liveRosterHumanKey[o][0])
		{
			continue;
		}
		if (containi(g_cachedName[slot], part) != -1)
		{
			found = slot;
			count++;
		}
	}
	if (count != 1)
	{
		client_print(id, print_chat, "[MM] %s teammate matches '%s'.", count ? "More than one" : "No", part);
		return;
	}
	StartKickVote(id, found);
}

stock StartKickVote(id, target)
{
	new e = g_playerLiveEntry[id], te = g_playerLiveEntry[target];
	if (!IsLivePhase() || e < 0 || te < 0 || g_liveRosterTeam[e] != g_liveRosterTeam[te])
	{
		return;
	}
	if (AnyVoteActive())
	{
		client_print(id, print_chat, "[MM] Another vote is already running.");
		return;
	}
	if (!VoteCallAllowed(id))
	{
		return;
	}
	SetVoteCaller(id, "Kick");
	g_kickVoteActive = true;
	g_kickTarget = target;
	g_kickTargetEntry = te;
	g_kickTargetBot = is_user_bot(target) != 0;
	g_kickVoteTeam = g_liveRosterTeam[e];
	copy(g_kickTargetName, charsmax(g_kickTargetName), g_cachedName[target]);
	arrayset(g_kickVote, 0, sizeof g_kickVote);
	remove_task(TASK_KICK_VOTE);
	set_task(float(KICK_VOTE_SECONDS), "EndKickVote", TASK_KICK_VOTE);
	g_kickVote[id] = 1;
	if (AllVotersVoted(g_kickVote, VOTER_KICK))
	{
		FinishKickVote();
		return;
	}
	new teamName[8];
	GetTeamName(g_kickVoteTeam, teamName, charsmax(teamName));
	client_print(0, print_chat, "[MM] Team %s votes on removing %s (%d s, %s).",
		teamName, g_kickTargetName, KICK_VOTE_SECONDS, g_kickTargetBot ? "majority" : "all other teammates must agree");
	for (new p = 1; p <= get_maxplayers(); p++)
	{
		if (p != id && IsKickVoter(p))
		{
			ShowKickVoteMenu(p);
		}
	}
}

stock ShowKickVoteMenu(id)
{
	if (!IsKickVoter(id))
	{
		return;
	}
	new title[160];
	formatex(title, charsmax(title), "%sRemove %s from your team?^nVote called by %s", MENU_PAD, g_kickTargetName, g_voteCaller);
	ShowYesNoMenu(id, title, "KickVoteMenuHandler");
}

public KickVoteMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT || !IsKickVoter(id))
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	g_kickVote[id] = ReadMenuChoice(menu, item);
	client_print(0, print_chat, "[MM] %s voted %s on removing %s.", g_cachedName[id], g_kickVote[id] == 1 ? "YES" : "NO", g_kickTargetName);
	menu_destroy(menu);
	CheckActiveVoteCompletion();
	return PLUGIN_HANDLED;
}

public EndKickVote(taskid)
{
	FinishKickVote();
}

stock FinishKickVote()
{
	if (!g_kickVoteActive)
	{
		return;
	}
	new total, yes, no;
	CountVoteArray(g_kickVote, VOTER_KICK, total, yes, no);
	g_kickVoteActive = false;
	remove_task(TASK_KICK_VOTE);
	arrayset(g_kickVote, 0, sizeof g_kickVote);
	new required = g_kickTargetBot ? (total / 2 + 1) : total;
	new target = g_kickTarget, e = g_kickTargetEntry;
	new bool:stillThere = IsLivePhase() && is_user_connected(target) && g_playerLiveEntry[target] == e;
	if (total == 0 || yes < required || !stillThere)
	{
		VoteFailedPenalty();
		client_print(0, print_chat, "[MM] Vote to remove %s failed (%d/%d yes, %d needed).", g_kickTargetName, yes, total, required);
		LogMatch("kick vote failed target=%s yes=%d total=%d required=%d", g_kickTargetName, yes, total, required);
		return;
	}
	client_print(0, print_chat, "[MM] Vote passed (%d/%d): %s is removed from the team.", yes, total, g_kickTargetName);
	LogMatch("kick vote passed target=%s bot=%d yes=%d total=%d", g_kickTargetName, g_kickTargetBot, yes, total);
	if (g_kickTargetBot)
	{
		g_playerLiveEntry[target] = -1;
		g_rosterTeam[target] = TEAM_NONE;
		g_liveRosterSlot[e] = 0;
		g_liveRosterGoneAt[e] = 0.0;
		if (g_liveRosterHumanKey[e][0])
		{
			copy(g_liveRosterKey[e], charsmax(g_liveRosterKey[]), g_liveRosterHumanKey[e]);
			g_liveRosterHumanKey[e][0] = 0;
		}
		server_cmd("kick #%d", get_user_userid(target));
		set_cvar_num("yb_quota", max(0, get_cvar_num("yb_quota") - 1));
		return;
	}
	if (g_kickedKeyCount < sizeof g_kickedKeys)
	{
		copy(g_kickedKeys[g_kickedKeyCount++], charsmax(g_kickedKeys[]), g_liveRosterKey[e]);
	}
	g_liveRosterKicked[e] = true;
	server_cmd("kick #%d ^"Removed from the team by vote^"", get_user_userid(target));
}
