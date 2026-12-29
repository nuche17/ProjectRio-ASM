/*###########################################################
# Captain Crown
###########################################################*/
// Author: Nuche17
// Which slot gets the crown, the borrowed UI records and its coordinates: docs/captain_crown.md
#include "Include/game/UnknownHomes_Game.h"
#include "Include/static/UnknownHomes_Static.h"
#include "Include/game/replay/replay_inputs.h"
#include "Include/Unknown/mb_subfunc.h"
#include "Include/Rio/MenuScene.h"

#define NUM_TEAMS       2
#define NUM_SLOTS       9
#define REL_IN_MATCH    2       // g_d_GameSettings._06: 1 = menus, 2 = match

// The slot, or -1 if it doesn't hold the captain's character (a team drafted with
// No Captains has none).
static int CaptainOrNone(int team, int slot)
{
    if (slot < 0 || slot >= NUM_SLOTS
        || inMemRoster[team][slot].stats.CharID != Static_Stats_Tables.captainSelectedID[team])
        return -1;
    return slot;
}

static int MatchCaptain(int team)
{
    return CaptainOrNone(team, g_GameLogic.Team_CaptainRosterLoc[team]);
}

/* =========================================================================
   The crown on the lineup screens
   ========================================================================= */
#define ELEM_PORTRAIT    0x29       // every record that uses it sets its own texture
#define PORTRAIT_PART    1
#define PORTRAIT_FRAME   5          // the frame where its art is closest to full size
#define TEX_CROWN        134        // white, so the record's colour tints it

#define CROWN_GOLD       0xFFC81EFF
#define CROWN_SHADOW     0x000000D0

// Where the crown sits from its anchor, less the portrait element's own offset.
#define LIST_X           32
#define LIST_Y           20
#define FIELD_X          (-3)
#define FIELD_Y          24

#define PositionOf(team, slot)   VAR_ADDRESS(s8, lineUpInfoStruct_ADDR + (team) * 0x24 + (slot) * 4 + 2)

static u32 F32Bits(int v)
{
    return v < 0 ? MS_F32_NEG(-v) : MS_F32_POS(v);
}

static void MoveToParent(u32 rec, u32 parent)
{
    u32 old = MS_PARENT(rec);
    if (old == parent)
        return;

    if (MS_CHILD(old) == rec)
        MS_CHILD(old) = MS_NEXT(rec);
    else
        for (u32 p = MS_CHILD(old); p != 0; p = MS_NEXT(p))
            if (MS_NEXT(p) == rec)
            {
                MS_NEXT(p) = MS_NEXT(rec);
                break;
            }

    MS_PARENT(rec)   = parent;
    MS_NEXT(rec)     = MS_CHILD(parent);
    MS_CHILD(parent) = rec;
}

static void HoldCrownArt(u32 rec)
{
    MS_OVERRIDE(rec, PORTRAIT_PART) = TEX_CROWN;
    MS_Hold(rec, PORTRAIT_FRAME);
}

// A crown and its shadow on anchor `anchor` of `parent`, from two spare records.
static void DrawCrown(u32 node, int spare, u32 parent, int anchor, int x, int y, int layer)
{
    for (int i = 0; i < 2; i++)     // shadow, then crown
    {
        u32 rec = MS_Record(node, spare + i);

        MoveToParent(rec, parent);
        MS_CHILD(rec)    = 0;       // its scout flags would hang off the crown
        MS_ELEM(rec)     = ELEM_PORTRAIT;
        MS_LAYER(rec)    = layer;
        MS_SUBINDEX(rec) = anchor;
        MS_POSX(rec)     = F32Bits(x + 1 - i);
        MS_POSY(rec)     = F32Bits(y + 1 - i);
        MS_COLOUR(rec)   = i ? CROWN_GOLD : CROWN_SHADOW;
        HoldCrownArt(rec);
        MS_Show(rec);
    }
}

static void CrownTeam(u32 node, int team, int slot, u32 list, u32 field, int spare, int layer)
{
    if (slot < 0 || g_TeamManagement.zMenuActive[team])
    {
        for (int i = 0; i < 4; i++)
            MS_Hide(MS_Record(node, spare + i));
        return;
    }

    DrawCrown(node, spare,     MS_Record(node, list),  NUM_SLOTS - 1 - slot, LIST_X, LIST_Y, layer);
    DrawCrown(node, spare + 2, MS_Record(node, field), NUM_SLOTS - 1 - PositionOf(team, slot),
              FIELD_X, FIELD_Y, layer);
}

