/*###########################################################
# Team Stars on Batting Order
###########################################################*/
// Author: Nuche17
// The borrowed records and the star's element: docs/team_stars_batting_order.md
#include "Include/static/UnknownHomes_Static.h"
#include "Include/Rio/MenuScene.h"

#define NUM_TEAMS       2
#define MAX_STARS       5
#define REL_IN_MATCH    2           // g_d_GameSettings._06: 1 = menus, 2 = match

#define DRAFT_UI_TAG    6           // the draft's container, still loaded on this screen
#define ELEM_TEAM_STAR  0xC         // frames 0-30: the star pops in
#define STAR_FRAME_IN   30

#define REC_SPARE       0x190       // Challenge scout flags, hidden in every other mode
#define REC_PANEL       0           // one per team

// Where the row sits from the panel's anchor
#define ROW_X           107         // centred on the OK button
#define ROW_Y           28
#define STAR_SPACING    20
#define STAR_LAYER      7

#define COLOUR_LIT      0xFFFFFFFF
#define COLOUR_UNLIT    0x303030C0

static u32 F32Bits(int v)
{
    return v < 0 ? MS_F32_NEG(-v) : MS_F32_POS(v);
}

static void MoveToParent(u32 rec, u32 parent)
{
    u32 old = MS_PARENT(rec);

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

static void SetUpStar(u32 rec, u32 panel, int team, int i, int slot)
{
    MoveToParent(rec, panel);
    MS_ELEM(rec)     = ELEM_TEAM_STAR;
    MS_SLOT(rec)     = slot;
    MS_LAYER(rec)    = STAR_LAYER;
    MS_SUBINDEX(rec) = 1 - team;
    MS_POSX(rec)     = F32Bits(ROW_X + i * STAR_SPACING);
    MS_POSY(rec)     = F32Bits(ROW_Y);
    MS_Hold(rec, STAR_FRAME_IN);
}

// teamManagementGraphics_steadyState, each frame. The colour is what tells a lit star
// from an unlit one, so a star that has just been earned pops in as it does in the draft.
CGECKO(TeamStarsBattingOrder, .address = 0x800601A4, .instruction = "lis r4, -0x7FF1",
       .notes = "Shows each team's chemistry stars on the batting order screen.");
void TeamStarsBattingOrder(void)
{
    if (g_d_GameSettings._06 == REL_IN_MATCH || g_d_GameSettings.GameModeSelected == GAME_TYPE_CHALLENGE)
        return;

    int slot = MS_SlotOfTag(DRAFT_UI_TAG);
    if (slot < 0)
        return;

    u32 node = MS_CURRENT_NODE;
    for (int team = 0; team < NUM_TEAMS; team++)
    {
        u32 panel = MS_Record(node, REC_PANEL + team);

        for (int i = 0; i < MAX_STARS; i++)
        {
            u32 rec    = MS_Record(node, REC_SPARE + team * MAX_STARS + i);
            u32 colour = i < Static_Stats_Tables.startingChemStars[team] ? COLOUR_LIT : COLOUR_UNLIT;

            if (MS_PARENT(rec) != panel)
                SetUpStar(rec, panel, team, i, slot);
            else if (MS_COLOUR(rec) != colour)
                MS_Play(rec, colour == COLOUR_LIT ? 0 : STAR_FRAME_IN, colour == COLOUR_LIT ? MS_PLAY_FORWARD : MS_PLAY_STOP);

            MS_COLOUR(rec) = colour;
            MS_StopAt(rec, STAR_FRAME_IN);
            MS_Show(rec);
        }
    }
}
