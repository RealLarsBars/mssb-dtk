#include "game/mods/game_awards.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_end.h"
#include "game/match_setup/match_loading.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_draw.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "musyx/musyx.h"

#define FEWEST_OUTS 3 // for the pitcher
#define WORST_PITCHER_SCORE (-20) // giving up more than that is nothing to honor
#define NO_SCORE (-1000)

// Pictures of the stat book, which is loaded by now
#define PICTURE_BAR 28 // black, with a light edge and round corners
#define PICTURE_FACES 30
#define PICTURE_CPU 91 // one per port, then one per player
#define PICTURE_PLAYER 95
#define BAR_WIDTH 145
#define BAR_HEIGHT 23
#define BAR_CORNER 8

#define PICTURE_A 147 // of the glyph sheets

#define FIRST_FRAME 75 // when the first card comes in. The banner has landed by then.
#define FRAMES_BETWEEN 15
#define SLIDE_FRAMES 10
#define SLIDE_DISTANCE 40.0f
#define LAST_FRAME (FIRST_FRAME + FRAMES_BETWEEN * AWARD_COUNT)
#define FADE_FRAMES 8

#define CARDS_X 24.0f
#define CARD_Y 296.0f
#define CARD_WIDTH 192.0f
#define CARD_HEIGHT 92.0f
#define CARD_PITCH 200.0f
#define CARD_EDGE 5.0f
#define TITLE_HEIGHT 25.0f
#define FACE_SIZE 46.0f
#define TEXT_LEFT 62.0f
#define TEXT_WIDTH (CARD_WIDTH - TEXT_LEFT - 12.0f)

#define TEXT_LENGTH 32

typedef struct AwardCard {
    s8 team;
    s8 character;
    char text[TEXT_LENGTH];
} AwardCard;

static const char* const titles[AWARD_COUNT] = { "Best Hitter", "Best Pitcher", "Best Glove" };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xDCE0E4FF, FALSE, FALSE };
static const MenuTextStyle nameText = { 0x1E2828FF, 0x1E2828FF, FALSE, FALSE };
static const MenuTextStyle statText = { 0x37413FFF, 0x37413FFF, FALSE, FALSE };

static AwardCard cards[AWARD_COUNT];
static int cardCount;
static int shownFrames;
static int leavingFrames; // 0: they stay

// ---- Who gets them ----

// What each hit, walk and out is worth to a team, about 20 to a run.
static int getHitterScore(const StatisticsBatter* batting) {
    int walks = batting->Walks_4Balls + batting->Walks_Hit;
    int outs = batting->AtBats - batting->Hits;

    if (batting->Hits == 0) {
        return NO_SCORE;
    }
    return 10 * batting->Singles + 16 * batting->Doubles + 22 * batting->Triples + 28 * batting->HomeRuns + 6 * walks +
           4 * batting->BasesStolen + 6 * batting->RBI + 3 * batting->runs - 4 * outs;
}

static int getPitcherScore(const StatisticsPitcher* pitching) {
    int unearned = pitching->runsAllowed - pitching->earnedRunsAllowed;
    int score;

    if (pitching->outsAsPitcher < FEWEST_OUTS) {
        return NO_SCORE;
    }
    score = 2 * pitching->outsAsPitcher + 2 * pitching->strikeouts - 2 * pitching->hitsAllowed -
            (pitching->walks + pitching->battersHit) - 6 * pitching->earnedRunsAllowed - 3 * unearned +
            8 * pitching->wins;
    return score >= WORST_PITCHER_SCORE ? score : NO_SCORE;
}

static int getGloveScore(const StatisticsBatter* fielding) {
    int score = 10 * fielding->BigPlays + 2 * fielding->fielder_playsInvolvedIn - 8 * fielding->runnersAdvancedAgainst;

    return score > 0 ? score : NO_SCORE;
}

static int getScore(GAME_AWARD award, int team, int player) {
    switch (award) {
        case AWARD_HITTER:
            return getHitterScore(&BatterStats_P1_P2[team][player]);
        case AWARD_PITCHER:
            return getPitcherScore(&PitcherStats_P1_P2[team][player]);
        default:
            return getGloveScore(&BatterStats_P1_P2[team][player]);
    }
}

