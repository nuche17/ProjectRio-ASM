/*###########################################################
# Duplicate Characters
###########################################################*/
// Author: LittleCoaks
// Converted from the community gecko code "All Duplicate Characters".
// The taken table, patch sites, the captain re-mark bug and which copy is captain: docs/duplicate_characters.md
#include "Include/game/UnknownHomes_Game.h"
#include "Include/static/UnknownHomes_Static.h"
#include "Include/game/replay/replay_inputs.h"
#include "Include/menus/yd_step.h"
#include "Include/Symbols/dol.h"
#include "Include/Rio/PatchTable.h"

#define TAKEN_TABLE   0x803530F7    // Static_Stats_Tables + 0x4757, 54 bytes
#define TAKEN_COUNT   54            // 0x35 + 1, one byte per character id
#define CHARSEL_SLOTS 0x803C6050    // charSelectStruct + 0x28, 36 bytes
#define CHARSEL_COUNT 36            // 0x23 + 1
#define CAPTAIN_A     0x803C6726    // cursorPositions + 0x02
#define CAPTAIN_B     0x803C672F    // cursorPositions + 0x0B

// menuCtrl->screenCode: 9 = captainSelect, 10 = teamSelect (the draft)
#define MENU_SCREEN   (VAR_ADDRESS(menuControlStruct*, menuControlVariables_ADDR)->currentScreen)
#define SCREEN_CAPTAIN_SELECT 9
#define SCREEN_TEAM_SELECT    10

#define NOP           0x60000000
#define CMPWI_R0_FF   0x2C0000FF    // cmpwi r0, 0xFF   (0xFF = "empty slot")

// (site, original, patched); the REL originals differ from their DOL counterparts
static const RioPatch PATCHES[] = {
    /* --- main.dol: addRemoveCharVariantRelated, five stb sites -------- */
    { 0x80067BAC, 0x98A34757, NOP },          /* stb r5, 0x4757(r3) */
    { 0x80067BC8, 0x98A34757, NOP },
    { 0x80067BE4, 0x98A34757, NOP },
    { 0x80067C00, 0x98A34757, NOP },
    { 0x80067C1C, 0x98A34757, NOP },
    { 0x8004E548, 0xB0080018, NOP },          /* sth r0, 0x18(r8) */
    { 0x8004E6B0, 0x7C003800, CMPWI_R0_FF },  /* cmpw r0, r7 */
    /* --- menus.rel: the same edits on the menu side ------------------- */
    { 0x8064EC28, 0x98E44757, NOP },          /* stb r7, 0x4757(r4) */
    { 0x8064EC38, 0x98E54757, NOP },          /* stb r7, 0x4757(r5) */
    { 0x8064ECE8, 0x98A34757, NOP },          /* stb r5, 0x4757(r3) */
    { 0x806553F8, 0x7C1EF92E, NOP },          /* stwx r0, r30, r31 */
    { 0x806553D4, 0x7C030000, CMPWI_R0_FF },  /* cmpw r3, r0 */
};

CGECKO(DuplicateCharacters, .state = MSSB_MENU,
       .notes = "Allows you to draft any character as many times as you want.\n"
                "Duplicates and colour variants have max chemistry.\n"
                "The first copy of your captain in the batting order is the captain. Move\n"
                "that copy and the captaincy moves with it.");
void DuplicateCharacters()
{
    // a pack may define CGECKO_ACTIVE to a runtime condition before including this file
    bool on = CGECKO_ACTIVE;
    int i;
    u8  cap;

    RioPatch_Apply(PATCHES, RIO_PATCH_COUNT(PATCHES), on);

    if (!on)
        return;

    // clear every "taken" mark (per frame; the table is only read while character select draws)
    for (i = 0; i < TAKEN_COUNT; i++)
        VAR_ADDRESS(u8, TAKEN_TABLE + i) = 0;
    for (i = 0; i < CHARSEL_COUNT; i++)
        VAR_ADDRESS(u8, CHARSEL_SLOTS + i) = 0xFF;

    // re-mark the two captains ONLY on the draft; on the captain screen the cursor holds last time's picks
    if (MENU_SCREEN != SCREEN_TEAM_SELECT)
        return;

    // a cursor slot reads 0xFF until a captain has been picked; only ever mark a real id
    cap = VAR_ADDRESS(u8, CAPTAIN_A);
    if (cap < TAKEN_COUNT)
        VAR_ADDRESS(u8, TAKEN_TABLE + cap) = 1;

    cap = VAR_ADDRESS(u8, CAPTAIN_B);
    if (cap < TAKEN_COUNT)
        VAR_ADDRESS(u8, TAKEN_TABLE + cap) = 1;
}

/* =========================================================================
   Duplicates & variants have chemistry
   (Authors: PeacockSlayer, LittleCoaks -- was the standalone code of that name)
   ========================================================================= */
#define MAX_CHEMISTRY 99
#define END -1

