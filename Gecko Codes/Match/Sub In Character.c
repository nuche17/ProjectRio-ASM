/*###########################################################
# Sub In Character
###########################################################*/
// Author: Nuche17
// Replaces a player mid-match with any character, duplicates included.
// What gets replaced, and what doesn't: docs/sub_in_character.md
#include "Include/static/UnknownHomes_Static.h"
#include "Include/game/UnknownHomes_Game.h"
#include "Include/game/match_setup/pause_menu.h"
#include "Include/game/match_setup/roster_init.h"
#include "Include/game/baserunning/runner_types.h"
#include "Include/game/challenge/star_mission_data.h"
#include "Include/game/replay/replay_inputs.h"
#include "Include/Dolphin/pad.h"
#include "Include/Unknown/File_0x800b0a14.h"
#include "Include/Unknown/game_set_up_step.h"
#include "Include/musyx/musyx.h"
#include "Include/HugeAnimStruct.h"
#include "Include/Rio/MenuScene.h"
#include "Include/Rio/StatEdits.h"

/* The synced header types g_Controls as a pointer; the game keeps four InputStructs here. */
#define g_ControlsByPort          ARRAY_1D_ADDRESS(InputStruct, 4, 0x80893928)
#define pauseMenu_update          ((void (*)(void))0x806EE638)

// The game's own loaders for the batting side. Each is called every frame until it returns TRUE.
#define loadRunnerActors          ((int (*)(void))0x806AAAF8)
#define loadBatterActor           ((int (*)(void))0x8065341C)
#define releaseAnimObject         ((void (*)(int))0x80011BE4)

#define freeUIContainer           ((void (*)(int))0x80035B50)
#define buildHighChemTeammates    ((void (*)(u8))0x80066EAC)
#define toggleSuperstar           ((void (*)(u8))0x800426DC)     // the player under the team's lineup cursor
#define copyBytes                 ((void* (*)(void*, const volatile void*, u32))0x800054F4)     // memcpy
#define findVoiceIndex            ((int (*)(int))0x800698F8)
#define startAudioFileLoaderTask  ((void (*)(u8, void*))0x800216F8)
#define PUSH_CHARACTER_GROUP      ((void*)0x806CFFDC)

#define animState                 ((HugeAnimStruct*)0x8036E548)
#define loadFlags                 ((volatile u8*)0x803CBC3C)     // highLevelSimulationFlag
#define pickedCharIDs             ARRAY_2D_ADDRESS(s16, 2, 9, 0x803C5EB6)      // not in roster order
#define matchHud                  ((volatile u8*)0x80893804)
#define ACTORS_LOAD_STEP          0x9A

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
#define SCREEN_SWAP_POSITIONS     4
#define SCREEN_BATTING_MENU       9
#define SCREEN_BATTING_RESUME     10
#define MENU_STATE_CHOOSE         2
#define MENU_STATE_QUIT           8
#define SWAP_STATE_INPUT          4
#define NOT_LOADED                -2        // -1 would equal "nothing loading", which skips the catcher
#define PAUSE_UI_CONTAINER        0x13
#define SFX_CONFIRM               0x1B8
#define START_STAMINA             10

// The Swap Positions screen. The records are the ones teamManagementGraphics_*Screen fills in.
#define swapScreenAction(team)    (*(volatile u8*)(gameSetUpStep_ADDR + 0x5D + (team)))     // 0 = waiting for input
#define fieldPosition(team, slot) (*(volatile u8*)(lineUpInfoStruct_ADDR + ((team) * PLAYERS_PER_TEAM + (slot)) * 4 + 2))
#define setPartTexture            ((void (*)(u32, int, u32, u32, int))0x800363D8)
#define showHighChemTeammates     ((void (*)(u32, int, int))0x8005C830)
#define isSuperstarUnlocked       ((const volatile u8*)superstarUnlocked_ADDR)
#define SWAP_SCREEN_TASK          0x80060184
#define sceneTasks                ((volatile DrawingSceneStruct*)0x803C7A24)
#define SCENE_TASK_COUNT          64
#define PROCESS_STEADY            2
#define REC_FIELD_FACE            0x23
#define REC_FIELD_CHEM            0x35
#define REC_FIELD_STAR_BACK       0x3E
#define REC_FIELD_STAR            0x47
#define REC_LIST_FACE             0x63
#define REC_LIST_CHEM_FLASH       0x6C
#define REC_LIST_CHEM             0x75
#define REC_LIST_STAR_BACK        0x7E
#define REC_LIST_STAR             0x87
#define REC_LIST_HANDS            0x99
#define REC_LIST_CLASS            0xAB
#define FACE_ELEMENT              0x83      // its texture n is character n
#define FACE_PART                 1
#define STAR_LIT_FRAME            15

