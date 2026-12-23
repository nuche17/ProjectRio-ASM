/*###########################################################
# Sub In Character
###########################################################*/
// Author: Nuche17
// Proof of concept: replaces a player mid-match with a character on neither team.
// What gets replaced, and what doesn't: docs/sub_in_character.md
#include "Include/static/UnknownHomes_Static.h"
#include "Include/game/UnknownHomes_Game.h"
#include "Include/game/match_setup/pause_menu.h"
#include "Include/game/match_setup/roster_init.h"
#include "Include/game/baserunning/runner_types.h"
#include "Include/game/replay/replay_inputs.h"
#include "Include/Dolphin/pad.h"
#include "Include/Unknown/File_0x800b0a14.h"
#include "Include/musyx/musyx.h"
#include "Include/HugeAnimStruct.h"
#include "Include/Rio/StatEdits.h"

/* The synced header types g_Controls as a pointer; the game keeps four InputStructs here. */
#define g_ControlsByPort          ARRAY_1D_ADDRESS(InputStruct, 4, 0x80893928)
#define pauseMenu_update          ((void (*)(void))0x806EE638)

// The game's own loaders. Each is called every frame until it returns TRUE.
#define loadFieldingTeamGraphics  ((int (*)(void))0x806AAE00)
#define loadPitcherActor          ((int (*)(void))0x806B4170)
#define loadCatcherBank           ((int (*)(int))0x8001C588)
#define loadRunnerActors          ((int (*)(void))0x806AAAF8)
#define loadBatterActor           ((int (*)(void))0x8065341C)
#define releaseAnimObject         ((void (*)(int))0x80011BE4)
#define initFielders              ((void (*)(void))0x8069878C)

#define freeUIContainer           ((void (*)(int))0x80035B50)
#define buildHighChemTeammates    ((void (*)(u8))0x80066EAC)
#define toggleSuperstar           ((void (*)(u8))0x800426DC)     // the player under the team's lineup cursor
#define copyBytes                 ((void* (*)(void*, const volatile void*, u32))0x800054F4)     // memcpy
#define findVoiceIndex            ((int (*)(int))0x800698F8)
#define startAudioFileLoaderTask  ((void (*)(u8, void*))0x800216F8)
#define PUSH_CHARACTER_GROUP      ((void*)0x806CFFDC)

#define animState                ((HugeAnimStruct*)0x8036E548)
#define loadFlags                 ((volatile u8*)0x803CBC3C)     // highLevelSimulationFlag
#define BATTING_SIDE              g_GameLogic.homeTeamBattingInd_fieldingTeam   // the header's names mislead
#define FIELDING_SIDE             g_GameLogic.awayTeamBattingInd_battingTeam
#define matchInfoCharIDs          ARRAY_2D_ADDRESS(s16, 2, 9, 0x803C5EB6)
#define matchHud                  ((volatile u8*)0x80893804)
#define ACTORS_LOAD_STEP          0x9A
#define FIELDERS_LOAD_STEP        0x9B
#define PITCHER_LOAD_STEP         0x9C

#define pushedGroupIds            ((volatile u8*)(0x800EF808 + 0x340))
#define pushedGroupCount          (*(volatile u8*)(0x800EF808 + 0x390))
#define voiceRosterSlot           (*(volatile u8*)(0x800EF808 + 0x39A))
#define characterSoundGroupIds    ((const u8*)0x807B9748)
#define VOICE_FILE_BASE           5

#define poolObject(i)             (animState->pool[i])
#define POOL_CHAR_ID              0x252
#define POOL_TEAM                 0x256
#define POOL_PLAYER               0x257
#define FIRST_OFFENCE_ACTOR       9
#define RUNNER_SLOTS              4

#define pauseScreen               pauseControl._1D1
#define SCREEN_LOADING            1
#define SCREEN_FIELDING_MENU      2
#define SCREEN_FIELDING_RESUME    3
#define SCREEN_BATTING_MENU       9
#define SCREEN_BATTING_RESUME     10
#define MENU_STATE_CHOOSE         2
#define PAUSE_UI_CONTAINER        0x13
#define SFX_CONFIRM               0x1B8
#define START_STAMINA             10

enum { SUB_NONE, SUB_CHOSEN, SUB_VOICE, SUB_FIELDERS, SUB_PITCHER, SUB_CATCHER, SUB_OFFENCE, SUB_BATTER, SUB_DONE };

