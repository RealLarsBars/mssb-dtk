#include "menus/mods_menu/card_trade_menu.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_pictures.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_grid.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define SIDES 2
#define NOBODY (-1)
#define MOST_OFFERED 3
#define SLOTS (SIDES * MOST_OFFERED)

// A new profile's first packs have 15 cards. Until it has earned a few more it can't trade, so that nobody makes new
// profiles only for their cards.
#define CARDS_TO_TRADE 20

#define GRID_TEAM 1 // whose places in card_pictures.h the grid has. The offered cards are in those of the first team

#define WINDOW_Y 66.0f
#define WINDOW_WIDTH 300.0f
#define WINDOW_HEIGHT 226.0f
#define CARD_PITCH 90.0f
#define CARD_Y (WINDOW_Y + 112.0f)
#define CARD_SIZE 116.0f
#define TEXT_Y 326.0f

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static BOOL isSeason;
static s8 owners[SIDES]; // profiles, or teams of the season. The second is NOBODY if there is no other one
static Card offers[SIDES][MOST_OFFERED];
static int offerCounts[SIDES];
static int cursor; // a slot
static BOOL isPicking; // the cards of the cursor's side are open
static BOOL isAsking;
static const char* warning;

static int getSide(void) {
    return cursor / MOST_OFFERED;
}

static void deny(const char* reason) {
    warning = reason;
    playModsMenuSound(MENU_SFX_DENIED);
}

static const char* getName(int side) {
    return isSeason ? season.teams[owners[side]].name : profiles_getName(owners[side]);
}

// Whether the owner of a side could be this profile, or this team
static BOOL isPerson(int number) {
    return isSeason ? season.teams[number].player == TOURNAMENT_PLAYER_HUMAN : profiles_isMade(number);
}

static int countOffered(int side, int number, int kind) {
    int count = 0;
    int i;

    for (i = 0; i < offerCounts[side]; i++) {
        count += offers[side][i].number == number && offers[side][i].kind == kind;
    }
    return count;
}

// The copies that are neither on the team nor offered already
static int countFree(int side, const ClubSave* club, int number, int kind) {
    int count = ultimateTeam_getCopies(owners[side], number, (CARD_KIND)kind) - countOffered(side, number, kind);
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        count -= club->players[i].number == number && club->players[i].kind == kind;
    }
    return count;
}

static void changeOwner(int side, int direction) {
    int most = isSeason ? season.rules.teamCount : PROFILE_COUNT;
    int found = owners[side] == NOBODY ? owners[!side] : owners[side];
    int i;

    for (i = 0; i < most; i++) {
        found = (found + most + direction) % most;
        if (found != owners[!side] && isPerson(found)) {
            owners[side] = found;
            break;
        }
    }
    offerCounts[side] = 0;
}

static void open(int first) {
    owners[0] = first;
    owners[1] = NOBODY;
    offerCounts[0] = 0;
    changeOwner(1, 1);
    cursor = 0;
    isPicking = isAsking = FALSE;
    warning = NULL;
}

void cardTradeMenu_open(int profile) {
    isSeason = FALSE;
    open(profile);
    playModsMenuSound(MENU_SFX_OPEN);
}

void cardTradeMenu_openForSeason(int team) {
    isSeason = TRUE;
    open(team);
}

static void loadOffers(int side) {
    int i;

    for (i = 0; i < offerCounts[side]; i++) {
        cardPictures_loadCard(CARD_PLACE(0, side * MOST_OFFERED + i), offers[side][i].number);
    }
}

static void listSeasonCards(int side) {
    u8 offered[MOST_OFFERED] = { FALSE, FALSE, FALSE };
    Card card;
    int i;
    int k;

    cardGrid_start(GRID_TEAM, season.teams[owners[side]].owner - 1);
    for (i = 0; i < cardClub_countSeasonCards(owners[side]); i++) {
        cardClub_readSeasonCard(owners[side], i, &card);
        for (k = 0; k < offerCounts[side]; k++) {
            if (!offered[k] && offers[side][k].number == card.number && offers[side][k].kind == card.kind) {
                offered[k] = TRUE;
                break;
            }
        }
        if (k == offerCounts[side]) {
            cardGrid_add(&card, 1, FALSE);
        }
    }
}

static void listCards(int side, const ClubSave* club) {
    Card card;
    int number;
    int kind;

    cardGrid_start(GRID_TEAM, owners[side]);
    for (number = 0; number < CARD_COUNT; number++) {
        for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
            int count = countFree(side, club, number, kind);

            if (count > 0) {
                card.number = number;
                card.kind = kind;
                cardGrid_add(&card, count, FALSE);
            }
        }
    }
}

