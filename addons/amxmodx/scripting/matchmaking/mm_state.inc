#if defined _mm_state_included
	#endinput
#endif
#define _mm_state_included

#define PLUGIN_NAME "matchmaking_won2cs"
#define PLUGIN_VERSION "0.8.1"
#define MIN_CLIENT_RATE 20000
#define PLUGIN_AUTHOR "triple"

#if !defined MAX_PLAYERS
#define MAX_PLAYERS 32
#endif
#define MAX_MAPS 256
#define MAX_MAP_NAME 32
#define MAX_AUTHID 40
#define MAX_PLAYER_NAME 32

#define TEAM_NONE 0
#define TEAM_A 1
#define TEAM_B 2

#define PH_WARMUP 0
#define PH_READY 1
#define PH_MAPVOTE 2
#define PH_KNIFE 3
#define PH_SIDEVOTE 4
#define PH_MATCH 5
#define PH_OVERTIME 7
#define PH_TIMEOUT 8
#define PH_POSTMATCH 9
#define PH_MAPCHANGE 10

#define VOTER_MAP 0
#define VOTER_SIDE_HUMAN 1
#define VOTER_SIDE_ALL 2
#define VOTER_TIMEOUT 3
#define VOTER_ROSTER 4
#define VOTER_KICK 5

#define TASK_HUD 7101
#define TASK_MODE_VOTE 7102
#define TASK_MAP_VOTE 7103
#define TASK_SIDE_VOTE 7104
#define TASK_ROUND_END 7105
#define TASK_TIMEOUT 7106
#define TASK_READY_TIMEOUT 7107
#define TASK_CANCEL_VOTE 7108
#define TASK_RESTORE_MONEY 7109
#define TASK_RESTORE_SCORE 7110
#define TASK_EMPTY_SERVER 7111
#define TASK_VOTE_CHECK 7112
#define TASK_BOMB_ROUNDTIME 7114
#define TASK_ROUND_LIVE 7115
#define TASK_READY_RESTART 7116
#define TASK_READY_LIVE 7117
#define TASK_READY_RESTART_DELAY 7119
#define TASK_MAP_CHANGE 7120
#define TASK_READY_OBSERVE 7121
#define TASK_READY_FALLBACK 7122
#define TASK_TIMEOUT_FREEZE_FALLBACK 7123
#define TASK_SPEED_RESTORE 7124
#define TASK_FREEZE_FALLBACK 7125
#define TASK_TIMEOUT_VOTE 7126
#define TASK_KNIFE_VOTE 7127
#define TASK_ROUND_EXPIRY 7128
#define TASK_ROUND_INFO 7129
#define TASK_CENTER_HUD_CLEAR 7130
#define TASK_ROUNDTIME_SYNC 7131
#define TASK_RECONNECT_WATCH 7132
#define TASK_SIDE_SWITCH 7133
#define TASK_MATCH_END 7134
#define TASK_RESULT_SNAPSHOT 7136
#define TASK_TEAMSCORE_RESEND 7137
#define TASK_READY_FLASH_END 7138
#define TASK_BOT_BALANCE 7139
#define TASK_BOT_ROUND 7140
#define TASK_BOT_VOTE 7141
#define TASK_KICK_VOTE 7142
#define TASK_READY_CHECK 7143
#define TASK_MR_VOTE 7144

#define TASK_RESTORE_BASE 7200
#define TASK_PROMPT_VOTES_BASE 7300
#define TASK_JOIN_HUD_BASE 7400
#define TASK_SYNC_TEAM_BASE 7500
#define TASK_BOMB_HUD_BASE 7600
#define TASK_RESET_HUD_BASE 7700
#define TASK_HLTV_CHECK_BASE 7800
#define TASK_ROSTER_RETRY_BASE 8000
#define TASK_KNIFE_LOADOUT_BASE 8100
#define TASK_LIVE_JOIN_BASE 8300
#define TASK_NO_RESPAWN_BASE 8400
#define TASK_RESULT_RESEND_BASE 8600
#define TASK_WARMUP_RESPAWN_BASE 8700
#define TASK_ALLOWSPEC_BASE 8900
#define TASK_CLIENT_RATES_BASE 9000
#define TASK_BOT_FILL_BASE 9100
#define TASK_BOT_PICKUP_BASE 9200
#define TASK_LOADOUT_BASE 9300