// The batter in the pause menu: the face in a circle, as on Swap Positions, and the HUD's bat
#define SHARED_UI_CONTAINER       1
#define HUD_CONTAINER             2
#define CIRCLE_ELEMENT            0x1E      // + controller port, for its colour
#define CIRCLED_FACE_ELEMENT      0x1B
#define BAT_ELEMENT               0x2B
#define ICON_LAYER                2
#define FACE_X                    MS_F32_POS(108)
#define FACE_Y                    MS_F32_POS(160)
#define BAT_X                     MS_F32_POS(50)
#define BAT_Y                     MS_F32_POS(147)
#define FACE_HIGHLIGHTED          10        // animation frames
#define BAT_APPEARED              3
enum { ICON_CIRCLE, ICON_FACE, ICON_BAT };

enum { SUB_NONE, SUB_CHOSEN, SUB_VOICES, SUB_VOICE_LOADING, SUB_OFFENCE, SUB_BATTER, SUB_DONE };

// The subs chosen in this pause. The roster changes as soon as one is chosen; the rest waits for the resume.
typedef struct {
    u32 iconScene[6];
    s16 savedItemState;
    u8  step, team, slot, iconShown;
    s8  originalID[PLAYERS_PER_TEAM];
    u8  wasStarred[PLAYERS_PER_TEAM];
} Subs;
#define pendingSubs               VAR_ADDRESS(volatile Subs, 0x802EC4B0)     // claimed in ClaimedFreeMemory.h

static inline int isSubbed(const volatile Subs* subs, int slot)
{
    return inMemRoster[subs->team][slot].stats.CharID != subs->originalID[slot];
}

// The character's next colour, or -1 if there is only one.
static inline int nextColour(int charID)
{
    int main = characterStaticIndexes[charID].trackerIdx;
    for (int i = 1; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        int next = (charID + i) % NUM_CHOOSABLE_CHARACTERS;
        if (characterStaticIndexes[next].trackerIdx == main)
            return next;
    }
    return -1;
}

// The next or previous character, in their main colour.
static inline int nextCharacter(int charID, int direction)
{
    int main = characterStaticIndexes[charID].trackerIdx;
    do
        main = (main + direction) % NUM_CHOOSABLE_CHARACTERS;
    while (characterStaticIndexes[main].trackerIdx != main);
    return main;
}

// L + X / L + Y: next / previous character. L + R: next colour. Returns -1 if nothing was picked.
static inline int pickCharacter(const volatile InputStruct* pad, int charID)
{
    if (!(pad->buttonInput & PAD_TRIGGER_L))
        return -1;
    u32 pressed = pad->newButtonInput;
    if (pressed & (PAD_BUTTON_X | PAD_BUTTON_Y))
        return nextCharacter(charID, (pressed & PAD_BUTTON_X) ? 1 : NUM_CHOOSABLE_CHARACTERS - 1);
    if (pressed & PAD_TRIGGER_R)
        return nextColour(charID);
    return -1;
}