static void openPicker(void) {
    int side = getSide();
    ClubSave club;

    if (isSeason) {
        listSeasonCards(side);
    } else {
        ultimateTeam_getClub(owners[side], &club);
        if (!club.hasTeam || ultimateTeam_countForTeam(owners[side]) < CARDS_TO_TRADE) {
            deny("A profile needs 20 cards and a team before it can trade.");
            return;
        }
        listCards(side, &club);
    }
    if (cardGrid_getCount() == 0) {
        deny(isSeason ? "This team has to open its packs first." : "All other cards are on the team.");
        return;
    }
    cardGrid_sort();
    cardGrid_open();
    isPicking = TRUE;
    playModsMenuSound(MENU_SFX_OPEN);
}

static void pick(const Card* card) {
    int side = getSide();
    int slot = cursor % MOST_OFFERED;

    if (slot >= offerCounts[side]) {
        slot = offerCounts[side]++;
    }
    offers[side][slot] = *card;
    cursor = side * MOST_OFFERED + slot;
    loadOffers(side);
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void takeBack(void) {
    int side = getSide();
    int i;

    if (cursor % MOST_OFFERED >= offerCounts[side]) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    offerCounts[side]--;
    for (i = cursor % MOST_OFFERED; i < offerCounts[side]; i++) {
        offers[side][i] = offers[side][i + 1];
    }
    loadOffers(side);
    playModsMenuSound(MENU_SFX_CANCEL);
}

static BOOL hasRoom(int side) {
    int i;

    for (i = 0; i < offerCounts[!side]; i++) {
        const Card* card = &offers[!side][i];

        if (ultimateTeam_getCopies(owners[side], card->number, (CARD_KIND)card->kind) - countOffered(side, card->number, card->kind) +
                countOffered(!side, card->number, card->kind) > MOST_COPIES) {
            return FALSE;
        }
    }
    return TRUE;
}

static void addCopies(int profile, const Card* card, int count) {
    CARD_KIND kind = (CARD_KIND)card->kind;

    ultimateTeam_setCopies(profile, card->number, kind, ultimateTeam_getCopies(profile, card->number, kind) + count);
}

static void swapCards(void) {
    int side;
    int i;

    if (isSeason) {
        for (i = 0; i < offerCounts[0]; i++) {
            cardClub_swapSeasonCards(owners[0], &offers[0][i], owners[1], &offers[1][i]);
        }
        season_keep();
        offerCounts[0] = offerCounts[1] = 0;
        return;
    }
    // First all of them leave, as there is only room for so many copies.
    for (side = 0; side < SIDES; side++) {
        for (i = 0; i < offerCounts[side]; i++) {
            addCopies(owners[side], &offers[side][i], -1);
        }
    }
    for (side = 0; side < SIDES; side++) {
        for (i = 0; i < offerCounts[side]; i++) {
            addCopies(owners[!side], &offers[side][i], 1);
        }
    }
    offerCounts[0] = offerCounts[1] = 0;
}

static void trade(void) {
    if (offerCounts[0] == 0 || offerCounts[1] == 0) {
        deny("Both sides have to put in a card.");
    } else if (isSeason && offerCounts[0] != offerCounts[1]) {
        deny("In a season, both sides give the same number of cards.");
    } else if (!isSeason && (!hasRoom(0) || !hasRoom(1))) {
        deny("Somebody already has 7 copies of a card in this trade.");
    } else if (!isAsking) {
        isAsking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
        return;
    } else {
        swapCards();
        warning = isSeason ? "Done. Look at your lineup before your next game." : "Done. The new cards are in My Cards.";
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
    }
    isAsking = FALSE;
}

BOOL cardTradeMenu_update(u16 pressed, u16 repeated) {
    if (isPicking) {
        switch (cardGrid_update(pressed, repeated)) {
        case CARD_GRID_ACTION_CHOOSE:
            pick(cardGrid_getChosen());
            isPicking = FALSE;
            break;
        case CARD_GRID_ACTION_BACK:
            isPicking = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
            break;
        }
        return FALSE;
    }
    if ((pressed | repeated) != 0) {
        warning = NULL;
        if (pressed != INPUT_BUTTON_START) {
            if (isAsking && (pressed & INPUT_BUTTON_B)) {
                isAsking = FALSE;
                playModsMenuSound(MENU_SFX_CANCEL);
                return FALSE;
            }
            isAsking = FALSE;
        }
    }
    if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    }
    if (owners[1] == NOBODY) {
        return FALSE;
    }
    if (pressed & INPUT_BUTTON_START) {
        trade();
    } else if (pressed & INPUT_BUTTON_A) {
        openPicker();
    } else if (pressed & INPUT_BUTTON_X) {
        takeBack();
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        if (isSeason) {
            changeOwner((pressed & INPUT_TRIGGER_L) ? 0 : 1, 1);
        } else {
            changeOwner(1, (pressed & INPUT_TRIGGER_L) ? -1 : 1);
        }
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        cursor = (cursor + SLOTS + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1)) % SLOTS;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return FALSE;
}