#define MODE_VOTE_SECONDS 30
#define MR_VOTE_SECONDS 30
#define SIDE_VOTE_SECONDS 25
#define TIMEOUT_VOTE_SECONDS 15
#define CANCEL_VOTE_SECONDS 20
#define READY_FINAL_RESTART_DELAY 1.0
#define READY_EVENT_TOLERANCE 0.35
#define CS_ROUND_RESTART_DELAY 5.0
#define NORMAL_BUY_SECONDS 20
#define MAP_VOTE_SECONDS 30
#define KNIFE_VOTE_SECONDS 10
#define KICK_VOTE_SECONDS 20
#define BOT_VOTE_SECONDS 20
#define SIDE_SWITCH_SECONDS 5
#define MATCH_RESULT_SECONDS 30
#define MATCH_END_DELAY_SECONDS 15
#define RECONNECT_GRACE_SECONDS 50
#define MAX_LIVE_ROSTER 12

// HUD channels: the client has only 4 slots (1-4). Channel 0 = "any free slot" and makes texts steal each other.
#define HUD_CH_MAIN 1
#define HUD_CH_READY 2
#define HUD_CH_NOTREADY 3
#define HUD_CH_CENTER 4
// Timeout HUD reuses channel 2 (the warmup ready list is not shown during a live match).
#define HUD_CH_TIMEOUT 2
// Live score line (top centre) uses channel 3 during live phases (the warmup not-ready list is not shown then).
#define HUD_CH_SCORE 3
// HUD rule (CS 1.5 client): a new HUD message does NOT replace a visible one, it is drawn on top. So every
// message is sent once with its real display time; permanent texts are renewed every HUD_REFRESH seconds with
// HUD_REFRESH + 0.1 s display time (never more than one copy visible), never re-sent while still shown.
#define HUD_REFRESH 3.0

// Network settings pushed to every human client on join: no choke, 100 updates/cmds per second.
#define CLIENT_RATE_COMMANDS "rate 20000;cl_rate 20000;cl_updaterate 100;cl_cmdrate 100"
// Blank lines move vote menus below the warmup HUD text (every 2 lines = 1 line lower).
#define MENU_PAD "^n^n^n^n^n^n^n^n^n^n"

// CSW ids of primary weapons (shotguns, SMGs, rifles, snipers, M249) for "drop".
#define PRIMARY_WEAPONS ((1<<CSW_SCOUT)|(1<<CSW_XM1014)|(1<<CSW_MAC10)|(1<<CSW_AUG)|(1<<CSW_UMP45)|(1<<CSW_SG550)|(1<<CSW_AWP)|(1<<CSW_MP5NAVY)|(1<<CSW_M249)|(1<<CSW_M3)|(1<<CSW_M4A1)|(1<<CSW_TMP)|(1<<CSW_G3SG1)|(1<<CSW_SG552)|(1<<CSW_AK47)|(1<<CSW_P90)|(1<<CSW_FAMAS)|(1<<CSW_GALIL))
// Pistols for "drop deagle" etc.
#define SECONDARY_WEAPONS ((1<<CSW_USP)|(1<<CSW_GLOCK18)|(1<<CSW_DEAGLE)|(1<<CSW_P228)|(1<<CSW_ELITE)|(1<<CSW_FIVESEVEN))

#define BOTMODE_FILE "addons/amxmodx/data/matchmaking_won2cs/bots.dat"
#define BOMBSITE_SWAP_FILE "addons/amxmodx/configs/matchmaking_won2cs/bombsites.txt"
#define MODE_FILE "addons/amxmodx/data/matchmaking_won2cs/mode.dat"
#define MR_FILE "addons/amxmodx/data/matchmaking_won2cs/mr.dat"
#define ROSTER_FILE "addons/amxmodx/data/matchmaking_won2cs/map_roster.dat"
#define LOG_FILE "addons/amxmodx/logs/matchmaking_won2cs/matches.log"
#define CONFIG_FILE "addons/amxmodx/configs/matchmaking_won2cs/matchmaking_won2cs.cfg"
#define MAP_POOL_FILE "addons/amxmodx/configs/matchmaking_won2cs/maps.txt"
#define PROFILE_DIR "addons/amxmodx/configs/matchmaking_won2cs/profiles"

// HideWeapon bit 4 = round timer only (bit 5 would also hide the money display).
#define HIDE_ROUND_TIME_FLAGS (1 << 4)
// CS Beta 6.1 / 7.1 / CS 1.0 clamp mp_freezetime to 15 s (larger values also force mp_roundtime 9).
#define MAX_LEGACY_FREEZE_SECONDS 15