// Puts a character in a roster slot, and in everything the game copied from it before the match.
static inline void setCharacter(volatile Subs* subs, int slot, int charID)
{
    int team = subs->team;

    for (int i = 0; i < PLAYERS_PER_TEAM; i++)
        if (pickedCharIDs[team][i] == inMemRoster[team][slot].stats.CharID) {
            pickedCharIDs[team][i] = charID;
            break;
        }
    copyBytes(&inMemRoster[team][slot], StatRowBytes(charID), sizeof(CharacterStats));
    cursorPositions.roster.rosterCharID[team][slot] = charID;
    int captain = Static_Stats_Tables.captainSelectedID[team];
    cursorPositions.roster.chemWCaptain[team][slot] =
        StatRowBytes(captain)[CHEMISTRY_OFFSET(charID)];
    buildHighChemTeammates(team);

    // A superstar's sub is one too: this adds the stat bonus, if the character's star is unlocked
    Static_Stats_Tables.charIsStarred[team][slot] = 0;
    if (subs->wasStarred[slot]) {
        s8 cursor = g_TeamManagement.teamManagement_cursorPos[team];
        g_TeamManagement.teamManagement_cursorPos[team] = slot + 1;
        toggleSuperstar(team);
        g_TeamManagement.teamManagement_cursorPos[team] = cursor;
    }
}

static inline void chooseSub(volatile Subs* subs, int team, int slot, int charID)
{
    if (subs->step == SUB_NONE) {
        subs->team = team;
        for (int i = 0; i < PLAYERS_PER_TEAM; i++) {
            subs->originalID[i] = inMemRoster[team][i].stats.CharID;
            subs->wasStarred[i] = Static_Stats_Tables.charIsStarred[team][i];
        }
        subs->step = SUB_CHOSEN;
    }
    setCharacter(subs, slot, charID);
    sndFXStartEx(SFX_CONFIRM, 0x7F, 0x3F, 0);
}

// Quitting instead of resuming: the subs never played.
static inline void undoSubs(volatile Subs* subs)
{
    if (subs->step != SUB_CHOSEN)
        return;
    for (int i = 0; i < PLAYERS_PER_TEAM; i++)
        if (isSubbed(subs, i))
            setCharacter(subs, i, subs->originalID[i]);
    subs->step = SUB_NONE;
}

static inline void showStar(u32 back, u32 star, int visible, int lit)
{
    if (!visible) {
        MS_Hide(back);
        MS_Hide(star);
        return;
    }
    MS_Show(back);
    MS_Show(star);
    MS_PLAY(back) = MS_PLAY_FORWARD;
    MS_Play(star, lit ? STAR_LIT_FRAME : 0, lit ? MS_PLAY_FORWARD : MS_PLAY_STOP);
}

// Swap Positions only draws the players when it opens, so redraw the one that changed.
static inline void redrawOnSwapScreen(int team, int slot)
{
    u32 scene = 0;
    for (int i = 0; i < SCENE_TASK_COUNT; i++)
        if ((u32)sceneTasks[i].func == SWAP_SCREEN_TASK)
            scene = (u32)&sceneTasks[i];
    if (!scene)
        return;

    int position = fieldPosition(team, slot);
    int charID = inMemRoster[team][slot].stats.CharID;
    setPartTexture(scene, REC_FIELD_FACE + position, FACE_PART, FACE_ELEMENT, charID);
    setPartTexture(scene, REC_LIST_FACE + slot, FACE_PART, FACE_ELEMENT, charID);
    MS_FRAME(MS_Record(scene, REC_LIST_CLASS + slot)) = MS_FRAME_OF(inMemRoster[team][slot].stats.CharacterClass);
    MS_FRAME(MS_Record(scene, REC_LIST_HANDS + slot)) =
        MS_FRAME_OF(inMemRoster[team][slot].stats.BattingStance + inMemRoster[team][slot].stats.FieldingArm * 2);

    int lit = Static_Stats_Tables.charIsStarred[team][slot];
    int star = lit || isSuperstarUnlocked[charID];
    showStar(MS_Record(scene, REC_FIELD_STAR_BACK + position), MS_Record(scene, REC_FIELD_STAR + position), star, lit);
    showStar(MS_Record(scene, REC_LIST_STAR_BACK + slot), MS_Record(scene, REC_LIST_STAR + slot), star, lit);

    for (int i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (i == slot)
            continue;
        MS_Hide(MS_Record(scene, REC_FIELD_CHEM + fieldPosition(team, i)));
        MS_Hide(MS_Record(scene, REC_LIST_CHEM + i));
        MS_Hide(MS_Record(scene, REC_LIST_CHEM_FLASH + i));
    }
    showHighChemTeammates(scene, team, slot);
}