// ---- Drawing ----

static void drawSide(int side, int frame) {
    f32 center = side == 0 ? 164.0f : 476.0f;
    int i;

    menuDraw_window(center - 0.5f * WINDOW_WIDTH, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(getName(side), center - 128.0f, WINDOW_Y + 15.0f, 12.0f, &titleText, MENU_TEXT_LEFT, 150.0f);
    menuDraw_text("gives", center + 128.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < MOST_OFFERED; i++) {
        f32 x = center + (i - 1) * CARD_PITCH;
        int slot = side * MOST_OFFERED + i;
        const Card* card = &offers[side][i];
        CardPose pose;

        if (slot == cursor) {
            screenDraw_rect(x - 44.0f, CARD_Y - 61.0f, 88.0f, 122.0f, 0xFF9A20FF);
        }
        if (i >= offerCounts[side]) {
            screenDraw_rect(x - 41.0f, CARD_Y - 58.0f, 82.0f, 116.0f, 0x0A2250FF);
            menuDraw_text("Add", x, CARD_Y, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
            continue;
        }
        cardDraw_setPose(&pose, x, CARD_Y, CARD_SIZE);
        cardDraw_card(card, CARD_PLACE(0, slot), &pose, frame, 0);
        menuDraw_text(cardDraw_getKindName((CARD_KIND)card->kind), x, CARD_Y + 76.0f, 9.5f, &menuValueText, MENU_TEXT_CENTER, 84.0f);
    }
}

static void writeChosen(char* text) {
    const Card* card = &offers[getSide()][cursor % MOST_OFFERED];

    if (cursor % MOST_OFFERED >= offerCounts[getSide()]) {
        if (isSeason) {
            text = menuFrame_append(text, "Up to three cards each. ");
            if (season_getTrades(&season.rules) == SEASON_TRADES_PLAYOFFS) {
                menuFrame_append(text, "Trades close when the playoffs start.");
            } else {
                menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Trades close after day "), season_getTradeDays(&season.rules)), ".");
            }
        } else {
            menuFrame_append(text, "Up to three cards from each side. Cards on a team stay there.");
        }
        return;
    }
    text = menuFrame_append(menuFrame_append(text, characterNames[cardBox_getCharacter(card->number)]), " - ");
    text = menuFrame_append(menuFrame_append(text, cardDraw_getRarityName(cardBox_getRarity(card->number))), " - ");
    menuFrame_append(text, cardDraw_getKindName((CARD_KIND)card->kind));
}

void cardTradeMenu_draw(int frame) {
    static const FooterItem footer[] = {
        { FOOTER_A, "Pick a Card" }, { FOOTER_X, "Take Back" }, { FOOTER_START, "Trade" }, { FOOTER_B, "Back" },
    };
    static const FooterItem pickFooter[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Offer" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" } };
    char text[96];

    if (isPicking) {
        menuFrame_drawHeader("Pick a Card", ICON_TEAMS);
        menuDraw_text(getName(getSide()), 30.0f, 43.0f, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 180.0f);
        cardGrid_draw(frame);
        menuFrame_drawFooter(pickFooter, ARRAY_COUNT(pickFooter));
        cardGrid_drawLook(frame);
        return;
    }
    menuFrame_drawHeader("Trade Cards", ICON_TEAMS);
    if (owners[1] == NOBODY) {
        menuDraw_text("You need a second profile to trade with.", 320.0f, 200.0f, 13.0f, &menuValueText, MENU_TEXT_CENTER, 600.0f);
        menuFrame_drawFooter(&footer[ARRAY_COUNT(footer) - 1], 1);
        return;
    }
    menuFrame_drawPageArrows();
    drawSide(0, frame);
    drawSide(1, frame);
    writeChosen(text);
    menuDraw_text(text, 320.0f, TEXT_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 600.0f);
    if (isAsking) {
        warning = NULL;
    }
    menuDraw_text(isAsking          ? "Press START again to trade these cards for good."
                  : warning != NULL ? warning
                  : isSeason        ? "L changes the left team, R the right one."
                                    : "L and R change who you trade with.",
                  320.0f, TEXT_Y + 28.0f, 11.0f, isAsking || warning != NULL ? &menuSelectedText : &titleText, MENU_TEXT_CENTER, 600.0f);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}