void gameAwards_find(GAME_AWARD award, AwardWinner* winner) {
    // Between two who did as well, the one of the team that won.
    int firstTeam = g_Scores.winnerCd == 1 ? 1 ^ g_GameLogic.team0IsHome : g_GameLogic.team0IsHome;
    int best = NO_SCORE;
    int i;
    int player;

    winner->team = winner->player = -1;
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        for (player = 0; player < PLAYERS_PER_TEAM; player++) {
            int score = getScore(award, firstTeam ^ i, player);

            if (score > best) {
                best = score;
                winner->team = firstTeam ^ i;
                winner->player = player;
            }
        }
    }
}

// ---- What they did ----

static char* writeText(char* out, const char* text) {
    while (*text != '\0') {
        *out++ = *text++;
    }
    *out = '\0';
    return out;
}

static char* writeNumber(char* out, int number) {
    if (number >= 10) {
        out = writeNumber(out, number / 10);
    }
    *out++ = '0' + number % 10;
    *out = '\0';
    return out;
}

static char* writeCount(char* out, int count, const char* what) {
    return writeText(writeNumber(out, count), what);
}

// Like a newspaper: "3-4, 2 HR, 5 RBI"
static void writeHitting(char* out, const StatisticsBatter* batting) {
    out = writeCount(writeCount(out, batting->Hits, "-"), batting->AtBats, "");
    if (batting->HomeRuns != 0) {
        out = writeCount(writeText(out, ", "), batting->HomeRuns, " HR");
    } else if (batting->Triples != 0) {
        out = writeCount(writeText(out, ", "), batting->Triples, " 3B");
    } else if (batting->Doubles != 0) {
        out = writeCount(writeText(out, ", "), batting->Doubles, " 2B");
    }
    if (batting->RBI != 0) {
        writeCount(writeText(out, ", "), batting->RBI, " RBI");
    }
}

static void writePitching(char* out, const StatisticsPitcher* pitching) {
    out = writeNumber(out, pitching->outsAsPitcher / 3);
    if (pitching->outsAsPitcher % 3 != 0) {
        out = writeCount(writeText(out, "."), pitching->outsAsPitcher % 3, "");
    }
    out = writeCount(writeText(out, " IP, "), pitching->strikeouts, " K, ");
    writeCount(out, pitching->earnedRunsAllowed, " ER");
}

static void writeFielding(char* out, const StatisticsBatter* fielding) {
    int plays = fielding->fielder_playsInvolvedIn;

    if (fielding->BigPlays != 0) {
        writeCount(out, fielding->BigPlays, fielding->BigPlays == 1 ? " big play" : " big plays");
    } else {
        writeCount(out, plays, plays == 1 ? " ball fielded" : " balls fielded");
    }
}

static void makeCards(void) {
    int award;

    cardCount = 0;
    for (award = 0; award < AWARD_COUNT; award++) {
        AwardCard* card = &cards[award];
        AwardWinner winner;

        gameAwards_find((GAME_AWARD)award, &winner);
        card->team = winner.team;
        if (winner.team < 0) {
            continue;
        }
        card->character = inMemRoster[winner.team][winner.player].stats.CharID;
        if (card->character < 0 || card->character >= NUM_CHOOSABLE_CHARACTERS) {
            card->team = -1;
            continue;
        }
        cardCount++;
        if (award == AWARD_HITTER) {
            writeHitting(card->text, &BatterStats_P1_P2[winner.team][winner.player]);
        } else if (award == AWARD_PITCHER) {
            writePitching(card->text, &PitcherStats_P1_P2[winner.team][winner.player]);
        } else {
            writeFielding(card->text, &BatterStats_P1_P2[winner.team][winner.player]);
        }
    }
}

// ---- The cards ----

// The stat book's bar, stretched without its corners.
static void drawFrame(f32 x, f32 y) {
    static const u16 columns[4] = { 0, BAR_CORNER, BAR_WIDTH - BAR_CORNER, BAR_WIDTH };
    static const u16 rows[4] = { 0, BAR_CORNER, BAR_HEIGHT - BAR_CORNER, BAR_HEIGHT };
    f32 xs[4];
    f32 ys[4];
    int i;
    int j;

    xs[0] = x;
    xs[1] = x + BAR_CORNER;
    xs[2] = x + CARD_WIDTH - BAR_CORNER;
    xs[3] = x + CARD_WIDTH;
    ys[0] = y;
    ys[1] = y + BAR_CORNER;
    ys[2] = y + CARD_HEIGHT - BAR_CORNER;
    ys[3] = y + CARD_HEIGHT;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            PicturePart part;

            part.left = columns[j];
            part.top = rows[i];
            part.right = columns[j + 1];
            part.bottom = rows[i + 1];
            screenDraw_picturePart(MATCH_UI_TAG_STAT_BOOK, PICTURE_BAR, &part, xs[j], ys[i], xs[j + 1] - xs[j],
                                   ys[i + 1] - ys[i], COLOR_WHITE);
        }
    }
}