new g_phase = PH_WARMUP;
new g_mode = 5;
new g_pendingMode;
new CsTeams:g_teamASide = CS_TEAM_CT;
new CsTeams:g_overtimeStartSideA = CS_TEAM_CT;
new g_knifeWinner;
new g_roundWinner;
new g_matchScoreA;
new g_matchScoreB;
new g_matchRounds;
new g_halfRounds;
new g_matchHalfRounds = 12;
new g_configMaxRounds = 24;
new g_otNumber;
new g_otBlockRounds;
new g_otBlockA;
new g_otBlockB;
new g_timeoutUsedA;
new g_timeoutUsedB;
new g_timeoutPendingTeam;
new g_timeoutBeforePhase;
new g_timeoutSeconds;
new g_timeoutBuySeconds;
new g_timeoutSavedRoundSeconds;
new g_timeoutVoteTeam;
new g_timeoutCallerTeam;
new g_knifeDraws;
new g_mapChangeSeconds;
new g_bombFrozenRoundSeconds;
new g_currentStartMoney = 800;

new g_msgTeamScore;
new g_msgRoundTime;
new g_msgHideWeapon;
new g_msgStatusIcon;
new bool:g_roundTimeHookRegistered;
new bool:g_hideWeaponHookRegistered;
new bool:g_statusIconHookRegistered;
new bool:g_eventHooksRegistered;

new g_liveRosterCount;
new g_liveRosterKey[MAX_LIVE_ROSTER][48];
new g_liveRosterTeam[MAX_LIVE_ROSTER];
new g_liveRosterSlot[MAX_LIVE_ROSTER];
new g_liveRosterName[MAX_LIVE_ROSTER][MAX_PLAYER_NAME];
// > 0 while the entry's player is disconnected during a live phase (abort countdown running).
new Float:g_liveRosterGoneAt[MAX_LIVE_ROSTER];
new g_liveRosterMoney[MAX_LIVE_ROSTER];
// Round serial in which the entry's player died or left a live round: no second spawn in that round.
new g_liveRosterDeadRound[MAX_LIVE_ROSTER];
new g_liveRestoreMoney[MAX_PLAYERS + 1] = { -1, ... };
new g_roundSerial;
new g_liveRosterLastWarn[MAX_LIVE_ROSTER];
new g_playerLiveEntry[MAX_PLAYERS + 1] = { -1, ... };
new g_liveJoinTries[MAX_PLAYERS + 1];
new bool:g_allowTeamCmd[MAX_PLAYERS + 1];
new bool:g_teamMenuOpen[MAX_PLAYERS + 1];
// Time of the player's last menuselect command: tells a real "0" key press apart from AMXX closing a menu itself.
new Float:g_menuSelectAt[MAX_PLAYERS + 1];
new bool:g_savedRosterUsed[12];
new g_warmupHudPulseCount;
new g_roundTimeAtLive;
new g_readyRestartStage;
new g_readyRestartPhase = PH_KNIFE;
new g_readyRestartRoundStarts;
new g_readyRestartLastCvarValue = -1;
new Float:g_roundStartedAt;
// mp_freezetime as it was when this round's freeze started (the cvar is changed again during a side-switch round).
new Float:g_roundFreezeTime;
new Float:g_roundLiveAt;

new bool:g_mapVoteActive;
new bool:g_modeVoteActive;
new bool:g_mrVoteActive;
new bool:g_sideVoteActive;
new bool:g_timeoutVoteActive;
new bool:g_timeoutActive;
new bool:g_timeoutBuyWindowActive;
new bool:g_cancelVoteActive;
new bool:g_knifeVoteActive;
new g_knifeVoteSeconds;
new g_knifeVote[MAX_PLAYERS + 1];
// CS 1.5 reads mp_roundtime only at round start, so it cannot be extended after a bomb plant.
// On bomb maps the real round time is visual time + c4 time; the plugin shows and enforces the visual time.
new bool:g_bombMap;
new bool:g_hostageMap;
new bool:g_timeoutVoteInFreeze;
// Accepted for the next round: profile applied, activation at that round's freeze start.
new bool:g_timeoutArmed;
new bool:g_switchPending;
new bool:g_switchActive;
new bool:g_switchSwap;
new g_switchMoney;
new g_switchSeconds;
new g_switchLabel[48];
new g_resultWinner;
new bool:g_resultShowing;
new g_warmupRespawnTries[MAX_PLAYERS + 1];
new g_readyFlashPulse;
new g_scoreAttribPulse;
new bool:g_readyFlashActive;
new g_statusLinePulse;
new Float:g_resultShownAt;