// The sub waiting for the match to resume.
typedef struct { u8 step, team, slot, charID; s16 savedItemState; } Sub;
#define pendingSub                VAR_ADDRESS(volatile Sub, 0x802EC4E0)      // claimed in ClaimedFreeMemory.h

static inline int isInMatch(int charID)
{
    for (int i = 0; i < TEAMS_PER_GAME * PLAYERS_PER_TEAM; i++)
        if (inMemRoster[i / PLAYERS_PER_TEAM][i % PLAYERS_PER_TEAM].stats.CharID == charID)
            return 1;
    return 0;
}

// Pause menu: L + X / L + Y steps through the characters on neither team.
static inline void chooseSub(volatile Sub* sub)
{
    int batting = pauseScreen == SCREEN_BATTING_MENU;
    if ((!batting && pauseScreen != SCREEN_FIELDING_MENU) || pauseControl.state != MENU_STATE_CHOOSE)
        return;

    int team = batting ? g_GameLogic.teamBatting : g_GameLogic.teamFielding;
    if (g_GameLogic.teamIsCPU[team])
        return;
    InputStruct* pad = &g_ControlsByPort[g_GameLogic.teams[team]];
    if (!(pad->buttonInput & PAD_TRIGGER_L) || !(pad->newButtonInput & (PAD_BUTTON_X | PAD_BUTTON_Y)))
        return;

    int side = batting ? BATTING_SIDE : FIELDING_SIDE;
    int order = batting ? g_GameLogic.currentBatterPerTeam[side] : 0;      // entry 0 is the pitcher
    int slot = g_GameLogic.battingOrderAndPositionMapping[side][order][0];
    int charID = sub->step == SUB_CHOSEN ? sub->charID : inMemRoster[team][slot].stats.CharID;
    int direction = (pad->newButtonInput & PAD_BUTTON_X) ? 1 : NUM_CHOOSABLE_CHARACTERS - 1;
    do
        charID = (charID + direction) % NUM_CHOOSABLE_CHARACTERS;
    while (isInMatch(charID));

    sub->team = team;
    sub->slot = slot;
    sub->charID = charID;
    sub->step = SUB_CHOSEN;
    sndFXStartEx(SFX_CONFIRM, 0x7F, 0x3F, 0);
}

// Replaces the player in the roster and in everything the game copied from it before the match.
static inline void replaceInRoster(const volatile Sub* sub)
{
    int team = sub->team, slot = sub->slot, charID = sub->charID;

    copyBytes(&inMemRoster[team][slot], StatRowBytes(charID), sizeof(CharacterStats));
    matchInfoCharIDs[team][slot] = charID;
    cursorPositions.roster.rosterCharID[team][slot] = charID;
    int captain = Static_Stats_Tables.captainSelectedID[team];
    cursorPositions.roster.chemWCaptain[team][slot] =
        StatRowBytes(captain)[CHEMISTRY_OFFSET(charID)];
    buildHighChemTeammates(team);

    // A superstar's sub is one too: this adds the stat bonus, if the character's star is unlocked
    if (Static_Stats_Tables.charIsStarred[team][slot]) {
        s8 cursor = g_TeamManagement.teamManagement_cursorPos[team];
        Static_Stats_Tables.charIsStarred[team][slot] = 0;
        g_TeamManagement.teamManagement_cursorPos[team] = slot + 1;
        toggleSuperstar(team);
        g_TeamManagement.teamManagement_cursorPos[team] = cursor;
    }

    PitcherStats_P1_P2[team][slot].stamina = START_STAMINA;

    // A free model of the old player must not be reused for the new one
    for (int i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++)
        if (poolObject(i)[POOL_TEAM] == team && poolObject(i)[POOL_PLAYER] == slot)
            poolObject(i)[POOL_CHAR_ID] = CHAR_ID_NONE;

    // What the match keeps per role
    if (team == g_GameLogic.teamFielding) {
        initFielders();
        setPitcherStatsToInMemPitcher(g_GameLogic.battingOrderAndPositionMapping[FIELDING_SIDE][0][0]);
    } else {
        for (int i = 0; i < RUNNER_SLOTS; i++)
            if (g_Runners[i].rosterID == slot) {
                initializeInMemRunner(slot, i);
                releaseAnimObject(FIRST_OFFENCE_ACTOR + i);
            }
        // The batter's own stats are set by the resume itself
    }
}