static void drawCard(int award, f32 x, f32 y) {
    const AwardCard* card = &cards[award];
    int port = g_GameLogic.teamPort[card->team];
    f32 bodyY = y + TITLE_HEIGHT;
    f32 bodyHeight = CARD_HEIGHT - TITLE_HEIGHT - CARD_EDGE;

    drawFrame(x, y);
    screenDraw_rect(x + CARD_EDGE, bodyY, CARD_WIDTH - 2.0f * CARD_EDGE, bodyHeight, 0xB4B9B4FF);
    menuDraw_text(titles[award], x + 11.0f, y + 14.0f, 10.5f, &titleText, MENU_TEXT_LEFT, 0.0f);
    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, (g_GameLogic.teamIsCPU[card->team] ? PICTURE_CPU : PICTURE_PLAYER) + port,
                    x + CARD_WIDTH - 28.0f, y + 14.0f, 17.0f, 0, COLOR_WHITE);
    screenDraw_icon(MATCH_UI_TAG_STAT_BOOK, PICTURE_FACES + card->character, x + 34.0f, bodyY + 0.5f * bodyHeight,
                    FACE_SIZE, 0, COLOR_WHITE);
    menuDraw_text(characterNames[card->character], x + TEXT_LEFT, bodyY + 21.0f, 11.0f, &nameText, MENU_TEXT_LEFT,
                  TEXT_WIDTH);
    // Twice, for a line as bold as the numbers of the stat book.
    menuDraw_text(card->text, x + TEXT_LEFT, bodyY + 41.0f, 10.0f, &statText, MENU_TEXT_LEFT, TEXT_WIDTH);
    menuDraw_text(card->text, x + TEXT_LEFT + 0.6f, bodyY + 41.0f, 10.0f, &statText, MENU_TEXT_LEFT, TEXT_WIDTH);
}

static void drawCards(void) {
    f32 x = CARDS_X + 0.5f * CARD_PITCH * (AWARD_COUNT - cardCount);
    int frame = shownFrames - FIRST_FRAME;
    int leaving = 255 * (FADE_FRAMES - leavingFrames) / FADE_FRAMES;
    int award;

    if (leavingFrames >= FADE_FRAMES) {
        removeCurrentDrawingItem();
        return;
    }
    if (leavingFrames != 0) {
        leavingFrames++;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    for (award = 0; award < AWARD_COUNT; award++) {
        f32 shown = (f32)frame / SLIDE_FRAMES;

        if (cards[award].team < 0) {
            continue;
        }
        if (shown > 0.0f) {
            if (shown > 1.0f) {
                shown = 1.0f;
            }
            screenDraw_setAlpha(leaving * shown);
            drawCard(award, x, CARD_Y + SLIDE_DISTANCE * (1.0f - shown));
        }
        x += CARD_PITCH;
        frame -= FRAMES_BETWEEN;
    }
    if (shownFrames >= LAST_FRAME) {
        screenDraw_setAlpha(leaving);
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_A, 596.0f, 407.0f, 21.0f, 0, COLOR_WHITE);
    }
}

BOOL gameAwards_show(u32 newButtons) {
    if (g_GameLogic.framesInGameStatusStep <= 1) {
        cardCount = 0;
        shownFrames = 0;
        leavingFrames = 0;
        if (mods_isMatch()) {
            makeCards();
        }
        if (cardCount != 0) {
            menuDraw_init();
            insertSceneTask(drawCards, SCREEN_DRAW_PRIORITY);
        }
    }
    if (cardCount == 0) {
        return TRUE;
    }
    if (leavingFrames != 0) {
        return leavingFrames >= FADE_FRAMES;
    }
    if (shownFrames < LAST_FRAME) {
        shownFrames++;
    } else if (newButtons & INPUT_BUTTON_A) {
        sndFXStartEx(MENU_SFX_CONFIRM, menuFxVolumes[1], SOUND_PAN_CENTER, 0);
        leavingFrames = 1;
    }
    return FALSE;
}