static const s8 kVariantGroups[][6] = {
    { CHAR_ID_KOOPA_GREEN,     CHAR_ID_KOOPA_RED,       END },
    { CHAR_ID_PARATROOPA_RED,  CHAR_ID_PARATROOPA_GREEN, END },
    { CHAR_ID_TOAD_RED,        CHAR_ID_TOAD_BLUE,       CHAR_ID_TOAD_YELLOW,  CHAR_ID_TOAD_GREEN,  CHAR_ID_TOAD_PURPLE, END },
    { CHAR_ID_SHYGUY_RED,      CHAR_ID_SHYGUY_BLUE,     CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN, CHAR_ID_SHYGUY_BLACK, END },
    { CHAR_ID_PIANTA_BLUE,     CHAR_ID_PIANTA_RED,      CHAR_ID_PIANTA_YELLOW, END },
    { CHAR_ID_NOKI_BLUE,       CHAR_ID_NOKI_RED,        CHAR_ID_NOKI_GREEN,   END },
    { CHAR_ID_BRO_HAMMER,      CHAR_ID_BRO_FIRE,        CHAR_ID_BRO_BOOMERANG, END },
    { CHAR_ID_MAGIKOOPA_BLUE,  CHAR_ID_MAGIKOOPA_RED,   CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW, END },
    { CHAR_ID_DRYBONES_GRAY,   CHAR_ID_DRYBONES_GREEN,  CHAR_ID_DRYBONES_RED, CHAR_ID_DRYBONES_BLUE, END },
};

CGECKO(DuplicatesHaveChemistry);
void DuplicatesHaveChemistry(void)
{
    // nothing to undo when OFF: the stock values come back with the next table load
    if (!CGECKO_ACTIVE)
        return;

    // ChemistryTable is one u8 per CHAR_ID, in id order
    #define CHEM(me, other) ((u8*)&Static_Stats_Tables.characterStats[(me) / 9][(me) % 9].chemistry)[other]

    // everyone with a copy of themselves
    for (int id = 0; id < NUM_CHOOSABLE_CHARACTERS; id++)
        CHEM(id, id) = MAX_CHEMISTRY;

    // every variant with every other variant in its group
    for (int g = 0; g < (int)(sizeof(kVariantGroups) / sizeof(kVariantGroups[0])); g++)
        for (const s8* a = kVariantGroups[g]; *a != END; a++)
            for (const s8* b = kVariantGroups[g]; *b != END; b++)
                CHEM(*a, *b) = MAX_CHEMISTRY;
}

/* =========================================================================
   Which copy of the captain is the captain
   (Author: Nuche17)
   ========================================================================= */
// roster slot of the character picked up on the team-management screen
#define PickedUpSlot(team)   VAR_ADDRESS(u8, 0x803CBCCC + (team))
#define CaptainSlot(team)    Static_Stats_Tables.capLocationInOrder[team]

static inline bool IsCaptainCharacter(int team, int slot)
{
    return inMemRoster[team][slot].stats.CharID == Static_Stats_Tables.captainSelectedID[team];
}

// Keep the slot if it still holds the captain's character, else use the first
// copy. False, with the slot untouched, if the team has no copy at all.
static bool ResolveCaptainSlot(int team)
{
    if (CaptainSlot(team) < PLAYERS_PER_TEAM && IsCaptainCharacter(team, CaptainSlot(team)))
        return true;

    for (int slot = 0; slot < PLAYERS_PER_TEAM; slot++)
        if (IsCaptainCharacter(team, slot))
        {
            CaptainSlot(team) = slot;
            return true;
        }
    return false;
}

// setCaptainLocInRoster: the stock loop has no break, so the LAST copy always won.
// The blr returns to the caller, so the stock body never runs.
CGECKO(DuplicateCaptain, .address = 0x80069854, .instruction = "blr");
void DuplicateCaptain(void)
{
    for (int team = 0; team < TEAMS_PER_GAME; team++)
    {
        if (CGECKO_ACTIVE)
        {
            ResolveCaptainSlot(team);
            continue;
        }
        for (int slot = 0; slot < PLAYERS_PER_TEAM; slot++)     // the stock loop
            if (IsCaptainCharacter(team, slot))
                CaptainSlot(team) = slot;
    }
}

// The blr that ends assignBattingOrder: a new lineup, so start from the first copy
// rather than a slot left over from the last game.
CGECKO(DuplicateCaptainReset, .address = 0x80066EA8, .instruction = "blr");
void DuplicateCaptainReset(void)
{
    if (!CGECKO_ACTIVE)
        return;
    for (int team = 0; team < TEAMS_PER_GAME; team++)
    {
        CaptainSlot(team) = PLAYERS_PER_TEAM;
        if (!ResolveCaptainSlot(team))
            CaptainSlot(team) = 0;
    }
}

// teamManagement_pickOrSwapCharacter(charSelected, team): on the second press the two
// batting slots trade places, so the captain goes with whichever of them they were in.
CGECKO(DuplicateCaptainSwap, .address = 0x800471F4, .instruction = "stwu r1, -0x190(r1)");
void DuplicateCaptainSwap(void)
{
    READ_GAME_REG(u32, charSelected, 3);
    u32 team = *(volatile u32*)(_sp + 0x8 + ((4 - 3) << 2));

    team &= 0xFF;
    if (!CGECKO_ACTIVE || (charSelected & 0xFF) == 0 || team >= TEAMS_PER_GAME)
        return;
    // the fielding view trades positions only; batting slots stay put
    if (g_TeamManagement.rosterView[team] != ROSTER_VIEW_BATTING_ORDER)
        return;

    int from = PickedUpSlot(team);
    int to   = g_TeamManagement.teamManagement_cursorPos[team] - 1;
    if (from >= PLAYERS_PER_TEAM || to < 0 || to >= PLAYERS_PER_TEAM)
        return;

    ResolveCaptainSlot(team);       // another code may have just changed the captain
    if (CaptainSlot(team) == from)
        CaptainSlot(team) = to;
    else if (CaptainSlot(team) == to)
        CaptainSlot(team) = from;
}