// The player the pad on the pause menu can replace, or -1.
static inline int highlightedPlayer(int team)
{
    if (g_GameLogic.teamIsCPU[team])
        return -1;
    if (pauseScreen == SCREEN_BATTING_MENU)
        return pauseControl.state == MENU_STATE_CHOOSE ? g_Runners[0].rosterID : -1;
    if (pauseScreen != SCREEN_SWAP_POSITIONS || pauseControl.state != SWAP_STATE_INPUT ||
        g_TeamManagement.teamManagementProcessID != PROCESS_STEADY || swapScreenAction(team) ||
        g_TeamManagement.zMenuOpen[team] || g_TeamManagement.zMenuActive[team] ||
        g_TeamManagement.charSelectedToBeSwapped[team])
        return -1;
    return g_TeamManagement.teamManagement_cursorPos[team] - 1;     // 0 is the OK button
}

static inline void drawBatterIcon(volatile Subs* subs, const u8* records, int slot)
{
    u32 scene = (u32)subs->iconScene;
    if (slot < 0) {
        if (subs->iconShown)
            MS_RemoveScene(scene);
        subs->iconShown = 0;
        return;
    }
    int team = pauseControl.port;
    if (!subs->iconShown) {
        MS_BuildScene(scene, records);
        for (int i = ICON_CIRCLE; i <= ICON_BAT; i++) {
            MS_POSX(MS_Record(scene, i)) = i == ICON_BAT ? BAT_X : FACE_X;
            MS_POSY(MS_Record(scene, i)) = i == ICON_BAT ? BAT_Y : FACE_Y;
            MS_FRAME(MS_Record(scene, i)) = MS_FRAME_OF(i == ICON_BAT ? BAT_APPEARED : FACE_HIGHLIGHTED);
        }
        MS_ELEM(MS_Record(scene, ICON_CIRCLE)) = CIRCLE_ELEMENT + g_GameLogic.teams[team];
        subs->iconShown = 1;
    }
    setPartTexture(scene, ICON_FACE, FACE_PART, FACE_ELEMENT, inMemRoster[team][slot].stats.CharID);
}

static inline int voiceIsLoaded(int group)
{
    for (int i = 0; i < pushedGroupCount; i++)
        if (pushedGroupIds[i] == group)
            return 1;
    return 0;
}

// Marks everything the match keeps for the replaced players to be loaded again.
static inline void prepareReload(volatile Subs* subs)
{
    int team = subs->team;
    int fielding = team == g_GameLogic.teamFielding;

    for (int slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        if (!isSubbed(subs, slot))
            continue;
        PitcherStats_P1_P2[team][slot].stamina = START_STAMINA;

        // A free model of the old player must not be reused for the new one
        for (int i = 0; i < HUGE_ANIM_OBJECT_COUNT; i++)
            if (poolObject(i)[POOL_TEAM] == team && poolObject(i)[POOL_PLAYER] == slot)
                poolObject(i)[POOL_CHAR_ID] = CHAR_ID_NONE;

        if (!fielding) {
            for (int i = 0; i < RUNNER_SLOTS; i++)
                if (g_Runners[i].rosterID == slot) {
                    initializeInMemRunner(slot, i);
                    releaseAnimObject(FIRST_OFFENCE_ACTOR + i);
                }
            continue;       // the batter's own stats are set by the resume
        }

        // The resume reloads the fielders after a lineup change, so make this count as one
        pauseControl.lineupChanged = 1;
        if (pauseControl.fieldingPositions[slot] == FIELDING_POSITION_PITCHER) {
            pauseControl.pendingPitcher = slot;
            pauseControl.loadedPitcher = NOT_LOADED;
        } else if (pauseControl.fieldingPositions[slot] == FIELDING_POSITION_CATCHER) {
            pauseControl.pendingCatcher = slot;
            pauseControl.loadedCatcher = NOT_LOADED;
        }
    }
    matchHud[ACTORS_LOAD_STEP] = 0;
    loadFlags[2] = 0;       // batter's animations
}