// Match statistics per live roster entry (kills, deaths, damage to enemies) for the end screen.
new g_entryKills[MAX_LIVE_ROSTER];
new g_entryDeaths[MAX_LIVE_ROSTER];
new g_entryDamage[MAX_LIVE_ROSTER];
new g_statsRounds;
new bool:g_suppressDeathStats;
// CS "Game Commencing": triggered on purpose in warmup so it never hits a live match.
new bool:g_commencePrimed;
// Time of the last Round_Start log (= end of the freeze time).
new Float:g_freezeEndedAt;
new g_roundExtSeconds;
// Profile values captured at ApplyProfile: rcon changes to mp_roundtime must not break the visual clock.
new g_profileVisualRoundSeconds = 115;
new Float:g_profileRoundTime = 1.9167;
new bool:g_rosterHudCleared;
new Float:g_hudSentAt[5];
new bool:g_hudForce[MAX_PLAYERS + 1];
// The side-switch round: buytime covers the rest of its long freeze; back to normal at freeze end.
new bool:g_switchBuyFix;
// Software buy-time deadline for older CS builds without mp_buytime.
new Float:g_buyUntil;
// Pending restart completion timestamp for older CS builds without mp_startmoney.
new Float:g_legacyRestartDue;
// Restart stage text is held back until the restart has happened (the restart wipes client HUDs).
new Float:g_restartHudQuietUntil;
new bool:g_roundEndScheduled;
new bool:g_resumingMap;
new bool:g_readyTimerActive;
new bool:g_internalTeamChange;
new bool:g_selftestDone;
new bool:g_bombPlanted;
new bool:g_roundLive;
new bool:g_timeoutRoundTimePaused;
new bool:g_timeoutRestoreProfilePending;
new bool:g_readyRestartActive;
new bool:g_readyFinalRestartPending;
new bool:g_readyFinalRestartObserved;
new bool:g_readyRestartCountdownSeen;
new Float:g_readyFinalConsumedAt;
new Float:g_readyFinalDueAt;
new bool:g_roundFreezeSeen;
// CS 1.5 has no HLTV user message: true between Round_End and the detected start of the next freeze.
new bool:g_awaitingFreeze;
new g_rosterRetryCount[MAX_PLAYERS + 1];
// Saved map-transition identity must not be overwritten by side sync until it was applied or given up.
new bool:g_rosterRestorePending[MAX_PLAYERS + 1];
new bool:g_mapChangePending;

new g_rosterTeam[MAX_PLAYERS + 1];
new bool:g_ready[MAX_PLAYERS + 1];
new bool:g_readyRestartHudReset[MAX_PLAYERS + 1];
new g_modeVote[MAX_PLAYERS + 1];
new g_mrVote[MAX_PLAYERS + 1];
new g_mapVote[MAX_PLAYERS + 1];
new g_sideVote[MAX_PLAYERS + 1];
new g_timeoutVote[MAX_PLAYERS + 1];
new g_cancelVote[MAX_PLAYERS + 1];
new g_hideWeaponFlags[MAX_PLAYERS + 1];
new bool:g_demoRecording[MAX_PLAYERS + 1];
new g_demoName[MAX_PLAYERS + 1][96];
new g_rosterAuth[MAX_PLAYERS + 1][MAX_AUTHID];
new g_cachedName[MAX_PLAYERS + 1][MAX_PLAYER_NAME];
new g_damage[MAX_PLAYERS + 1][MAX_PLAYERS + 1];
new g_hits[MAX_PLAYERS + 1][MAX_PLAYERS + 1];
// Snapshot at Round_End for the damage report shown at the next round start.
new g_hpAtEnd[MAX_PLAYERS + 1];
new CsTeams:g_sideAtEnd[MAX_PLAYERS + 1];
new bool:g_damageReportPending;
new bool:g_restoreMoneyPending[MAX_PLAYERS + 1];
new g_savedMoney[MAX_PLAYERS + 1];

new g_savedRosterCount;
new g_savedRosterTeam[12];
new g_savedRosterAuth[12][MAX_AUTHID];