// teamManagementGraphics_steadyState: the screen's per-frame function, run from the
// frame after its records are built. The spares are Challenge scout-flag rows, hidden in
// every other mode. The pause menu shows only the team that paused.
CGECKO(CaptainCrown, .address = 0x80060184, .instruction = "stwu r1, -0x40(r1)",
       .notes = "Marks each team's captain with a crown on the batting order screen, in the\n"
                "pause menu's Swap Positions screen and on the at-bat gauge.");
void CaptainCrown(void)
{
    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE)
        return;

    u32 node = MS_CURRENT_NODE;
    if (g_d_GameSettings._06 == REL_IN_MATCH)
    {
        int team = g_TeamManagement.playerWhoPaused;
        CrownTeam(node, team, MatchCaptain(team), 80, 16, 0x134, 6);
        return;
    }

    // Ask the game who it would make captain now, so the crown is right whichever
    // captain code is on, or none.
    setCaptainLocInRoster();
    for (int team = 0; team < NUM_TEAMS; team++)
        CrownTeam(node, team, CaptainOrNone(team, Static_Stats_Tables.capLocationInOrder[team]),
                  0x1A + team, 0xE4 + team, 0x164 + team * 4, 7);
}

/* =========================================================================
   The crown on the at-bat gauge
   ========================================================================= */
#define GAUGE_RECORDS    50         // in either of the game's two lists (batter's hand)
#define GAUGE_MAX_CROWNS 2          // one per team

// Portrait records, whose parents are the frames they sit in
#define GAUGE_NEXT_BATTER 6
#define GAUGE_PITCHER     9
#define GAUGE_BATTER      10

#define GAUGE_X          14
#define GAUGE_Y          53

static int AddGaugeCrown(UIRecordDescriptor* list, int n, int portrait)
{
    for (int i = 0; i < 2; i++, n++)
    {
        memcpy(&list[n], &list[portrait], sizeof(UIRecordDescriptor));
        list[n].elementIndex = ELEM_PORTRAIT;
        list[n].rgba = i ? CROWN_GOLD : CROWN_SHADOW;
        ((u32*)&list[n])[1] = F32Bits(GAUGE_X + 1 - i);
        ((u32*)&list[n])[2] = F32Bits(GAUGE_Y + 1 - i);
    }
    return n;
}

// draw_initStarGaugeHud's call to addGraphicsElementToScene(node, list): make the call
// here with the crowns on the end of the list, so the scene frees them with the rest.
CGECKO(CaptainCrownGauge, .address = 0x806D9970, .instruction = "nop", .state = MSSB_GAME);
void CaptainCrownGauge(void)
{
    READ_GAME_REG(u32, node, 3);
    u32 stock = *(volatile u32*)(_sp + 0x8 + ((4 - 3) << 2));

    UIRecordDescriptor list[GAUGE_RECORDS + GAUGE_MAX_CROWNS * 2 + 1];
    int n = GAUGE_RECORDS;
    memcpy(list, (void*)stock, GAUGE_RECORDS * sizeof(UIRecordDescriptor));

    if (g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME)
    {
        const GameControlsStruct* game = &g_GameLogic;
        int side = game->homeTeamBattingInd_fieldingTeam;
        int next = game->currentBatterPerTeam[side] % NUM_SLOTS + 1;
        int captain = MatchCaptain(game->teamBatting);

        if (g_Pitcher.rosterID == MatchCaptain(game->teamFielding))
            n = AddGaugeCrown(list, n, GAUGE_PITCHER);
        if (g_Batter.rosterID == captain)
            n = AddGaugeCrown(list, n, GAUGE_BATTER);
        else if (game->battingOrderAndPositionMapping[side][next][0] == captain)
            n = AddGaugeCrown(list, n, GAUGE_NEXT_BATTER);
    }
    memcpy(&list[n], (void*)(stock + GAUGE_RECORDS * sizeof(UIRecordDescriptor)), sizeof(UIRecordDescriptor));

    addGraphicsElementToScene((DrawingSceneStruct*)node, list);
    for (int i = GAUGE_RECORDS; i < n; i++)
        HoldCrownArt(MS_Record(node, i));
}
