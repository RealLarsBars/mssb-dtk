#include "menus/mods_menu/card_themes.h"
#include "main/team_management/orderchange.h"
#include "main/mods/ultimate_team.h"

static BOOL isInTheme(CARD_THEME theme, int number) {
    switch (cardBox_getPosition(number)) {
    case FIELDING_POSITION_PITCHER:
        return theme == CARD_THEME_PITCHERS;
    case FIELDING_POSITION_CATCHER:
        return theme == CARD_THEME_CATCHERS;
    case FIELDING_POSITION_LEFT_FIELD:
    case FIELDING_POSITION_CENTER_FIELD:
    case FIELDING_POSITION_RIGHT_FIELD:
        return theme == CARD_THEME_OUTFIELD;
    }
    return theme == CARD_THEME_INFIELD;
}

static int countCards(CARD_THEME theme, CARD_RARITY rarity) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += isInTheme(theme, i) && cardBox_getRarity(i) == rarity;
    }
    return count;
}

// Some themes have no Bowser, or no singles.
static CARD_RARITY findRarity(CARD_THEME theme, CARD_RARITY rarity) {
    if (countCards(theme, rarity) != 0) {
        return rarity;
    }
    return rarity == CARD_GRAND_SLAM ? CARD_HOME_RUN : rarity == CARD_SINGLE ? CARD_DOUBLE : CARD_SINGLE;
}

static BOOL isInPack(const Card* cards, int count, int number) {
    int i;

    for (i = 0; i < count && cards[i].number != number; i++) {
    }
    return i < count;
}

// A card that the pack doesn't have yet, unless it has all of them
static int pickCard(CARD_THEME theme, CARD_RARITY rarity, const Card* cards, int count) {
    u8 found[CARD_COUNT];
    int foundCount = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (isInTheme(theme, i) && cardBox_getRarity(i) == rarity && !isInPack(cards, count, i)) {
            found[foundCount++] = i;
        }
    }
    return foundCount == 0 ? pickCard(theme, rarity, cards, 0) : found[randRangeInclusive(0, foundCount - 1)];
}

const char* cardThemes_getName(CARD_THEME theme) {
    static const char* const names[CARD_THEME_COUNT] = { "", "Pitcher Pack", "Catcher Pack", "Infield Pack", "Outfield Pack" };

    return names[theme];
}

const char* cardThemes_getHelp(CARD_THEME theme) {
    static const char* const help[CARD_THEME_COUNT] = {
        "",
        "Only cards made for pitching. Every tier is as rare as in the other packs.",
        "Only cards made for catching. Every tier is as rare as in the other packs.",
        "Only cards made for the four infield spots. Every tier is as rare as in the other packs.",
        "Only cards made for the outfield. Every tier is as rare as in the other packs.",
    };

    return help[theme];
}

BOOL cardThemes_openPack(CARD_THEME theme, int profile, Card* cards, u16* dust) {
    int i;

    if (!ultimateTeam_spend(profile, THEME_PACK_PRICE)) {
        return FALSE;
    }
    cardBox_fill();
    cardBox_openPack(cards);
    for (i = 0; i < PACK_SIZE; i++) {
        cards[i].number = pickCard(theme, findRarity(theme, cardBox_getRarity(cards[i].number)), cards, i);
    }
    ultimateTeam_addCards(profile, cards, dust);
    return TRUE;
}

int cardThemes_getOdds(CARD_THEME theme, const Card* card) {
    CARD_RARITY rarity = cardBox_getRarity(card->number);
    f32 chance = 0.0f; // that a pack has any card that turns into one of this rarity
    int odds;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        if (findRarity(theme, cardBox_getRarity(i)) == rarity) {
            Card other;

            other.number = i;
            other.kind = card->kind;
            chance += 1.0f / cardBox_getOdds(&other);
        }
    }
    odds = (int)(countCards(theme, rarity) / chance + 0.5f);
    return odds < 1000 ? odds : (odds + 50) / 100 * 100;
}