static inline int voiceIsLoaded(int group)
{
    for (int i = 0; i < pushedGroupCount; i++)
        if (pushedGroupIds[i] == group)
            return 1;
    return 0;
}

// The slot that has a role on the fielding team, by its position number.
static inline int slotAtPosition(int position)
{
    int side = FIELDING_SIDE;
    for (int i = 1; i <= PLAYERS_PER_TEAM; i++)
        if (g_GameLogic.battingOrderAndPositionMapping[side][i][1] == position)
            return g_GameLogic.battingOrderAndPositionMapping[side][i][0];
    return -1;
}

// Runs behind the covered screen. Returns 1 once the match can resume.
static inline int loadSub(volatile Sub* sub)
{
    int fielding = sub->team == g_GameLogic.teamFielding;

    switch (sub->step) {
    case SUB_CHOSEN: {
        freeUIContainer(PAUSE_UI_CONTAINER);    // as the resume does; the voices must go below it
        replaceInRoster(sub);
        matchHud[ACTORS_LOAD_STEP] = 0;
        matchHud[FIELDERS_LOAD_STEP] = 0;
        matchHud[PITCHER_LOAD_STEP] = 0;
        loadFlags[2] = 0;       // batter's animations
        loadFlags[3] = 0;       // catcher's animations

        int voice = findVoiceIndex(sub->charID);
        if (voiceIsLoaded(characterSoundGroupIds[voice])) {
            sub->step = fielding ? SUB_FIELDERS : SUB_OFFENCE;
            break;
        }
        voiceRosterSlot = sub->team * PLAYERS_PER_TEAM + sub->slot;
        sub->savedItemState = currentDrawingItem->state;
        startAudioFileLoaderTask(voice + VOICE_FILE_BASE, PUSH_CHARACTER_GROUP);
        sub->step = SUB_VOICE;
        break;
    }
    case SUB_VOICE:
        if (currentDrawingItem->state == 0)
            break;
        currentDrawingItem->state = sub->savedItemState;
        voiceRosterSlot = 0;
        sub->step = fielding ? SUB_FIELDERS : SUB_OFFENCE;
        break;
    case SUB_FIELDERS:
        if (loadFieldingTeamGraphics())
            sub->step = SUB_PITCHER;
        break;
    case SUB_PITCHER:
        if (slotAtPosition(FIELDING_POSITION_PITCHER) != sub->slot || loadPitcherActor())
            sub->step = SUB_CATCHER;
        break;
    case SUB_CATCHER:
        if (slotAtPosition(FIELDING_POSITION_CATCHER) != sub->slot || loadCatcherBank(sub->charID))
            sub->step = SUB_DONE;
        break;
    case SUB_OFFENCE:           // also asks for the next batter's files again
        if (loadRunnerActors())
            sub->step = SUB_BATTER;
        break;
    case SUB_BATTER:
        if (g_Runners[0].rosterID != sub->slot || loadBatterActor())
            sub->step = SUB_DONE;
        break;
    }
    if (sub->step != SUB_DONE)
        return 0;
    sub->step = SUB_NONE;
    return 1;
}

// baseballMatchSimulation, in place of its call to pauseMenu_update.
CGECKO(SubInCharacter, .address = 0x8069F6DC, .state = MSSB_GAME, .instruction = "nop",
       .notes = "Proof of concept. In the pause menu, hold L and press X or Y to replace your current pitcher\n"
                "or batter with the next or previous character who is on neither team, then resume.");
void SubInCharacter(void)
{
    volatile Sub* sub = &pendingSub;

    if (!g_d_GameSettings.exhibitionMatchInd) {
        pauseMenu_update();
        return;
    }
    if (pauseScreen == SCREEN_FIELDING_RESUME || pauseScreen == SCREEN_BATTING_RESUME) {
        if (sub->step != SUB_NONE && !loadSub(sub))
            return;
    } else if (pauseScreen <= SCREEN_LOADING) {
        sub->step = SUB_NONE;       // a sub chosen before quitting the last match
    } else {
        chooseSub(sub);
    }
    pauseMenu_update();
}

// loadMatchFiles. The game sizes its model and animation memory for the largest files among the 18
// players. Its own "all characters" mode leaves room for anyone.
CGECKO(SubInCharacterMemory, .state = MSSB_GAME);
void SubInCharacterMemory(void)
{
    PatchInstruction_Conditional(0x80699688, 0x38600000, 0x38600001);      // li r3, 0 -> li r3, 1
}