// Runs behind the covered screen. Returns 1 once the game's own resume can run.
static inline int loadSubs(volatile Subs* subs)
{
    switch (subs->step) {
    case SUB_CHOSEN:
        freeUIContainer(PAUSE_UI_CONTAINER);    // as the resume does; the voices must go below it
        prepareReload(subs);
        subs->slot = 0;
        subs->step = SUB_VOICES;
        break;
    case SUB_VOICES: {
        int slot = subs->slot;
        if (slot == PLAYERS_PER_TEAM) {
            subs->step = subs->team == g_GameLogic.teamFielding ? SUB_DONE : SUB_OFFENCE;
            break;
        }
        int voice = findVoiceIndex(inMemRoster[subs->team][slot].stats.CharID);
        if (!isSubbed(subs, slot) || voiceIsLoaded(characterSoundGroupIds[voice])) {
            subs->slot = slot + 1;
            break;
        }
        voiceRosterSlot = subs->team * PLAYERS_PER_TEAM + slot;
        subs->savedItemState = currentDrawingItem->state;
        startAudioFileLoaderTask(voice + VOICE_FILE_BASE, PUSH_CHARACTER_GROUP);
        subs->step = SUB_VOICE_LOADING;
        break;
    }
    case SUB_VOICE_LOADING:
        if (currentDrawingItem->state == 0)
            break;
        currentDrawingItem->state = subs->savedItemState;
        voiceRosterSlot = 0;
        subs->slot = subs->slot + 1;
        subs->step = SUB_VOICES;
        break;
    case SUB_OFFENCE:           // also asks for the next batter's files again
        if (loadRunnerActors())
            subs->step = SUB_BATTER;
        break;
    case SUB_BATTER:
        if (!isSubbed(subs, g_Runners[0].rosterID) || loadBatterActor())
            subs->step = SUB_DONE;
        break;
    }
    if (subs->step != SUB_DONE)
        return 0;
    subs->step = SUB_NONE;
    return 1;
}

// baseballMatchSimulation, in place of its call to pauseMenu_update.
CGECKO(SubInCharacter, .address = 0x8069F6DC, .state = MSSB_GAME, .instruction = "nop",
       .notes = "Replaces a player mid-match with any character. Fielding: pause, open Swap Positions\n"
                "and highlight a player. Batting: pause, and the current batter is shown.\n"
                "Hold L and press X or Y for the next or previous character, or R for another colour.");
void SubInCharacter(void)
{
    static const u8 iconRecords[] = {
        MS_DESC(CIRCLE_ELEMENT, 0, ICON_LAYER, MS_NO_PARENT, SHARED_UI_CONTAINER, 0),
        MS_DESC(CIRCLED_FACE_ELEMENT, 0, ICON_LAYER, MS_NO_PARENT, SHARED_UI_CONTAINER, 0),
        MS_DESC(BAT_ELEMENT, 0, ICON_LAYER, MS_NO_PARENT, HUD_CONTAINER, 0),
        MS_DESC_END
    };
    volatile Subs* subs = &pendingSubs;

    if (g_d_GameSettings.exhibitionMatchInd) {
        int screen = pauseScreen;
        if (screen == SCREEN_FIELDING_RESUME || screen == SCREEN_BATTING_RESUME) {
            if (subs->step != SUB_NONE && !loadSubs(subs))
                return;
        } else if (screen <= SCREEN_LOADING) {
            subs->step = SUB_NONE;
        } else {
            int team = pauseControl.port;
            int slot = highlightedPlayer(team);
            if (slot >= 0) {
                int charID = pickCharacter(&g_ControlsByPort[g_GameLogic.teams[team]],
                                           inMemRoster[team][slot].stats.CharID);
                if (charID >= 0) {
                    chooseSub(subs, team, slot, charID);
                    if (screen == SCREEN_SWAP_POSITIONS)
                        redrawOnSwapScreen(team, slot);
                }
            }
            drawBatterIcon(subs, iconRecords, screen == SCREEN_BATTING_MENU ? slot : -1);
            if ((screen == SCREEN_FIELDING_MENU || screen == SCREEN_BATTING_MENU) &&
                pauseControl.state == MENU_STATE_QUIT)
                undoSubs(subs);
        }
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