new g_mapCount;
new g_maps[MAX_MAPS][MAX_MAP_NAME];
new g_mapVoteChoices[MAX_MAPS];
new g_mapVoteChoiceCount;
new g_mapMenuPage[MAX_PLAYERS + 1];
new g_readyDuration;
new g_timeoutDuration;
new g_timeoutsPerTeam;
new g_warmupMoney;
new g_matchMoney;
new g_overtimeMoney;
new g_clientTimeout;
new bool:g_clientTimeoutAvailable;
new g_hltvIp[32];
new g_mapTiePolicy;
new g_mapNoVotePolicy;
new g_testMode;
new bool:g_botTestCvar;
new bool:g_bombClock = true;
new bool:g_bombIcon = true;
new bool:g_yapbLoaded;
new g_botDifficulty = 1;
new Float:g_botBalanceHoldUntil;
new bool:g_yapbApi;                          // yapb_amxx module loaded (bombsite calls)
new g_botSkillNow = -1;                      // yb_difficulty currently applied (adaptive skill)
new g_liveRosterHumanKey[MAX_LIVE_ROSTER][48]; // human who owned a slot a bot took over (reclaims it)
new bool:g_liveRosterBotFill[MAX_LIVE_ROSTER]; // slot waits for a YaPB bot to join
new g_siteCall[2];                           // per side (0 T, 1 CT): 0 none, 1 A, 2 B - this round
new bool:g_siteApplied[MAX_PLAYERS + 1];
new g_ecoCall[2];                            // per side: 0 none, 1 this round, 2 next round
new bool:g_ecoActive[MAX_PLAYERS + 1];
new g_ecoSavedMoney[MAX_PLAYERS + 1];
new g_bombsiteCount;
new Float:g_versionSentAt;                   // version line bottom right (warmup): last renewal
new g_versionPulse;
new bool:g_roundEndSeen;                     // Round_End log event seen (check of EndRoundWithoutKill)
new bool:g_roundEndHelper;                   // helper fake client of EndRoundWithoutKill is connecting/leaving
new bool:g_roundEndFlagged[MAX_PLAYERS + 1]; // living players EndRoundWithoutKill flags dead for win check
// Equipment of players killed by the time expiry, given back at the next spawn.
new g_saveCount[MAX_PLAYERS + 1];
new g_saveWeapon[MAX_PLAYERS + 1][8];
new g_saveClip[MAX_PLAYERS + 1][8];
new g_saveBpAmmo[MAX_PLAYERS + 1][8];
new g_saveArmor[MAX_PLAYERS + 1];
new g_saveArmorType[MAX_PLAYERS + 1];
new bool:g_saveDefuse[MAX_PLAYERS + 1];
new bool:g_saveNvg[MAX_PLAYERS + 1];
new bool:g_saveShield[MAX_PLAYERS + 1];
new bool:g_isCs16;
new bool:g_isLayer61;
new bool:g_hasBuyTime;
new bool:g_hasStartMoney;
new bool:g_isLegacy71;
new bool:g_legacyRoundRules;
new g_saveRound[MAX_PLAYERS + 1];
new bool:g_kickVoteActive;
new g_kickTarget, g_kickTargetEntry, g_kickVoteTeam;
new bool:g_kickTargetBot;
new g_kickTargetName[MAX_PLAYER_NAME];
new g_kickVote[MAX_PLAYERS + 1];
new g_kickedKeys[MAX_LIVE_ROSTER][48];         // players voted out of their team (this match: spectate only)
new g_kickedKeyCount;
new bool:g_liveRosterKicked[MAX_LIVE_ROSTER];
new Float:g_matchOverAt;                     // MATCH OVER notice shown at (re-sent once after HUD wipe)
new bool:g_botJoinPending[MAX_PLAYERS + 1];  // joined a live bot match: may pick T/CT to replace a bot
new g_voteCaller[MAX_PLAYER_NAME];           // who called the running vote (shown in the vote menu)
new Float:g_lastVoteCallAt[MAX_PLAYERS + 1]; // last FAILED vote a player called (spam protection)
new g_voteCallerId;
new bool:g_botVoteActive;
new bool:g_botVoteEnable;                    // running bot vote: true = add, false = remove
new g_botVote[MAX_PLAYERS + 1];
new g_pickupBox[MAX_PLAYERS + 1];
new g_pickupWeapon[MAX_PLAYERS + 1];
new g_pickupClip[MAX_PLAYERS + 1];
new g_pickupBpAmmo[MAX_PLAYERS + 1];
new g_followLeader[2];                       // per side: human the bots follow ("Follow me")
new Float:g_radioHandledAt[MAX_PLAYERS + 1];
new Float:g_bombsite[2][3];
new g_currentMap[MAX_MAP_NAME];
new g_pendingMap[MAX_MAP_NAME];
