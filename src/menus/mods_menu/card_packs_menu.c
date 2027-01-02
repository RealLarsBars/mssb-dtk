#include "menus/mods_menu/card_packs_menu.h"
#include "main/frontend/game_settings_init.h"
#include "main/frontend/game_settings_screen.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/start_game.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_pictures.h"
#include "main/mods/card_ratings.h"
#include "main/mods/character_names.h"
#include "main/mods/doubles.h"
#include "main/mods/side_switch.h"
#include "main/mods/menu_frame.h"
#include "main/mods/new_parks.h"
#include "main/mods/rematch.h"
#include "main/mods/saved_teams.h"
#include "menus/mods_menu/season.h"
#include "menus/mods_menu/season_keepsake.h"
#include "main/mods/series.h"
#include "main/mods/stadium_names.h"
#include "main/mods/ultimate_team.h"
#include "main/system/controller.h"
#include "main/system/controller_init.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "math.h"
#include "menus/mods_menu/big_letters.h"
#include "menus/mods_menu/card_binder_menu.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_club_menu.h"
#include "menus/mods_menu/card_grid.h"
#include "menus/mods_menu/card_trade_menu.h"
#include "menus/mods_menu/card_draft_menu.h"
#include "menus/mods_menu/card_fanfare.h"
#include "menus/mods_menu/card_inventory_menu.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/card_turns.h"
#include "menus/mods_menu/menu_keyboard.h"
#include "menus/mods_menu/side_select.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/rematch_teams.h"
#include "menus/system/menu_screen.h"
#include "menus/system/menu_work_buffer.h"
#include "menus/system/yd_step.h"
#include "string.h"

typedef char PicturesFitInTheBuffer[CARD_PICTURES_BYTES + 32 <= sizeof(menuWorkBuffer) ? 1 : -1];

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    ICON_ARROW_UP = 346,
};

typedef enum _CARD_PACKS_STEP {
    CARD_PACKS_STEP_ENTER,
    CARD_PACKS_STEP_OPEN,
    CARD_PACKS_STEP_PICK,   // one of three wrappers
    CARD_PACKS_STEP_TEAR,   // it open
    CARD_PACKS_STEP_CARDS,  // turn them over one by one
    CARD_PACKS_STEP_RESULT, // look at all five
    CARD_PACKS_STEP_HAUL, // the cards of all packs at once
    CARD_PACKS_STEP_TRADE,
    CARD_PACKS_STEP_KEEPSAKE,
    CARD_PACKS_STEP_DRAFT,
    CARD_PACKS_STEP_CLUB, // of a team that keeps its cards
    CARD_PACKS_STEP_CLUB_CARDS,
    CARD_PACKS_STEP_INVENTORY,
    CARD_PACKS_STEP_NO_PROFILE, // of Ultimate Team without a game: somebody has to make one first
    CARD_PACKS_STEP_NAME,
    CARD_PACKS_STEP_TEAM,
    CARD_PACKS_STEP_MATCHUP,
    CARD_PACKS_STEP_LEAVE,
} CARD_PACKS_STEP;

// What the card on top of the pack does. Most cards only turn, show and move.
typedef enum _TOP_CARD {
    TOP_CARD_WAIT,
    TOP_CARD_TURN,
    TOP_CARD_CLUES,  // what is on the other side: the position, then the two best ratings
    TOP_CARD_CHARGE, // something is about to happen
    TOP_CARD_CLIMB,  // the light of the very rare kinds, see card_fanfare.h
    TOP_CARD_REVEAL, // it turns around
    TOP_CARD_POSTER,
    TOP_CARD_SHOW,
    TOP_CARD_MOVE, // to its place in the row
} TOP_CARD;

// The ways to build up to a big card. The same one never comes twice in a row.
typedef enum _CHARGE {
    CHARGE_HEARTBEAT, // the card throbs, faster and faster
    CHARGE_PITCH,     // a ball flies in and knocks the card into a spin
    CHARGE_PEEK,      // the card starts to turn, and goes back
    CHARGE_COUNT
} CHARGE;

typedef enum _SPARKS { SPARKS_EMBERS, SPARKS_CONFETTI, SPARKS_CAMERAS, SPARKS_COUNT } SPARKS;

#define PICK_IN_FRAMES 26
#define PICK_CPU_FRAMES 100
#define TEAR_START 22 // frames until the picked pack is in the middle
#define TEAR_FRAMES 48
#define TEAR_AWAY_FRAMES 52
#define TEAR_X 90.0f // from the middle of the wrapper to its sides
#define TEAR_TOP 107.0f // where it opens
#define TEAR_SHAFTS 9
#define TEAR_SPARKS 26
#define TURN_FRAMES 20
#define TURN_WAIT_FRAMES 26 // before a card turns by itself
#define SHOW_FRAMES 60
#define FAST_SHOW_FRAMES 16
#define MOVE_FRAMES 16
#define CLUES 3 // before the art of a big card
#define DIM_FRAMES 18
#define REVEAL_FRAMES 34
#define PERFECT_AWAY_FRAMES 130 // the top of a pack with nothing but gold cards
#define FLASH_FRAMES 20
#define POSTER_FRAMES 165
#define POSTER_SKIP_FRAMES 30
#define LAND_FRAMES 70
#define FOIL_SHOW_FRAMES 90
#define SPECIAL_SHOW_FRAMES 240
#define SPECIAL_SKIP_FRAMES 30
#define RESULT_CPU_FRAMES 200
#define HAUL_WAIT_FRAMES 45
#define LEAVE_FRAMES 180 // to press B again

#define CARD_X 320.0f
#define CARD_Y 166.0f
#define CARD_HEIGHT 230.0f
#define HERO_Y 196.0f // of a big card
#define HERO_HEIGHT 262.0f
#define ROW_X 95.0f
#define ROW_PITCH 112.5f
#define ROW_Y 348.0f
#define ROW_HEIGHT 106.0f
#define PACK_Y 208.0f
#define PACK_PITCH 168.0f
#define PACK_HEIGHT 230.0f
#define DARKNESS 0x02040C00

static const MenuTextStyle goldText = { 0xFFF0B0FF, 0xEE8A14FF, TRUE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static CARD_PACKS_STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isStartingGame;
static int frame; // since the screen opened
static int timer; // since the step began
static int leaveTimer; // frames left to press B again
static int firstTeam; // opens the first pack
static int packNumber;
static int current; // the team that opens a pack or picks its nine
static u8 clubPacks[TEAMS_PER_GAME]; // how many packs each club has opened here
static int stadium = STADIUM_RANDOM;
static u8 cpuLevel = 1;
static BOOL isDraft; // all cards are for both teams, who take turns picking them
static CardTeam keptTeam; // of the player who opens a pack, as cardTeams has the pack then
static BOOL hasKeptTeam;
static BOOL isTopPack; // it has a card of TOP_CARD_RATING or higher
static BOOL isUltimate; // everybody plays with the cards that they have for good
static BOOL isSeason; // or with those of the season
static BOOL hasClubs; // either of them
static BOOL isSeasonWanted;
static int wantedPackTeam = TOURNAMENT_NOBODY;
static CARD_PACKS_STEP wantedPage; // with that team: its trades or its keepsake, or 0 for its packs
static BOOL isOnlyPage;
static BOOL isOnlyPacks; // of one team of the season, without a game
static BOOL isReward; // after such a game, only to open the packs that it earned
static BOOL isHomeWanted;
static BOOL isHome; // Ultimate Team without a game: only the first team, with the cards of homeProfile
static BOOL isPlayWanted; // go on to the Play Ball page
static s8 homeProfile = PROFILE_NONE;
static s8 lastPicks[PAD_MAX_CONTROLLERS] = { PROFILE_NONE, PROFILE_NONE, PROFILE_NONE, PROFILE_NONE };
static BOOL isReturning; // to the same cards, for the next game of a series
static BOOL isNextGame;
static u8 teamCount = TEAMS_PER_GAME; // who open packs here
static u8 tournamentPlayers; // who make their teams for a tournament, or 0 for a game
static BOOL hasTournamentTeams;
static u8 lastHome; // home_AwaySetting of the game before

typedef enum _HOME_TEAM { HOME_TEAM_LEFT, HOME_TEAM_RANDOM, HOME_TEAM_RIGHT, HOME_TEAM_COUNT } HOME_TEAM;
static u8 homeTeam = HOME_TEAM_RANDOM;   // of the next game
static u8 wantedHome = HOME_TEAM_RANDOM; // what the players chose for a first game, kept for the one after

// The pack that is being opened
static Card* pack;
static BOOL isOpeningAll; // all waiting packs at once
static int haulIndex; // of the very rare card that is shown, in card_grid.h
static u16 packDust[PACK_SIZE]; // what the cards that a profile has no room for turned into
static u32 packSeed; // its sparks and turns are its own
static u8 wrapperKinds[WRAPPERS_SHOWN];
static int cursor; // on the wrappers, then on the cards of the result
static f32 torn;
static f32 tearing; // 0 to 1: whether it tears right now
static f32 wrapperSizes[WRAPPERS_SHOWN];

static TOP_CARD top;
static int cluePosition; // FIELDING_POSITION
static u8 clueRatings[CLUES - 1]; // CARD_RATING
static u8 clueValues[CLUES - 1];
static BOOL hadClues; // before the charge
static int topIndex; // of its card in the pack
static int topTimer;
static BOOL isFast; // START: the cards turn by themselves
static CHARGE charge = CHARGE_COUNT;
static SPARKS sparks;

// ---- Numbers ----

static f32 clamp(f32 value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

static f32 blend(f32 from, f32 to, f32 amount) {
    return from + (to - from) * amount;
}

// Slow at both ends
static f32 ease(f32 amount) {
    amount = clamp(amount);
    return amount * amount * (3.0f - 2.0f * amount);
}

// Fast at first
static f32 easeOut(f32 amount) {
    amount = 1.0f - clamp(amount);
    return 1.0f - amount * amount * amount;
}

// A number from 0 to 1 that stays the same for this pack.
static f32 scatter(int i) {
    u32 value = (packSeed + i) * 0x5D588B65 + 1;

    value = (value ^ value >> 13) * 0x5D588B65;
    return (value >> 16) / 65536.0f;
}

// ---- Players ----

static BOOL isHumanTeam(int team) {
    if (isSeason) {
        return season.teams[cardClub_getSeasonTeam(team)].player == TOURNAMENT_PLAYER_HUMAN;
    }
    if (isHome) {
        return team == 0;
    }
    return team < tournamentPlayers || team == 0 || (doubles_isOn() && doubles_getPlayerCount(1) > 0);
}

static void initTeam(int team) {
    CardTeam* cards = &cardTeams[team];

    memset(cards, 0, sizeof(*cards));
    memset(cards->spots, NO_CARD, sizeof(cards->spots));
    cards->isHuman = isHumanTeam(team);
    cards->profile = PROFILE_NONE;
    if (cards->isHuman) {
        int port = doubles_isOn() ? doubles_getPort(team, 0) : team;
        int profile = isHome ? homeProfile : profiles_getShownForTeam(team);

        cards->profile = profile;
        if (profile != PROFILE_NONE) {
            strcpy(cards->name, profiles_getName(profile));
        } else {
            strcpy(cards->name, "PLAYER 1");
            cards->name[7] += port;
        }
    } else {
        strcpy(cards->name, "CPU");
    }
    if (isSeason) {
        strcpy(cards->name, season.teams[cardClub_getSeasonTeam(team)].name);
    }
}

// Which turn of the team's players it is, for card_turns.h. They only take turns with the packs and in the draft.
static int getMateTurn(void) {
    switch (step) {
    case CARD_PACKS_STEP_PICK:
    case CARD_PACKS_STEP_TEAR:
    case CARD_PACKS_STEP_CARDS:
    case CARD_PACKS_STEP_RESULT:
    case CARD_PACKS_STEP_HAUL:
        if (isHome || isSeason || tournamentPlayers != 0) {
            return CARD_TURNS_SHARED;
        }
        return hasClubs ? clubPacks[current] : packNumber / teamCount;
    case CARD_PACKS_STEP_DRAFT:
        return cardDraftMenu_getMateTurn();
    default:
        return CARD_TURNS_SHARED;
    }
}

static BOOL isMateTurn(void) {
    return cardTurns_hasMates(current) && getMateTurn() != CARD_TURNS_SHARED;
}

// The team, or the one of its players whose turn it is
static const char* getTurnName(void) {
    return isMateTurn() ? cardTurns_getName(current, getMateTurn()) : cardTeams[current].name;
}

// The player whose cards they are opens the first pack.
static void startClubTurns(int team) {
    int i;

    clubPacks[team] = 0;
    cardTurns_start(team, 0);
    for (i = 0; cardTurns_hasMates(team) && i < doubles_getPlayerCount(team); i++) {
        if (profiles_getPicked(doubles_getPort(team, i)) == cardTeams[team].profile) {
            cardTurns_start(team, i);
            break;
        }
    }
}

// What a team's controllers press, or only the one whose turn it is. For the CPU, and for one that was unplugged, everybody else can.
static void getInput(int team, u16* pressed, u16* repeated, u16* held) {
    BOOL isAnyone = isHome || isOnlyPacks || isOnlyPage || !cardTeams[team].isHuman || g_PadInput[team].err == PAD_ERR_NO_CONTROLLER;
    int turnPort = isAnyone ? -1 : cardTurns_getPort(team);
    int port;

    *pressed = *repeated = *held = 0;
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (isAnyone || port == (turnPort >= 0 ? turnPort : team)) {
            // g_PadInput has only the teams'
            const PadInput* pad = isAnyone || turnPort >= 0 ? &g_RealPads[port] : &g_PadInput[port];

            *pressed |= pad->trg;
            *repeated |= pad->rep;
            *held |= pad->hold;
        }
    }
    // Nobody can foresee when a button is pressed, so neither what the next pack holds.
    if (*pressed != 0) {
        menuRandomSeed += OSGetTick();
    }
}

static void rumble(int frames) {
    if (cardTeams[current].isHuman) {
        startRumble(current, frames, 1);
    }
}

// ---- Steps ----

static void setStep(CARD_PACKS_STEP next) {
    step = next;
    timer = leaveTimer = 0;
}

static void setTop(TOP_CARD next) {
    top = next;
    topTimer = 0;
}

static void leave(BOOL isStarting) {
    isStartingGame = isStarting;
    cardTurns_stop();
    setStep(CARD_PACKS_STEP_LEAVE);
    playModsMenuSound(isStarting || isPlayWanted ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(isStarting ? SCENE_TRANSITION_TO_MATCH : SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

// The cards are gone after leaving, so it takes two presses.
static void pressBack(void) {
    if (leaveTimer > 0) {
        leave(FALSE);
    } else {
        leaveTimer = LEAVE_FRAMES;
        playModsMenuSound(MENU_SFX_DENIED);
    }
}

static const char* getLeaveNote(void) {
    return leaveTimer > 0 ? "Press B again to leave. All cards go back in the box." : "";
}

static void startPack(void) {
    int i;
    int j;

    if (!hasClubs) {
        current = (firstTeam + packNumber) % teamCount;
    }
    isTopPack = isUltimate && ultimateTeam_getTopPacks(cardTeams[current].profile) != 0;
    packSeed = menuRandomSeed;
    for (i = 0; i < WRAPPERS_SHOWN; i++) {
        do {
            wrapperKinds[i] = randRangeInclusive(0, (isSeason ? SEASON_WRAPPER_KINDS : WRAPPER_KINDS) - 1);
            for (j = 0; j < i && wrapperKinds[j] != wrapperKinds[i]; j++) {
            }
        } while (j < i);
        wrapperSizes[i] = 0.0f;
    }
    cardPictures_loadWrappers(wrapperKinds);
    isOpeningAll = FALSE;
    cursor = 1;
    torn = 0.0f;
    setStep(CARD_PACKS_STEP_PICK);
}

static void pickPack(void) {
    CardTeam* team = &cardTeams[current];
    int i;

    if (hasClubs) {
        hasKeptTeam = cardClub_loadTeam(current);
        keptTeam = *team;
        team->count = 0; // the team comes back after this
    }
    pack = &team->cards[team->count];
    if (hasClubs) {
        cardClub_openPack(current, pack, packDust);
    } else {
        cardBox_openPack(pack);
    }
    for (i = 0; i < PACK_SIZE; i++) {
        team->places[team->count + i] = CARD_PLACE(current, team->count + i);
        cardPictures_loadCard(team->places[team->count + i], pack[i].number);
    }
    sparks = (SPARKS)randRangeInclusive(0, SPARKS_COUNT - 1);
    setStep(CARD_PACKS_STEP_TEAR);
    playModsMenuSound(MENU_SFX_CONFIRM);
}

// Where a card of the pack would play for the team, or NO_CARD if it is on it already
static int findPlace(int index) {
    const Card* card = &pack[index];
    int onTeam = 0;
    int i;

    if (!hasClubs || !hasKeptTeam) {
        return NO_CARD;
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        onTeam += keptTeam.cards[i].number == card->number && keptTeam.cards[i].kind == card->kind;
    }
    if (cardClub_getCopies(current, card->number, (CARD_KIND)card->kind) <= onTeam) {
        return NO_CARD;
    }
    return cardTeamMenu_findPlace(&keptTeam, card);
}

// Lets a card of the pack play right away. Whoever was there stays in the collection.
static void playCard(int index) {
    int place = findPlace(index);
    CardTeam* team = &cardTeams[current];
    CardTeam opened = *team;

    if (place == NO_CARD) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    keptTeam.cards[keptTeam.spots[place]] = pack[index];
    *team = keptTeam;
    cardClub_keepTeam(current);
    *team = opened;
    playModsMenuSound(MENU_SFX_SCORE_UPDATE);
}

static int getPackPlace(int index) {
    return CARD_PLACE(current, pack - cardTeams[current].cards + index);
}

static BOOL isPackLoaded(void) {
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        if (cardPictures_getCard(getPackPlace(i)) == NULL) {
            return FALSE;
        }
    }
    return TRUE;
}

// Also the better kinds of a gold card
static BOOL isGold(int index) {
    return cardDraw_getMetal(pack[index].number) == CARD_BASE_GOLD;
}

static BOOL isSpecial(int index) {
    return pack[index].kind >= CARD_IN_FORM;
}

// What gets the long reveal
static BOOL isBig(int index) {
    return isGold(index) || isSpecial(index);
}

static BOOL isPerfect(void) {
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        if (!isGold(i)) {
            return FALSE;
        }
    }
    return TRUE;
}

static int getRevealFrames(void) {
    if (isSpecial(topIndex)) {
        return cardFanfare_getTurnFrames((CARD_KIND)pack[topIndex].kind);
    }
    return REVEAL_FRAMES;
}

static BOOL isWrapperReady(void) {
    int i;

    for (i = 0; i < WRAPPERS_SHOWN; i++) {
        if (cardPictures_getWrapper(i) == NULL) {
            return FALSE;
        }
    }
    return cardPictures_isReady();
}

// ---- Ultimate Team and the season ----

static void openClub(void) {
    cardClubMenu_open(current);
    setStep(CARD_PACKS_STEP_CLUB);
}

static BOOL isHomeProfile(void) {
    return homeProfile != PROFILE_NONE && profiles_isMade(homeProfile);
}

// The page shows the cards of the last profile, or else of the first controller that has one.
static void openHome(void) {
    int i;

    teamCount = 1;
    current = 0;
    for (i = 0; i < PAD_MAX_CONTROLLERS && !isHomeProfile(); i++) {
        homeProfile = profiles_getPicked(i);
    }
    for (i = 0; i < PROFILE_COUNT && !isHomeProfile(); i++) {
        homeProfile = i;
    }
    if (isHomeProfile()) {
        initTeam(0);
        openClub();
    } else {
        setStep(CARD_PACKS_STEP_NO_PROFILE);
    }
}

static void notePicks(void) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        lastPicks[i] = profiles_getPicked(i);
    }
}

// Somebody who chose another profile since the last time wants to see that one.
static void followPicks(void) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        int picked = profiles_getPicked(i);

        if (picked != lastPicks[i] && picked != PROFILE_NONE && profiles_isMade(picked)) {
            homeProfile = picked;
            break;
        }
    }
    notePicks();
}

static void changeHomeProfile(int direction) {
    int last = homeProfile;

    do {
        homeProfile = (homeProfile + PROFILE_COUNT + direction) % PROFILE_COUNT;
    } while (!profiles_isMade(homeProfile));
    if (homeProfile == last) {
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    playModsMenuSound(MENU_SFX_CURSOR);
    notePicks(); // this page's choice counts until somebody picks a profile again
    openHome();
}

// In Doubles, a team plays with the cards of one of its players.
static void changeMate(int direction) {
    s8 mates[PAD_MAX_CONTROLLERS];
    int count = profiles_getForTeam(current, mates);
    int i;

    for (i = 0; i < count - 1 && mates[i] != cardTeams[current].profile; i++) {
    }
    cardTeams[current].profile = mates[(i + count + direction) % count];
    strcpy(cardTeams[current].name, profiles_getName(cardTeams[current].profile));
    startClubTurns(current);
    playModsMenuSound(MENU_SFX_CURSOR);
    openClub();
}

BOOL cardPacks_isHome(void) {
    return isHome;
}

// On every page of Ultimate Team without a game, but not while a pack is being opened.
BOOL cardPacks_canChangeProfile(void) {
    if (!isHome) {
        return FALSE;
    }
    switch (step) {
    case CARD_PACKS_STEP_RESULT:
    case CARD_PACKS_STEP_HAUL:
    case CARD_PACKS_STEP_TRADE:
    case CARD_PACKS_STEP_CLUB:
    case CARD_PACKS_STEP_CLUB_CARDS:
    case CARD_PACKS_STEP_INVENTORY:
    case CARD_PACKS_STEP_NO_PROFILE:
    case CARD_PACKS_STEP_TEAM:
        return TRUE;
    default:
        return FALSE;
    }
}

// The page stays open for the new profile. Most of them need a team, and without one it's the first page.
void cardPacks_changeProfile(int profile) {
    CARD_PACKS_STEP page = step;

    if (profile == homeProfile) {
        return;
    }
    if (page == CARD_PACKS_STEP_TEAM) {
        cardClub_keepTeam(current);
    }
    homeProfile = profile;
    openHome();
    if (page == CARD_PACKS_STEP_INVENTORY) {
        cardInventoryMenu_open(current);
        setStep(page);
    } else if (cardClubMenu_hasTeam()) {
        switch (page) {
        case CARD_PACKS_STEP_TRADE:
            cardTradeMenu_open(homeProfile);
            setStep(page);
            break;
        case CARD_PACKS_STEP_CLUB_CARDS:
            cardBinderMenu_open(current);
            setStep(page);
            break;
        case CARD_PACKS_STEP_TEAM:
            cardTeamMenu_open(current, TRUE);
            setStep(page);
            break;
        }
    }
}

// The first controller plays as the profile of the page, unless another one does already.
static void playFromHome(void) {
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS && profiles_getPicked(port) != homeProfile; port++) {
    }
    if (port == PAD_MAX_CONTROLLERS) {
        profiles_pick(0, homeProfile);
    }
    isPlayWanted = TRUE;
    leave(FALSE);
}

static void updateNoProfile(u16 pressed) {
    if (pressed & INPUT_BUTTON_B) {
        leave(FALSE);
    } else if (pressed & INPUT_BUTTON_A) {
        menuKeyboard_open(MENU_KEYBOARD_NAME, "");
        setStep(CARD_PACKS_STEP_NAME);
        playModsMenuSound(MENU_SFX_OPEN);
    }
}

static void updateName(void) {
    int place = profiles_getFree();

    switch (menuKeyboard_update(0)) {
    case MENU_KEYBOARD_OPEN:
        break;
    case MENU_KEYBOARD_DONE:
        profiles_rename(place, menuKeyboard_getText());
        profiles_pick(0, place);
        homeProfile = place;
        playModsMenuSound(MENU_SFX_CONFIRM);
        openHome();
        break;
    case MENU_KEYBOARD_CANCELLED:
        setStep(CARD_PACKS_STEP_NO_PROFILE);
        break;
    }
}

// Everybody without a profile gets the cards of three packs for this game.
static void lendCards(int number) {
    CardTeam* team = &cardTeams[number];
    int i;

    cardBox_fill();
    for (team->count = 0; team->count < TEAM_CARDS; team->count += PACK_SIZE) {
        cardBox_openPack(&team->cards[team->count]);
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        team->places[i] = CARD_PLACE(number, i);
        cardPictures_loadCard(team->places[i], team->cards[i].number);
    }
}

// The packs that a game earned, one team after the other
static void startReward(int team) {
    for (; team < TEAMS_PER_GAME; team++) {
        if (cardClub_exists(team) && cardClub_getPacks(team) > 0) {
            current = team;
            startClubTurns(team);
            startPack();
            return;
        }
    }
    leave(FALSE);
}

static void closePack(void) {
    if (isOnlyPacks) {
        leave(FALSE);
    } else if (isReward) {
        startReward(current + 1);
    } else {
        openClub();
    }
}

// ---- All packs at once ----

// The next one of the very rare cards gets its reveal, up to the best one. Then all cards are on their pages.
static void showNextOfHaul(void) {
    int place = CARD_PLACE(current, PACK_SIZE - 1);

    if (--haulIndex < 0) {
        cardGrid_open();
        setStep(CARD_PACKS_STEP_HAUL);
        return;
    }
    // It is like the last card of a pack.
    pack[PACK_SIZE - 1] = *cardGrid_getCard(haulIndex);
    cardPictures_loadCard(place, pack[PACK_SIZE - 1].number);
    topIndex = PACK_SIZE - 1;
    setTop(TOP_CARD_WAIT);
}

static void openAllPacks(void) {
    CardTeam* team = &cardTeams[current];
    int i;

    isOpeningAll = TRUE;
    pack = team->cards;
    team->count = 0; // the team comes back after this
    cardGrid_start(current, team->profile);
    while (cardClub_getPacks(current) > 0) {
        cardClub_openPack(current, pack, packDust);
        for (i = 0; i < PACK_SIZE; i++) {
            cardGrid_add(&pack[i], 1, cardClub_getCopies(current, pack[i].number, (CARD_KIND)pack[i].kind) == 1);
        }
    }
    cardGrid_sort();
    for (haulIndex = 0; haulIndex < cardGrid_getCount() && cardGrid_getCard(haulIndex)->kind >= CARD_IN_FORM; haulIndex++) {
    }
    isFast = FALSE;
    setStep(CARD_PACKS_STEP_CARDS);
    playModsMenuSound(MENU_SFX_CONFIRM);
    showNextOfHaul();
}

static BOOL canOpenAll(void) {
    return hasClubs && cardClub_getPacks(current) > 1;
}

static void updateHaul(u16 pressed, u16 repeated) {
    if (timer < HAUL_WAIT_FRAMES) {
        return; // for those who press A through the reveals
    }
    if (pressed & INPUT_BUTTON_START) {
        pressed = INPUT_BUTTON_B;
    }
    if (cardGrid_update(pressed, repeated) != CARD_GRID_ACTION_NONE) {
        playModsMenuSound(MENU_SFX_CONFIRM);
        clubPacks[current]++;
        closePack();
    }
}

static void updatePick(u16 pressed, u16 repeated) {
    if (!isWrapperReady()) {
        timer = 0;
        return;
    }
    if (timer == 1) {
        playModsMenuSound(MENU_SFX_OPEN);
    }
    if (pressed & INPUT_BUTTON_B) {
        if (hasClubs) {
            playModsMenuSound(MENU_SFX_CANCEL);
            closePack(); // it stays for later
        } else {
            pressBack();
        }
        return;
    }
    if (timer < PICK_IN_FRAMES) {
        return;
    }
    if (!cardTeams[current].isHuman) {
        if (timer % 30 == 0) {
            cursor = randRangeInclusive(0, WRAPPERS_SHOWN - 1);
            playModsMenuSound(MENU_SFX_CURSOR);
        }
        if (timer >= PICK_CPU_FRAMES || (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START))) {
            pickPack();
        }
    } else if ((pressed & INPUT_BUTTON_X) && canOpenAll()) {
        openAllPacks();
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        pickPack();
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        cursor = (cursor + WRAPPERS_SHOWN + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1)) % WRAPPERS_SHOWN;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateTear(u16 held) {
    f32 old = torn;
    BOOL isTearing = FALSE;

    if (timer < TEAR_START) {
        return;
    }
    if (torn < 1.0f) {
        if (!cardTeams[current].isHuman || (held & INPUT_BUTTON_A)) {
            isTearing = TRUE;
            torn += 1.0f / TEAR_FRAMES;
            if ((int)(torn * 7.0f) != (int)(old * 7.0f)) {
                rumble(3);
                playModsMenuSound(MENU_SFX_TALLY_TICK);
            }
        }
        if (torn >= 1.0f) {
            torn = 1.0f;
            rumble(12);
            playModsMenuSound(MENU_SFX_OPEN);
        }
        tearing = blend(tearing, isTearing, 0.25f);
        return;
    }
    tearing = 0.0f;
    if (torn < 2.0f) {
        torn += 1.0f / (isPerfect() ? PERFECT_AWAY_FRAMES : TEAR_AWAY_FRAMES);
        if (isPerfect() && (int)(torn * 10.0f) != (int)(old * 10.0f)) {
            rumble(8);
            playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        }
    } else if (isPackLoaded()) {
        topIndex = 0;
        isFast = FALSE;
        setStep(CARD_PACKS_STEP_CARDS);
        setTop(TOP_CARD_WAIT);
    }
}

#define CLUE_START 20
#define CLUE_STEP 44
#define CLUE_HIT 7   // when it lands on the card
#define CLUE_STAY 28 // then it flies next to the card
#define CLUE_MOVE 12
#define CLUES_FRAMES (CLUE_START + CLUES * CLUE_STEP + 14)

static void startClues(void) {
    const Card* card = &pack[topIndex];
    StatTable stats;
    CardRatings ratings;
    char positions[CARD_POSITIONS_LENGTH];
    int i;
    int k;

    // The first one that the card names
    cardDraw_writePositions(card, positions);
    for (i = 0; positions[i] != '\0' && positions[i] != ' '; i++) {
    }
    positions[i] = '\0';
    for (cluePosition = 0; strcmp(positions, positionNames[cluePosition]) != 0; cluePosition++) {
    }
    cardDraw_getStats(card, &stats);
    cardRatings_get(&stats, &ratings);
    clueRatings[0] = clueRatings[1] = CARD_RATING_COUNT;
    for (k = 0; k < ARRAY_COUNT(clueRatings); k++) {
        int best = -1;

        for (i = 0; i < CARD_RATING_COUNT; i++) {
            if (i != clueRatings[0] && ratings.values[i] > best) {
                best = ratings.values[i];
                clueRatings[k] = i;
                clueValues[k] = best;
            }
        }
    }
    if (isGold(topIndex)) {
        cardPictures_loadPoster(card->number);
    }
    setTop(TOP_CARD_CLUES);
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void startCharge(void) {
    CHARGE last = charge;

    do {
        charge = (CHARGE)randRangeInclusive(0, CHARGE_COUNT - 1);
    } while (charge == last);
    hadClues = top == TOP_CARD_CLUES;
    if (isGold(topIndex) && !hadClues) {
        cardPictures_loadPoster(pack[topIndex].number);
    }
    setTop(TOP_CARD_CHARGE);
    playModsMenuSound(MENU_SFX_MESSAGE_WAIT);
}

static const u8 heartbeats[] = { 26, 62, 92, 116, 134, 148 };
static const u8 chargeFrames[CHARGE_COUNT] = { 162, 146, 170 };

#define PITCH_START 46
#define PITCH_HIT 74

static void startReveal(void) {
    setTop(TOP_CARD_REVEAL);
    rumble(24);
    playModsMenuSound(MENU_SFX_OPEN);
}

static void updateClimb(void) {
    const Card* card = &pack[topIndex];
    int frames = cardFanfare_updateClimb(card, topTimer);

    if (frames > 0) {
        rumble(frames);
    }
    if (topTimer >= cardFanfare_getClimbFrames(card)) {
        startReveal();
    }
}

static void updateCharge(void) {
    int i;

    switch (charge) {
    case CHARGE_HEARTBEAT:
        for (i = 0; i < ARRAY_COUNT(heartbeats); i++) {
            if (topTimer == heartbeats[i]) {
                rumble(5 + 2 * i);
                playModsMenuSound(MENU_SFX_TALLY_TICK);
            }
        }
        break;
    case CHARGE_PITCH:
        if (topTimer == PITCH_HIT) {
            rumble(20);
            playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        }
        break;
    case CHARGE_PEEK:
        if (topTimer == 24 || topTimer == 82 || topTimer == 138) {
            rumble(topTimer / 12);
            playModsMenuSound(MENU_SFX_CURSOR);
        }
        break;
    }
    if (topTimer >= chargeFrames[charge] && (!isGold(topIndex) || cardPictures_getPoster() != NULL)) {
        if (isSpecial(topIndex)) {
            setTop(TOP_CARD_CLIMB);
        } else {
            startReveal();
        }
    }
}

static int getShowFrames(void) {
    if (isSpecial(topIndex)) {
        return SPECIAL_SHOW_FRAMES;
    }
    if (isGold(topIndex)) {
        return LAND_FRAMES;
    }
    if (pack[topIndex].kind == CARD_FOIL) {
        return FOIL_SHOW_FRAMES;
    }
    return isFast ? FAST_SHOW_FRAMES : SHOW_FRAMES;
}

static void updateCards(u16 pressed) {
    BOOL isNext = (pressed & INPUT_BUTTON_A) != 0;
    int showFrames;
    int rumbleFrames;

    if ((pressed & INPUT_BUTTON_START) && !isFast) {
        isFast = TRUE;
        playModsMenuSound(MENU_SFX_CONFIRM);
    }
    topTimer++;
    switch (top) {
    case TOP_CARD_WAIT:
        if (cardPictures_getCard(getPackPlace(topIndex)) == NULL) {
            topTimer = 0; // only after all packs at once
        } else if (isNext || ((isFast || !cardTeams[current].isHuman) && topTimer >= (isFast ? 6 : TURN_WAIT_FRAMES))) {
            if (isBig(topIndex) && !isFast) {
                startClues();
            } else if (isBig(topIndex)) {
                startCharge();
            } else {
                setTop(TOP_CARD_TURN);
                playModsMenuSound(MENU_SFX_CURSOR);
            }
        }
        break;
    case TOP_CARD_TURN:
        if (topTimer >= TURN_FRAMES) {
            setTop(TOP_CARD_SHOW);
            if (cardDraw_getMetal(pack[topIndex].number) == CARD_BASE_SILVER || pack[topIndex].kind != CARD_NORMAL) {
                rumble(6);
                playModsMenuSound(MENU_SFX_SCORE_UPDATE);
            }
        }
        break;
    case TOP_CARD_CLUES:
        if (topTimer >= CLUE_START + CLUE_HIT && (topTimer - CLUE_START - CLUE_HIT) % CLUE_STEP == 0 &&
            topTimer < CLUE_START + CLUES * CLUE_STEP) {
            rumble(10);
            playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        }
        if (topTimer >= CLUES_FRAMES || (isNext && topTimer > CLUE_START)) {
            startCharge();
        }
        break;
    case TOP_CARD_CHARGE:
        updateCharge();
        break;
    case TOP_CARD_CLIMB:
        updateClimb();
        break;
    case TOP_CARD_REVEAL:
        if (topTimer % 10 == 0) {
            rumble(4);
        }
        if (topTimer >= getRevealFrames()) {
            rumble(30);
            if (isSpecial(topIndex)) {
                playModsMenuSound(MENU_SFX_SCORE_UPDATE);
            }
            setTop(isGold(topIndex) ? TOP_CARD_POSTER : TOP_CARD_SHOW);
        }
        break;
    case TOP_CARD_POSTER:
        if (topTimer == 21) {
            rumble(14); // the lettering lands
        }
        if (topTimer >= POSTER_FRAMES || (topTimer >= POSTER_SKIP_FRAMES && isNext)) {
            setTop(TOP_CARD_SHOW);
        }
        break;
    case TOP_CARD_SHOW:
        showFrames = getShowFrames();
        rumbleFrames = cardFanfare_updateShow(&pack[topIndex], topTimer);
        if (rumbleFrames > 0) {
            rumble(rumbleFrames);
        }
        if (topTimer >= showFrames || (isNext && topTimer >= (isSpecial(topIndex) ? SPECIAL_SKIP_FRAMES : 6))) {
            setTop(TOP_CARD_MOVE);
        }
        break;
    case TOP_CARD_MOVE:
        if (topTimer >= MOVE_FRAMES) {
            if (isOpeningAll) {
                showNextOfHaul();
                break;
            }
            topIndex++;
            setTop(TOP_CARD_WAIT);
            if (topIndex == PACK_SIZE) {
                cardTeams[current].count += PACK_SIZE;
                cursor = PACK_SIZE - 1;
                setStep(CARD_PACKS_STEP_RESULT);
            }
        }
        break;
    }
}

// The CPU's team is ready right away.
static void startTeam(int team) {
    current = team;
    if (team == teamCount && tournamentPlayers != 0) {
        hasTournamentTeams = TRUE;
        leave(FALSE);
    } else if (team == TEAMS_PER_GAME) {
        setStep(CARD_PACKS_STEP_MATCHUP);
    } else if (hasClubs && cardClub_exists(team)) {
        openClub();
    } else if (cardTeams[team].isHuman) {
        if (hasClubs) {
            cardTeamMenu_loadPictures(&cardTeams[team]); // the first team may have used their places
        }
        cardTeamMenu_open(team, FALSE);
        setStep(CARD_PACKS_STEP_TEAM);
    } else if (isSeason) {
        startTeam(team + 1); // its team is ready
    } else {
        cardTeamMenu_pickBest(&cardTeams[team]);
        startTeam(team + 1);
    }
}

static void updateResult(u16 pressed, u16 repeated) {
    if (hasClubs && (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_START))) {
        playModsMenuSound(MENU_SFX_CONFIRM);
        clubPacks[current]++;
        if (!(pressed & INPUT_BUTTON_B) && cardClub_getPacks(current) > 0) {
            startPack();
        } else {
            closePack();
        }
    } else if (hasClubs && (pressed & INPUT_BUTTON_X)) {
        playCard(cursor);
    } else if (pressed & INPUT_BUTTON_B) {
        pressBack();
    } else if ((pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) || (!cardTeams[current].isHuman && timer >= RESULT_CPU_FRAMES)) {
        playModsMenuSound(MENU_SFX_CONFIRM);
        packNumber++;
        if (packNumber == teamCount * PACKS_PER_TEAM && isDraft) {
            cardDraftMenu_open();
            setStep(CARD_PACKS_STEP_DRAFT);
        } else if (packNumber == teamCount * PACKS_PER_TEAM) {
            startTeam(0);
        } else {
            startPack();
        }
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        cursor = (cursor + PACK_SIZE + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1)) % PACK_SIZE;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateTeam(u16 pressed, u16 repeated) {
    BOOL isClub = hasClubs && cardClub_exists(current);

    if ((pressed & INPUT_BUTTON_B) && !cardTeamMenu_takesBack()) {
        if (isClub) {
            cardClub_keepTeam(current);
            openClub();
            playModsMenuSound(MENU_SFX_CANCEL);
        } else {
            pressBack();
        }
    } else if (cardTeamMenu_update(pressed, repeated)) {
        if (isClub) {
            cardClub_keepTeam(current);
        }
        playModsMenuSound(MENU_SFX_CONFIRM);
        if (isHome) {
            openClub();
        } else {
            startTeam(current + 1);
        }
    }
}

static void updateDraft(u16 pressed, u16 repeated) {
    if ((pressed & INPUT_BUTTON_B) && !cardDraftMenu_takesBack()) {
        pressBack();
    } else if (cardDraftMenu_update(pressed, repeated)) {
        startTeam(0);
    }
}

static void changeProfile(int direction) {
    if (isHome) {
        changeHomeProfile(direction);
    } else {
        changeMate(direction);
    }
}

static void updateClub(u16 pressed, u16 repeated) {
    switch (cardClubMenu_update(pressed, repeated)) {
    case CLUB_ACTION_BACK:
        if (current == 0) {
            leave(FALSE);
        } else {
            startTeam(0);
            playModsMenuSound(MENU_SFX_CANCEL);
        }
        break;
    case CLUB_ACTION_PLAY:
        if (isHome) {
            playFromHome();
            break;
        }
        /* fallthrough */
    case CLUB_ACTION_TEAM:
        cardTeamMenu_open(current, TRUE);
        setStep(CARD_PACKS_STEP_TEAM);
        playModsMenuSound(MENU_SFX_CONFIRM);
        break;
    case CLUB_ACTION_OPEN_PACK:
        startPack();
        playModsMenuSound(MENU_SFX_CONFIRM);
        break;
    case CLUB_ACTION_TRADE:
        cardTradeMenu_open(cardTeams[current].profile);
        setStep(CARD_PACKS_STEP_TRADE);
        break;
    case CLUB_ACTION_CARDS:
        cardBinderMenu_open(current);
        setStep(CARD_PACKS_STEP_CLUB_CARDS);
        break;
    case CLUB_ACTION_INVENTORY:
        cardInventoryMenu_open(current);
        setStep(CARD_PACKS_STEP_INVENTORY);
        break;
    case CLUB_ACTION_LAST_PROFILE:
        changeProfile(-1);
        break;
    case CLUB_ACTION_NEXT_PROFILE:
        changeProfile(1);
        break;
    }
}

static void updateMatchup(void) {
    BOOL isCpu = !cardTeams[1].isHuman;
    u16 pressed = 0;
    u16 repeated = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        pressed |= g_RealPads[port].trg;
        repeated |= g_RealPads[port].rep;
    }
    if (pressed & INPUT_BUTTON_B) {
        startTeam(0);
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        leave(TRUE);
    } else if (!isSeason && (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT))) {
        stadium = stadiumNames_getNext(stadium, (repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (isCpu && !isSeason && (pressed & INPUT_BUTTON_X)) {
        cpuLevel = (cpuLevel + 1) % 3;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (!isSeason && (pressed & INPUT_BUTTON_Y)) {
        homeTeam = (homeTeam + 1) % HOME_TEAM_COUNT;
        if (!isNextGame) {
            wantedHome = homeTeam;
        }
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void update(void) {
    u16 pressed;
    u16 repeated;
    u16 held;

    timer++;
    if (leaveTimer > 0) {
        leaveTimer--;
    }
    if (step == CARD_PACKS_STEP_MATCHUP) {
        updateMatchup();
        return;
    }
    if (step == CARD_PACKS_STEP_DRAFT) {
        current = cardDraftMenu_getTeam();
    }
    cardTurns_set(current, getMateTurn());
    getInput(current, &pressed, &repeated, &held);
    switch (step) {
    case CARD_PACKS_STEP_PICK:
        updatePick(pressed, repeated);
        break;
    case CARD_PACKS_STEP_TEAR:
        updateTear(held);
        break;
    case CARD_PACKS_STEP_CARDS:
        updateCards(pressed);
        break;
    case CARD_PACKS_STEP_RESULT:
        updateResult(pressed, repeated);
        break;
    case CARD_PACKS_STEP_DRAFT:
        updateDraft(pressed, repeated);
        break;
    case CARD_PACKS_STEP_CLUB:
        updateClub(pressed, repeated);
        break;
    case CARD_PACKS_STEP_CLUB_CARDS:
        if (isSeason && (pressed & INPUT_BUTTON_X) && !cardBinderMenu_isLooking() && cardClub_getPacks(current) > 0) {
            startPack();
            playModsMenuSound(MENU_SFX_CONFIRM);
        } else if (cardBinderMenu_update(pressed, repeated)) {
            openClub();
        }
        break;
    case CARD_PACKS_STEP_TEAM:
        updateTeam(pressed, repeated);
        break;
    case CARD_PACKS_STEP_HAUL:
        updateHaul(pressed, repeated);
        break;
    case CARD_PACKS_STEP_TRADE:
        if (cardTradeMenu_update(pressed, repeated)) {
            if (isOnlyPage) {
                leave(FALSE);
            } else {
                openClub();
            }
        }
        break;
    case CARD_PACKS_STEP_KEEPSAKE:
        if (seasonKeepsake_update(pressed, repeated)) {
            leave(FALSE);
        }
        break;
    case CARD_PACKS_STEP_INVENTORY:
        if (cardInventoryMenu_update(pressed, repeated)) {
            openClub();
        }
        break;
    case CARD_PACKS_STEP_NO_PROFILE:
        updateNoProfile(pressed);
        break;
    case CARD_PACKS_STEP_NAME:
        updateName();
        break;
    }
}

// ---- Starting the match ----

// The best card that can be a captain, or a random captain who doesn't play. Not `taken`, the CHAR_ID of the other team's
// captain, as both teams would have the same logo.
static int findCaptain(const CardTeam* team, int taken) {
    int found = NO_CARD;
    int captain;
    int place;
    int i;

    for (place = 0; place < PLAYERS_PER_TEAM; place++) {
        int number = team->cards[team->order[place]].number;

        for (i = 0; i < NUM_CAPTAINS; i++) {
            captain = captainIDOrderedOnCapSS[i];
            if (cardBox_getCharacter(number) == captain && captain != taken &&
                (found == NO_CARD || number < team->cards[team->order[found]].number)) {
                found = place;
            }
        }
    }
    if (found != NO_CARD) {
        return found;
    }
    do {
        captain = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
    } while (captain == taken);
    return SAVED_TEAM_WITHOUT + captain;
}

#define KIND_BITS 3

static void makeTeam(const CardTeam* team, int takenCaptain, SavedTeam* made, u32* kinds) {
    int place;

    memset(made, 0, sizeof(*made));
    strcpy(made->name, team->name);
    made->captain = findCaptain(team, takenCaptain);
    *kinds = 0;
    for (place = 0; place < PLAYERS_PER_TEAM; place++) {
        const Card* card = &team->cards[team->order[place]];
        SavedPlayer* player = &made->players[place];
        StatTable stats;

        cardDraw_getStats(card, &stats);
        player->character = stats.CharID;
        player->position = cardTeamMenu_getPosition(team, team->order[place]);
        stats.BattingStance ^= cardTeamMenu_hasOtherHand(team, team->order[place]);
        player->hands = stats.BattingStance + stats.FieldingArm * 2 + SAVED_PLAYER_CARD * (card->number - cardBox_getFirst(stats.CharID));
        *kinds |= (u32)card->kind << KIND_BITS * player->position;
    }
}

void cardPacks_getTeam(int player, SavedTeam* team, u32* kinds) {
    makeTeam(&cardTeams[player], CHAR_ID_NONE, team, kinds);
}

void cardPacks_makeCpuTeam(int number, SavedTeam* team, u32* kinds) {
    CardTeam cards;

    memset(&cards, 0, sizeof(cards));
    cards.profile = PROFILE_NONE;
    memset(cards.spots, NO_CARD, sizeof(cards.spots));
    menuFrame_writeNumber(menuFrame_append(cards.name, "CPU "), number);
    if (!cardBox_hasTeam()) {
        cardBox_fill();
    }
    for (; cards.count < TEAM_CARDS; cards.count += PACK_SIZE) {
        cardBox_openPack(&cards.cards[cards.count]);
    }
    cardTeamMenu_pickBest(&cards);
    makeTeam(&cards, CHAR_ID_NONE, team, kinds);
}

void cardPacks_addBonuses(int matchTeam, const SavedTeam* team, u32 kinds) {
    int i;
    int k;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            const SavedPlayer* player = &team->players[k];
            Card card;

            if (player->position != lineUpInfoStruct[matchTeam][i].fieldingPosition) {
                continue;
            }
            card.number = cardBox_getFirst(player->character) + player->hands / SAVED_PLAYER_CARD;
            card.kind = kinds >> KIND_BITS * player->position & ((1 << KIND_BITS) - 1);
            if (card.kind < CARD_KIND_COUNT) {
                cardBox_addBoost(&inMemRoster[matchTeam][i].stats, &card);
                cardBox_setPlayer(matchTeam, i, &card);
            }
        }
    }
}

// The team that bats first, which is the one that isn't at home
static int pickBattingFirst(void) {
    return homeTeam == HOME_TEAM_RANDOM ? randRangeInclusive(0, 1) : homeTeam == HOME_TEAM_LEFT;
}

static void prepareMatch(void) {
    static const u8 aiLevels[] = { 3, 2, 1 }; // InningSettings.aiDifficulty
    SavedTeam teams[TEAMS_PER_GAME];
    u32 kinds[TEAMS_PER_GAME];
    // The sides may have changed during the last game.
    BOOL isTwoPlayers = isNextGame && doubles_isOn() ? doubles_getPlayerCount(1) != 0 : cardTeams[1].isHuman;
    int team;

    if (isSeason) {
        season_useRules();
    }
    cardBox_startGame();
    makeTeam(&cardTeams[0], CHAR_ID_NONE, &teams[0], &kinds[0]);
    makeTeam(&cardTeams[1], SAVED_TEAM_CAPTAIN(&teams[0]), &teams[1], &kinds[1]);
    matchTeams_use(&teams[0], &teams[1]);
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        cardPacks_addBonuses(team, &teams[team], kinds[team]);
    }
    if (isUltimate) {
        cardBox_startUltimateGame();
    }
    setCaptainLocInRoster();
    g_d_GameSettings.p2_CPU_match_code = isTwoPlayers ? P2_CPU_CODE_2_PLAYER_GAME : P2_CPU_CODE_1_PLAYER_GAME;
    Static_Stats_Tables.playerNumberByPort[0] = 0;
    if (isTwoPlayers) {
        Static_Stats_Tables.playerNumberByPort[1] = 1;
    } else {
        inningSetting.aiDifficulty = aiLevels[cpuLevel];
    }
    setPortOfEachPlayer();
    if (stadium == STADIUM_RANDOM) {
        selectRandomStadium();
    } else {
        newParks_choose(stadium);
    }
    // The rules of the Mods menu
    Static_Stats_Tables.gameSettingsInitialized = FALSE;
    initGameSettingsScreenState();
    gameSettings.step = GAME_SETTINGS_STEP_STADIUM_SELECT; // that screen isn't open
    applyGameSettings();
    if (isNextGame) {
        series_goOn();
        g_d_GameSettings.home_AwaySetting = pickBattingFirst();
    } else if (isSeason) {
        g_d_GameSettings.home_AwaySetting = season_isAtHome(0);
        season_startMatch();
        tournament_startGame();
    } else {
        g_d_GameSettings.home_AwaySetting = pickBattingFirst();
    }
}

// ---- Drawing the packs ----

// So that nobody mixes up the packs that they keep with the others
static const char* getPackName(void) {
    return isTopPack ? "Season Reward" : isUltimate ? "Ultimate Pack" : isSeason ? "Season Pack" : "Superstar Pack";
}

static void drawTitle(const char* title) {
    char text[32];

    menuFrame_drawHeader(title, ICON_TEAMS);
    menuFrame_append(menuFrame_append(text, getTurnName()), isMateTurn() ? "'s turn" : "");
    menuDraw_text(text, 30.0f, 43.0f, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 180.0f);
    if (!hasClubs) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Pack "), packNumber / teamCount + 1), " of 3");
    } else if (isUltimate && step == CARD_PACKS_STEP_RESULT) {
        menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(cardTeams[current].profile)), " dust");
    } else if (isOpeningAll) {
        text[0] = '\0';
    } else {
        menuFrame_append(menuFrame_writeNumber(text, cardClub_getPacks(current)), " waiting");
    }
    menuDraw_text(text, 610.0f, 43.0f, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

// The light in the pack tells a little about what is in it.
static u32 getPackLight(void) {
    int goldCards = 0;
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        goldCards += isGold(i);
    }
    if (isPerfect()) {
        static const u32 colors[] = { 0xFF6E96FF, 0xFFE078FF, 0x78FFA0FF, 0x6EE6FFFF };

        return colors[frame / 5 % ARRAY_COUNT(colors)];
    }
    return goldCards > 1 ? 0xFF7A2CFF : 0xFFCC58FF;
}

static void drawFlash(f32 amount) {
    if (amount > 0.0f) {
        amount = clamp(amount);
        screenDraw_setLight(TRUE);
        screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, COLOR_ALPHA(0xFFF4DC00, (int)(255.0f * amount * amount)));
        screenDraw_setLight(FALSE);
    }
}

static void drawLight(f32 x, f32 y, f32 radius, u32 rgba) {
    screenDraw_setLight(TRUE);
    cardDraw_glow(x, y, radius, rgba);
    screenDraw_setLight(FALSE);
}

// Light shines out of the pack as far as it is open.
static void drawTearLight(f32 x, f32 strength) {
    f32 open = clamp(torn);
    f32 front = x - TEAR_X + 2.0f * TEAR_X * open;
    u32 light = getPackLight();
    int i;

    screenDraw_setLight(TRUE);
    for (i = 0; i < TEAR_SHAFTS; i++) {
        f32 across = 2.0f * (i + 0.5f) / TEAR_SHAFTS - 1.0f;
        f32 foot = x + TEAR_X * across;
        f32 width = TEAR_X / TEAR_SHAFTS * (0.7f + 0.6f * scatter(i + 20));
        f32 reach = (150.0f + 130.0f * scatter(i + 40)) * (0.8f + 0.2f * sin(0.13f * frame + 2.0f * i)) * (0.5f + 0.5f * open + 0.5f * clamp(torn - 1.0f));
        f32 bright = strength * clamp((front - foot) / 24.0f) * (0.6f + 0.25f * sin(0.19f * frame + 3.1f * i));
        f32 lean = 0.55f * across * reach;
        Vec points[4];
        u32 colors[4];

        points[0].x = foot + lean - 3.0f * width;
        points[1].x = foot - width;
        points[2].x = foot + width;
        points[3].x = foot + lean + 3.0f * width;
        points[0].y = points[3].y = TEAR_TOP - reach;
        points[1].y = points[2].y = TEAR_TOP + 2.0f;
        points[0].z = points[1].z = points[2].z = points[3].z = 0.0f;
        colors[0] = colors[3] = COLOR_ALPHA(light, 0);
        colors[1] = colors[2] = COLOR_ALPHA(light, (int)(255.0f * clamp(bright)));
        screenDraw_shape(points, colors, NULL);
    }
    cardDraw_glow(0.5f * (x - TEAR_X + front), TEAR_TOP, 40.0f + 150.0f * open, COLOR_ALPHA(light, (int)(150.0f * strength * open)));
    // Where it tears right now
    cardDraw_glow(front, TEAR_TOP, 34.0f, COLOR_ALPHA(light, (int)(255.0f * tearing)));
    cardDraw_glow(front, TEAR_TOP, 14.0f, COLOR_ALPHA(COLOR_WHITE, (int)(255.0f * tearing)));
    for (i = 0; i < TEAR_SPARKS; i++) {
        f32 way = frame * (0.03f + 0.03f * scatter(i + 60)) + scatter(i + 90);
        f32 side = 150.0f * (scatter(i + 120) - 0.65f);

        way -= (int)way;
        cardDraw_glow(front + side * way, TEAR_TOP - (60.0f + 80.0f * scatter(i + 150)) * way + 170.0f * way * way, 3.5f + 3.0f * scatter(i + 180),
                      COLOR_ALPHA(i % 3 == 0 ? COLOR_WHITE : light, (int)(255.0f * tearing * (1.0f - way))));
    }
    screenDraw_setLight(FALSE);
}

// The cards stay where they are while the empty wrapper drops, open up like a hand of cards and close to the deck.
static void drawCardsOut(f32 way) {
    f32 up = ease(way / 0.75f);
    f32 fan = sin(PI * clamp((way - 0.12f) / 0.88f));
    int i;

    for (i = PACK_SIZE - 1; i >= 0; i--) {
        f32 side = (PACK_SIZE / 2 - i) * fan;
        CardPose pose;

        cardDraw_setPose(&pose, CARD_X + 3.5f * i + 44.0f * side, blend(228.0f, CARD_Y, up) - 2.5f * i + 5.0f * side * side - 14.0f * fan,
                        CARD_HEIGHT * blend(0.88f, 1.0f, up));
        pose.turn = PI;
        pose.tilt = 0.13f * side;
        cardDraw_card(&pack[i], getPackPlace(i), &pose, frame, 0);
    }
}

static void drawOpenPack(int wrapper, CardPose* pose) {
    f32 way = clamp(torn - 1.0f);
    f32 fall = clamp((way - 0.18f) / 0.6f);

    if (torn <= 1.0f) {
        cardDraw_wrapper(wrapper, pose, torn, getPackName());
        if (torn > 0.0f) {
            drawTearLight(pose->x, 1.0f);
        }
        return;
    }
    cardFanfare_drawShine(320.0f, blend(TEAR_TOP, CARD_Y, way), frame, getPackLight(), 1.2f * sin(PI * way));
    drawCardsOut(way);
    pose->y += 430.0f * fall * fall - 10.0f * sin(PI * clamp(way / 0.18f));
    if (fall < 1.0f) {
        cardDraw_wrapper(wrapper, pose, torn, getPackName());
    }
    drawTearLight(320.0f, clamp(1.0f - 2.5f * way));
    drawFlash(0.7f * (1.0f - way / 0.16f));
}

static void writePickHelp(char* text) {
    if (isTopPack) {
        strcpy(text, "One card in this pack is rated 88 or higher.");
    } else if (!cardTeams[current].isHuman) {
        strcpy(text, "The CPU team picks a pack.");
    } else if (!isMateTurn()) {
        strcpy(text, "Pick a pack. All packs have the same odds.");
    } else {
        text = menuFrame_append(menuFrame_append(text, getTurnName()), " picks a pack");
        if (!hasClubs) {
            menuFrame_append(text, isDraft ? " for the draft." : " for the team.");
        } else if (strcmp(getTurnName(), cardTeams[current].name) != 0) {
            menuFrame_append(menuFrame_append(menuFrame_append(text, " for "), cardTeams[current].name), ".");
        } else {
            menuFrame_append(text, ".");
        }
    }
}

static void drawPick(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Choose" }, { FOOTER_A, "Open" }, { FOOTER_B, "Back" } };
    static const FooterItem allFooter[] = { { FOOTER_ARROWS, "Choose" }, { FOOTER_A, "Open" }, { FOOTER_X, "Open All" }, { FOOTER_B, "Back" } };
    BOOL isPicked = step == CARD_PACKS_STEP_TEAR;
    f32 lift = isPicked ? ease((f32)timer / TEAR_START) : 0.0f;
    CardPose pose;
    int turn;

    if (!isWrapperReady()) {
        return;
    }
    // The chosen one is in front of the others.
    for (turn = 1; turn <= WRAPPERS_SHOWN; turn++) {
        int i = (cursor + turn) % WRAPPERS_SHOWN;
        BOOL isChosen = i == cursor;
        f32 in = isPicked ? 1.0f : easeOut((timer - 4 * i) / (f32)(PICK_IN_FRAMES - 8));

        wrapperSizes[i] += ((isChosen ? 1.0f : 0.84f) - wrapperSizes[i]) * 0.2f;
        cardDraw_setPose(&pose, 320.0f + (i - 1) * PACK_PITCH, PACK_Y + 380.0f * (1.0f - in), PACK_HEIGHT * wrapperSizes[i]);
        pose.y += 3.0f * sin(0.05f * frame + 2 * i);
        pose.turn = isChosen ? 0.22f * sin(0.06f * frame) : 0.0f;
        if (isPicked && isChosen) {
            pose.x = blend(pose.x, 320.0f, lift);
            pose.y = blend(pose.y, 214.0f, lift);
            pose.height = blend(pose.height, 276.0f, lift);
            pose.turn = (1.0f - lift) * pose.turn;
            pose.x += (1.0f + 2.0f * torn) * tearing * sin(1.9f * frame);
            screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, COLOR_ALPHA(DARKNESS, (int)(150.0f * lift * clamp(3.0f * (2.0f - torn)))));
            drawOpenPack(i, &pose);
        } else {
            pose.y += 420.0f * lift;
            if (isTopPack) {
                drawLight(pose.x, pose.y, isChosen ? 260.0f : 190.0f, isChosen ? 0xFFC830C0 : 0xFFC83060);
            } else if (isChosen) {
                drawLight(pose.x, pose.y, 190.0f, 0xFFDF8070);
            }
            cardDraw_wrapper(i, &pose, 0.0f, getPackName());
        }
    }
    if (isPicked) {
        static const FooterItem tear[] = { { FOOTER_A, "Hold to tear it open" } };

        if (cardTeams[current].isHuman) {
            if (torn == 0.0f && timer > TEAR_START + 20) {
                menuDraw_text("Hold A to tear it open", 320.0f, 380.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
            }
            menuFrame_drawFooter(tear, ARRAY_COUNT(tear));
        }
        return;
    }
    if (timer >= PICK_IN_FRAMES) {
        char text[64];

        writePickHelp(text);
        menuFrame_drawHelpLines(text, getLeaveNote());
    }
    if (canOpenAll()) {
        menuFrame_drawFooter(allFooter, ARRAY_COUNT(allFooter));
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
}

// Nothing but gold cards: the light of the pack fills the screen while the top flies away.
static void drawPerfectPack(void) {
    f32 word = (torn - 1.1f) * 9.0f;

    if (torn <= 1.0f || !isPerfect()) {
        return;
    }
    cardFanfare_drawShine(320.0f, 214.0f, 2 * frame, getPackLight(), 1.0f);
    if (word > 0.0f) {
        bigLetters_draw("All Gold", 320.0f, 224.0f, 40.0f * blend(2.6f, 1.0f, easeOut(word)), &goldText);
    }
}

// ---- Drawing a big card ----

static void drawBall(f32 x, f32 y, f32 radius, f32 angle) {
    static const u32 colors[4] = { COLOR_WHITE, COLOR_WHITE, COLOR_WHITE, COLOR_WHITE };
    f32 across = 1.4142f * radius;
    Vec points[4];
    int i;

    for (i = 0; i < 4; i++) {
        points[i].x = x + across * cos(angle - 0.5f * PI * i);
        points[i].y = y + across * sin(angle - 0.5f * PI * i);
        points[i].z = 0.0f;
    }
    screenDraw_shape(points, colors, cardPictures_getBall());
}

// How the card on top moves until it turns around. Returns how bright the light behind it is.
static f32 poseCharge(CardPose* pose) {
    f32 build = clamp((f32)topTimer / chargeFrames[charge]);
    f32 pulse = 0.0f;
    f32 t;
    int i;

    pose->turn = PI;
    switch (charge) {
    case CHARGE_HEARTBEAT:
        for (i = 0; i < ARRAY_COUNT(heartbeats); i++) {
            int since = topTimer - heartbeats[i];

            if (since >= 0 && since < 22) {
                pulse = (1.0f - since / 22.0f) * (0.5f + 0.1f * i);
                pose->x += 7.0f * pulse * sin(1.3f * since);
                pose->tilt = 0.03f * pulse * sin(1.3f * since);
                pose->height *= 1.0f + 0.09f * pulse;
            }
        }
        break;
    case CHARGE_PITCH:
        if (topTimer < PITCH_HIT) {
            pose->x += 2.0f * build * sin(1.5f * topTimer);
        } else {
            t = 1.0f - clamp((topTimer - PITCH_HIT) / (f32)(chargeFrames[CHARGE_PITCH] - PITCH_HIT));
            pulse = t;
            pose->turn = PI + 10.0f * PI * (1.0f - t * t);
            pose->height *= 1.0f - 0.28f * sin(PI * t);
            pose->tilt = 0.25f * t * sin(9.0f * t);
        }
        break;
    case CHARGE_PEEK:
        if (topTimer < 76) {
            pose->turn = PI - 0.75f * ease((topTimer - 24) / 20.0f) * ease((76 - topTimer) / 14.0f);
        } else if (topTimer < 138) {
            pose->turn = PI - 1.35f * ease((topTimer - 82) / 24.0f) * ease((138 - topTimer) / 8.0f);
            pose->x += 2.5f * sin(1.4f * topTimer);
            pulse = 0.4f * ease((topTimer - 82) / 24.0f);
        } else {
            t = clamp((topTimer - 138) / (f32)(chargeFrames[CHARGE_PEEK] - 138));
            pose->turn = PI + 6.0f * PI * t * t;
            pulse = t;
        }
        break;
    }
    return 0.75f * build + 0.45f * pulse;
}

static void drawPitch(void) {
    f32 way = (topTimer - PITCH_START) / (f32)(PITCH_HIT - PITCH_START);
    f32 side = scatter(1) < 0.5f ? -1.0f : 1.0f;

    if (way < 0.0f) {
        return;
    }
    if (way < 1.0f) {
        way *= way;
        drawBall(320.0f + side * 300.0f * (1.0f - way), HERO_Y - 150.0f * sin(PI * way) * (1.0f - way) - 60.0f * (1.0f - way), 5.0f + 62.0f * way,
                 0.5f * topTimer);
    } else {
        // It bounces off toward the players.
        way = (topTimer - PITCH_HIT) / 18.0f;
        if (way < 1.0f) {
            drawBall(320.0f - side * 420.0f * way, HERO_Y + 260.0f * way * way, 67.0f + 90.0f * way, 0.5f * topTimer);
        }
    }
}

static void drawSparks(int since, int count) {
    int i;

    for (i = 0; i < count; i++) {
        f32 speed = 0.006f + 0.008f * scatter(3 * i);
        f32 way = since * speed + scatter(3 * i + 1);
        f32 x = 640.0f * scatter(3 * i + 2) + 14.0f * sin(0.05f * since + i);
        int alpha;

        way -= (int)way;
        alpha = 230.0f * (1.0f - way) * clamp(since / 12.0f);
        switch (sparks) {
        case SPARKS_EMBERS:
            drawLight(x, 460.0f - 480.0f * way, 7.0f + 6.0f * scatter(i), COLOR_ALPHA(i % 3 != 0 ? 0xFFB04000 : 0xFFF0B000, alpha));
            break;
        case SPARKS_CONFETTI: {
            static const u32 colors[] = { 0xFF5A5A00, 0xFFD24600, 0x5AD27800, 0x5AAAFF00, 0xF08CFF00 };

            screenDraw_rect(x, 470.0f * way - 12.0f, 3.0f + 4.0f * __fabs(sin(0.15f * since + i)), 7.0f, COLOR_ALPHA(colors[i % ARRAY_COUNT(colors)], 230));
            break;
        }
        case SPARKS_CAMERAS: {
            // Flashes all over the stands
            f32 flash = clamp(1.0f - 7.0f * way);

            drawLight(x, 448.0f * scatter(3 * i + (int)(since * speed + scatter(3 * i + 1)) + 200), 46.0f * flash, COLOR_ALPHA(COLOR_WHITE, (int)(255.0f * flash)));
            break;
        }
        }
    }
}

static void drawPoster(void) {
    const Card* card = &pack[topIndex];
    const SpriteTexObj* poster = cardPictures_getPoster();
    const char* character = characterNames[cardBox_getCharacter(card->number)];
    f32 way = (f32)topTimer / POSTER_FRAMES;
    f32 zoom = scatter(4) < 0.5f ? blend(1.2f, 1.03f, easeOut(way)) : blend(1.03f, 1.16f, way);
    f32 panX = 26.0f * (scatter(5) - 0.5f) * way;
    f32 panY = 20.0f * (scatter(6) - 0.5f) * way;
    f32 word = (topTimer - 14) / 9.0f;
    char text[48];
    Vec points[4];
    u32 colors[4];
    int i;

    if (poster == NULL) {
        return;
    }
    for (i = 0; i < 4; i++) {
        points[i].x = 320.0f + panX + (i < 2 ? -320.0f : 320.0f) * zoom;
        points[i].y = 224.0f + panY + (i == 0 || i == 3 ? -224.0f : 224.0f) * zoom;
        points[i].z = 0.0f;
        colors[i] = COLOR_WHITE;
    }
    screenDraw_shape(points, colors, poster);
    drawSparks(topTimer, 34);

    points[0].x = points[1].x = 0.0f;
    points[2].x = points[3].x = 640.0f;
    points[0].y = points[3].y = 262.0f;
    points[1].y = points[2].y = 448.0f;
    colors[0] = colors[3] = 0x04060C00;
    colors[1] = colors[2] = 0x04060CFF;
    screenDraw_shape(points, colors, NULL);
    // The very rare kinds show their name after the poster.
    if (word > 0.0f && !isSpecial(topIndex)) {
        const char* name = cardDraw_getTierName(card);
        f32 shake = word > 1.0f && word < 3.0f ? 4.0f * (3.0f - word) * sin(1.6f * topTimer) : 0.0f;
        f32 x = 320.0f + shake;
        f32 size = 34.0f;

        // It slams down or comes in from the side.
        if (scatter(7) < 0.6f) {
            size *= blend(3.0f, 1.0f, easeOut(word));
        } else {
            x += 700.0f * (1.0f - easeOut(word)) * (scatter(8) < 0.5f ? -1.0f : 1.0f);
        }
        bigLetters_draw(name, x, 340.0f, size, &goldText);
    }
    if (word > 2.0f) {
        screenDraw_setAlpha((int)(255.0f * clamp(0.5f * (word - 2.0f))));
        menuDraw_text(character, 320.0f, 385.0f, 16.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        screenDraw_setAlpha(255);
    }
}

// ---- Drawing the cards of a pack ----

static f32 getRowX(int index) {
    return ROW_X + ROW_PITCH * index;
}

static void drawRowCard(int index) {
    CardPose pose;

    cardDraw_setPose(&pose, getRowX(index), ROW_Y, ROW_HEIGHT);
    if (index == topIndex - 1 && top == TOP_CARD_WAIT) {
        pose.height *= 1.0f + 0.09f * sin(PI * clamp(topTimer / 9.0f)); // it just landed
    }
    cardDraw_card(&pack[index], getPackPlace(index), &pose, frame, 0);
}

static void drawDeck(int first, f32 y) {
    CardPose pose;
    int i;

    for (i = PACK_SIZE - 1; i >= first; i--) {
        cardDraw_setPose(&pose, CARD_X + 3.5f * (i - first), y - 2.5f * (i - first), CARD_HEIGHT);
        pose.turn = PI;
        cardDraw_card(&pack[i], getPackPlace(i), &pose, frame, 0);
    }
}

// While a card spins, both of its sides look like the back, so that nobody sees it too early. A gold card shows in its last
// half turn, and the very rare kinds only after the flash.
static void hideFront(CardPose* pose) {
    BOOL isHidden = top == TOP_CARD_CLUES || top == TOP_CARD_CHARGE || (top == TOP_CARD_REVEAL && isSpecial(topIndex));

    if (isHidden && cos(pose->turn) > 0.0f) {
        pose->turn += PI;
    }
}

#define CLUES_FADE 14 // frames

// How long ago a clue landed on the card, or below 0
static int getClueAge(int clue, int time) {
    return time - CLUE_START - CLUE_HIT - clue * CLUE_STEP;
}

// The card shakes when a clue lands on it. Returns how bright the light behind it is.
static f32 poseClues(CardPose* pose) {
    f32 light = 0.15f;
    int i;

    for (i = 0; i < CLUES; i++) {
        int age = getClueAge(i, topTimer);

        if (age >= 0 && age < 18) {
            f32 pulse = 1.0f - age / 18.0f;

            pose->height *= 1.0f - 0.07f * pulse;
            pose->tilt = 0.03f * pulse * sin(1.4f * age);
            light += 0.7f * pulse;
        }
    }
    return light;
}

static void drawClues(int time, f32 alpha) {
    static const char* const longNames[PLAYERS_PER_TEAM] = {
        "Pitcher", "Catcher", "First Base", "Second Base", "Third Base", "Shortstop", "Left Field", "Center Field", "Right Field",
    };
    static const f32 places[CLUES][2] = { { 113.0f, HERO_Y }, { 527.0f, HERO_Y - 62.0f }, { 527.0f, HERO_Y + 62.0f } };
    int i;

    for (i = 0; i < CLUES; i++) {
        int age = getClueAge(i, time);
        f32 way = ease((f32)(age - CLUE_STAY) / CLUE_MOVE);
        f32 x = blend(320.0f, places[i][0], way);
        f32 y = blend(HERO_Y, places[i][1], way);
        f32 size = (i == 0 ? 74.0f : 64.0f) * blend(1.0f, 0.72f, way);
        char text[4];
        const char* name;

        if (age < -CLUE_HIT) {
            continue;
        }
        screenDraw_setAlpha((int)(255.0f * alpha * clamp((age + CLUE_HIT + 1) / 4.0f)));
        if (way <= 0.0f) {
            cardDraw_glow(x, y, 120.0f, COLOR_ALPHA(DARKNESS, (int)(230.0f * alpha)));
        }
        if (age < 0) {
            size *= blend(1.0f, 3.2f, (f32)-age / CLUE_HIT); // it comes down from the front
        }
        // 1B alone looks like an 18.
        if (i == 0) {
            strcpy(text, positionNames[cluePosition]);
            name = longNames[cluePosition];
        } else {
            menuFrame_writeNumber(text, clueValues[i - 1]);
            name = cardRatingNames[clueRatings[i - 1]];
        }
        bigLetters_draw(text, x, y - 0.25f * size, size, &goldText);
        menuDraw_text(name, x, y + 0.62f * size, (i == 0 ? 0.25f : 0.42f) * size, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        screenDraw_setAlpha(255);
    }
}

static void drawTopCard(void) {
    const Card* card = &pack[topIndex];
    CARD_BASE metal = cardDraw_getMetal(card->number);
    CARD_KIND kind = (CARD_KIND)card->kind;
    BOOL isHero = isBig(topIndex);
    // The light of its kind, which nobody sees before the climb
    BOOL hasFanfare = (isSpecial(topIndex) && top >= TOP_CARD_REVEAL) || (kind == CARD_FOIL && top == TOP_CARD_SHOW);
    int since = top == TOP_CARD_REVEAL ? -1 : top == TOP_CARD_MOVE ? SPECIAL_SHOW_FRAMES + topTimer : topTimer;
    f32 out = top == TOP_CARD_MOVE ? ease((f32)topTimer / MOVE_FRAMES) : 0.0f;
    f32 dim = 0.0f;
    f32 light = 0.0f;
    int details = 0;
    CardPose pose;

    cardDraw_setPose(&pose, CARD_X, CARD_Y, CARD_HEIGHT);
    if (isHero && top != TOP_CARD_WAIT) {
        f32 in = top == TOP_CARD_CLUES || (top == TOP_CARD_CHARGE && !hadClues) ? ease((f32)topTimer / DIM_FRAMES) : 1.0f;

        pose.y = blend(CARD_Y, HERO_Y, in);
        pose.height = blend(CARD_HEIGHT, HERO_HEIGHT, in);
        dim = in * (1.0f - out);
    }
    switch (top) {
    case TOP_CARD_WAIT:
        pose.turn = PI;
        break;
    case TOP_CARD_TURN:
        pose.turn = PI * (1.0f - ease((f32)topTimer / TURN_FRAMES));
        pose.height *= 1.0f + 0.08f * sin(PI * topTimer / TURN_FRAMES);
        break;
    case TOP_CARD_CLUES:
        pose.turn = PI;
        light = poseClues(&pose);
        break;
    case TOP_CARD_CHARGE:
        light = poseCharge(&pose);
        break;
    case TOP_CARD_CLIMB:
        cardFanfare_drawClimb(card, getPackPlace(topIndex), &pose, topTimer, frame);
        return;
    case TOP_CARD_REVEAL:
        if (isSpecial(topIndex)) {
            cardFanfare_poseTurn(kind, topTimer, &pose);
        } else {
            pose.turn = PI * (1.0f - ease((f32)topTimer / getRevealFrames()));
            pose.height *= 1.0f + 0.25f * topTimer / getRevealFrames();
        }
        light = 1.2f;
        break;
    case TOP_CARD_SHOW:
        details = 255.0f * clamp(topTimer / 8.0f);
        if (isHero) {
            // It lands on the page from the front.
            pose.height *= 1.0f + 0.25f * (1.0f - easeOut(topTimer / 9.0f)) - 0.035f * sin(PI * clamp((topTimer - 6) / 12.0f));
        }
        light = isHero ? 0.8f : metal == CARD_BASE_SILVER || kind == CARD_FOIL ? 0.6f * (1.0f - clamp(topTimer / 40.0f)) : 0.0f;
        break;
    case TOP_CARD_MOVE:
        details = 255.0f * clamp(1.0f - topTimer / 5.0f);
        light = isHero ? 0.8f * (1.0f - out) : 0.0f;
        break;
    }
    hideFront(&pose);
    if (dim > 0.0f) {
        screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, COLOR_ALPHA(DARKNESS, (int)(222.0f * dim)));
    }
    pose.x = blend(pose.x, getRowX(topIndex), out);
    pose.y = blend(pose.y, ROW_Y, out);
    pose.height = blend(pose.height, ROW_HEIGHT, out);
    if (hasFanfare) {
        cardFanfare_drawBehind(card, &pose, since, frame, clamp(light));
    } else if (light > 0.0f) {
        if (isHero) {
            cardFanfare_drawShine(pose.x, pose.y, frame, 0xFFB84000, clamp(light));
        }
        drawLight(pose.x, pose.y, 160.0f + 130.0f * light,
                  COLOR_ALPHA(isHero ? 0xFFA02800 : cardDraw_getColor(card), (int)(170.0f * clamp(light))));
    }
    if (top == TOP_CARD_SHOW && !isHero && metal >= CARD_BASE_BRONZE) {
        cardFanfare_drawPop(pose.x, pose.y, topTimer, metal == CARD_BASE_SILVER ? 14 : 0, cardDraw_getColor(card));
    }
    cardDraw_card(card, getPackPlace(topIndex), &pose, frame, details);
    if (top == TOP_CARD_CLUES) {
        drawClues(topTimer, 1.0f);
    } else if (top == TOP_CARD_CHARGE && hadClues && topTimer < CLUES_FADE) {
        drawClues(CLUES_FRAMES, 1.0f - topTimer / (f32)CLUES_FADE);
    }
    if (top == TOP_CARD_SHOW && (metal >= CARD_BASE_SILVER || card->kind != CARD_NORMAL)) {
        cardDraw_sheen(&pose, (topTimer - 6) / 26.0f, 190);
    }
    if (hasFanfare) {
        cardFanfare_drawInFront(card, &pose, since, frame, clamp(light));
    }
    if (top == TOP_CARD_SHOW && isSpecial(topIndex)) {
        cardFanfare_drawName(kind, 374.0f, topTimer);
    }
    if (top == TOP_CARD_CHARGE && charge == CHARGE_PITCH) {
        drawPitch();
        drawFlash(0.8f * (1.0f - (topTimer - PITCH_HIT) / 10.0f) * (topTimer >= PITCH_HIT));
    }
}

static void drawCards(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Turn over" }, { FOOTER_START, "Turn over all" } };
    int i;

    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (top == TOP_CARD_POSTER) {
        drawPoster();
        drawFlash(1.0f - (f32)topTimer / FLASH_FRAMES);
        return;
    }
    for (i = 0; i < topIndex && !isOpeningAll; i++) {
        drawRowCard(i);
    }
    drawDeck(topIndex + 1, CARD_Y);
    if (top == TOP_CARD_WAIT && isBig(topIndex)) {
        // Something is different about this one.
        f32 leak = clamp(topTimer / 24.0f) * (0.7f + 0.3f * sin(0.12f * topTimer));

        cardFanfare_drawShine(CARD_X, CARD_Y, frame, 0xFFB84000, 0.45f * leak);
        drawLight(CARD_X, CARD_Y, 210.0f, COLOR_ALPHA(0xFFB84000, (int)(190.0f * leak)));
    }
    drawTopCard();
    if (top == TOP_CARD_REVEAL) {
        drawFlash((topTimer - getRevealFrames() + 9) / 8.0f);
    } else if (top == TOP_CARD_SHOW && isBig(topIndex) && !isGold(topIndex)) {
        drawFlash(1.0f - (f32)topTimer / FLASH_FRAMES);
    } else if (top == TOP_CARD_SHOW && isGold(topIndex)) {
        screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, COLOR_ALPHA(DARKNESS, (int)(255.0f * clamp(1.0f - topTimer / 8.0f))));
    }
}

static void drawResult(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Look" }, { FOOTER_A, "Go on" }, { FOOTER_B, "Back" } };
    static FooterItem placeFooter[] = {
        { FOOTER_ARROWS, "Look" }, { FOOTER_X, NULL }, { FOOTER_A, "Go on" }, { FOOTER_B, "Back" },
    };
    const Card* card = &pack[cursor];
    int place = findPlace(cursor);
    CARD_BASE base = cardDraw_getBase(card);
    CardPose pose;
    char text[48];
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        if (i == cursor) {
            screenDraw_rect(getRowX(i) - 41.0f, ROW_Y - 56.0f, 82.0f, 112.0f, 0xFF9A20FF);
        }
        drawRowCard(i);
    }
    cardDraw_glow(CARD_X, CARD_Y, 190.0f, COLOR_ALPHA(cardDraw_getColor(card), 90));
    cardDraw_setPose(&pose, CARD_X, CARD_Y, CARD_HEIGHT);
    cardDraw_card(card, getPackPlace(cursor), &pose, frame, 255);
    if (base >= CARD_BASE_SILVER) {
        cardDraw_sheen(&pose, (frame % 150) / 40.0f, 150);
    }

    menuDraw_text(cardDraw_getTierName(card), 126.0f, 130.0f, 17.0f, base >= CARD_BASE_GOLD ? &goldText : &menuValueText, MENU_TEXT_CENTER, 200.0f);
    if (!isTopPack) { // which has odds of its own
        cardDraw_writeOdds(card, text);
        menuDraw_text(text, 126.0f, 158.0f, 9.5f, &menuValueText, MENU_TEXT_CENTER, 200.0f);
    }
    if (card->kind != CARD_NORMAL) {
        menuDraw_text(cardDraw_getStyleName(card), 514.0f, 172.0f, 14.0f, &goldText, MENU_TEXT_CENTER, 200.0f);
    }
    if (leaveTimer > 0) {
        menuDraw_text(getLeaveNote(), 320.0f, 291.0f, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 560.0f);
    }
    if (isUltimate && packDust[cursor] != 0) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "You have enough. "), packDust[cursor]), " dust");
    } else if (hasClubs) {
        int copies = cardClub_getCopies(current, card->number, (CARD_KIND)card->kind);

        if (copies > 1) {
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "You have "), copies), " of this card now");
        } else {
            strcpy(text, "A new card for you");
        }
    } else if (packNumber + 1 == teamCount * PACKS_PER_TEAM) {
        strcpy(text, "All packs are open.");
    } else {
        int next = (current + 1) % teamCount;

        strcpy(text, tournamentPlayers != 0 ? cardTeams[next].name : cardTurns_getName(next, (packNumber + 1) / teamCount));
        strcat(text, " opens the next pack.");
    }
    menuDraw_text(text, 514.0f, 144.0f, 9.5f, &quietText, MENU_TEXT_CENTER, 200.0f);
    if (place != NO_CARD) {
        menuFrame_append(menuFrame_append(text, "Play at "), positionNames[place]);
        placeFooter[1].text = text;
        menuFrame_drawFooter(placeFooter, ARRAY_COUNT(placeFooter));
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
}

static void drawHaul(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Go on" }, { FOOTER_Y, "Look" } };

    cardGrid_draw(frame);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    cardGrid_drawLook(frame);
}

// ---- Drawing the matchup ----

#define HOME_Y 372.0f
#define LEVEL_Y 399.0f

// A button's choices, in a row
static void drawChoice(const char* button, const char* name, const char* const* choices, int chosen, f32 y) {
    int i;

    menuDraw_text(button, 118.0f, y, 13.0f, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(name, 182.0f, y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    menuDraw_pill(190.0f, y, 260.0f, 26.0f, 0x10588EFF);
    for (i = 0; i < 3; i++) {
        f32 x = 320.0f + (i - 1) * 82.0f;

        if (i == chosen) {
            menuDraw_orangePill(x - 38.0f, y, 76.0f, 20.0f);
        }
        menuDraw_text(choices[i], x, y, 10.0f, &menuValueText, MENU_TEXT_CENTER, 66.0f);
    }
}

static void drawHomeTeam(void) {
    const char* choices[HOME_TEAM_COUNT];

    choices[HOME_TEAM_LEFT] = cardTeams[0].name;
    choices[HOME_TEAM_RANDOM] = "Random";
    choices[HOME_TEAM_RIGHT] = cardTeams[1].name;
    drawChoice("Y", "HOME", choices, homeTeam, HOME_Y);
    menuDraw_text("bats last", 458.0f, HOME_Y, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
}

static void drawMatchup(void) {
    static const char* const levels[] = { "Weak", "Normal", "Strong" };
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Stadium" }, { FOOTER_Y, "Home Team" }, { FOOTER_A, "Play Ball" }, { FOOTER_B, "Back" },
    };
    static const FooterItem cpuFooter[] = {
        { FOOTER_ARROWS, "Stadium" }, { FOOTER_Y, "Home" }, { FOOTER_X, "CPU" }, { FOOTER_A, "Play Ball" }, { FOOTER_B, "Back" },
    };

    menuFrame_drawHeader(isSeason ? "Season Game" : isUltimate ? "Ultimate Team" : "Card Packs", ICON_TEAMS);
    cardTeamMenu_drawTeam(0, 14.0f);
    cardTeamMenu_drawTeam(1, 626.0f - CARD_TEAM_WIDTH);
    menuDraw_pill(190.0f, 338.0f, 260.0f, 28.0f, 0x10588EFF);
    if (!isSeason) { // its schedule has the stadium
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, 175.0f, 338.0f, 17.0f, 3, COLOR_WHITE);
        screenDraw_icon(GLYPHS, ICON_ARROW_UP, 465.0f, 338.0f, 17.0f, 1, COLOR_WHITE);
    }
    menuDraw_text(stadiumNames_get(stadium), 320.0f, 338.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 230.0f);
    if (isSeason) {
        char text[64];

        menuFrame_append(menuFrame_append(text, cardTeams[season_isAtHome(1)].name), " is at home, so they bat last.");
        menuFrame_drawHelpLines(text, "");
        menuFrame_drawFooter(&footer[2], ARRAY_COUNT(footer) - 2);
    } else if (cardTeams[1].isHuman) {
        drawHomeTeam();
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    } else {
        drawHomeTeam();
        drawChoice("X", "CPU", levels, cpuLevel, LEVEL_Y);
        menuFrame_drawFooter(cpuFooter, ARRAY_COUNT(cpuFooter));
    }
}

static void drawNoProfile(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Make a Profile" }, { FOOTER_B, "Back" } };

    menuFrame_drawHeader("Ultimate Team", ICON_TEAMS);
    menuDraw_window(90.0f, 120.0f, 460.0f, 150.0f);
    menuDraw_text("Your Own Cards", 320.0f, 172.0f, 18.0f, &goldText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("A profile keeps your cards, packs and team.", 320.0f, 204.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("Make one to get your first 3 packs.", 320.0f, 224.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

static void drawName(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Type" }, { FOOTER_B, "Delete" }, { FOOTER_START, "Done" } };

    menuFrame_drawHeader("Name Your Profile", ICON_TEAMS);
    menuKeyboard_draw();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelp("Name", "Your cards, stats and achievements are kept under\nthis name.", "");
}

static void drawTask(void) {
    static CARD_PACKS_STEP shown; // stays while the screen fades out

    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    if (step != CARD_PACKS_STEP_LEAVE) {
        shown = step;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    switch (shown) {
    case CARD_PACKS_STEP_PICK:
        drawTitle(isUltimate ? "Ultimate Team Packs" : isSeason ? "Season Packs" : "Choose a Pack");
        drawPick();
        break;
    case CARD_PACKS_STEP_TEAR:
        drawTitle(isUltimate ? "Ultimate Team Packs" : isSeason ? "Season Packs" : "Open a Pack");
        drawPick();
        drawPerfectPack();
        break;
    case CARD_PACKS_STEP_CARDS:
        drawTitle(isUltimate ? "Ultimate Team Packs" : isSeason ? "Season Packs" : "Open a Pack");
        drawCards();
        break;
    case CARD_PACKS_STEP_RESULT:
        drawTitle("New Cards");
        drawResult();
        break;
    case CARD_PACKS_STEP_HAUL:
        drawTitle("New Cards");
        drawHaul();
        break;
    case CARD_PACKS_STEP_TRADE:
        cardTradeMenu_draw(frame);
        break;
    case CARD_PACKS_STEP_KEEPSAKE:
        seasonKeepsake_draw(frame);
        break;
    case CARD_PACKS_STEP_CLUB:
        cardClubMenu_draw(frame);
        break;
    case CARD_PACKS_STEP_CLUB_CARDS:
        cardBinderMenu_draw(frame);
        break;
    case CARD_PACKS_STEP_INVENTORY:
        cardInventoryMenu_draw(frame);
        break;
    case CARD_PACKS_STEP_NO_PROFILE:
        drawNoProfile();
        break;
    case CARD_PACKS_STEP_NAME:
        drawName();
        break;
    case CARD_PACKS_STEP_DRAFT:
        cardDraftMenu_draw(frame, getLeaveNote());
        break;
    case CARD_PACKS_STEP_TEAM:
        cardTeamMenu_draw(frame, getLeaveNote());
        break;
    case CARD_PACKS_STEP_MATCHUP:
        drawMatchup();
        break;
    }
}

static void updateBackgroundTask(void) {
    if (isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, menuFrame_background);
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

static void startUltimate(void) {
    int team;

    isDraft = FALSE;
    teamCount = TEAMS_PER_GAME;
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        initTeam(team);
        startClubTurns(team);
        if (cardTeams[team].profile == PROFILE_NONE) {
            lendCards(team);
        }
    }
    startTeam(0);
}

// A game of the season. The computer's teams open their packs without showing them.
static void startSeason(void) {
    int team;
    int i;

    isDraft = FALSE;
    teamCount = TEAMS_PER_GAME;
    stadium = season_getMatchStadium();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        initTeam(team);
        if (!cardTeams[team].isHuman) {
            cpuLevel = season.teams[season_getMatchTeam(team)].player - TOURNAMENT_PLAYER_CPU_WEAK;
            cardClub_prepareCpuTeam(team);
            for (i = 0; i < TEAM_CARDS; i++) {
                cardTeams[team].places[i] = CARD_PLACE(team, i);
                cardPictures_loadCard(cardTeams[team].places[i], cardTeams[team].cards[i].number);
            }
        }
    }
    startTeam(0);
}

static void startSeasonPacks(void) {
    teamCount = 1;
    current = 0;
    initTeam(0);
    startPack();
}

// The teams still have their cards from the game before.
static void startNextGame(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < TEAM_CARDS; i++) {
            cardPictures_loadCard(cardTeams[team].places[i], cardTeams[team].cards[i].number);
        }
    }
    stadium = rematch_getStadium();
    cpuLevel = 3 - inningSetting.aiDifficulty;
    homeTeam = lastHome ? HOME_TEAM_RIGHT : HOME_TEAM_LEFT; // the teams take turns
    startTeam(0);
}

void cardPacksScreen_return(void) {
    isReturning = isNextGame = TRUE;
    sideSwitch_fillFirstTeam();
    lastHome = g_d_GameSettings.home_AwaySetting;
}

BOOL cardPacksScreen_isReturning(void) {
    BOOL result = isReturning;

    if (ultimateTeam_takeReward() && !isReturning) {
        isReward = result = TRUE;
    }
    isReturning = FALSE;
    return result;
}

void cardPacksScreen(void) {
    int team;

    frame++;
    switch (step) {
    case CARD_PACKS_STEP_ENTER:
        if (sceneTransition.covered) {
            step = CARD_PACKS_STEP_OPEN;
        }
        break;
    case CARD_PACKS_STEP_OPEN:
        isClosing = isStartingGame = FALSE;
        menuRandomSeed += OSGetTick();
        memset(&menuWorkBuffer, 0, sizeof(menuWorkBuffer));
        cardPictures_open((void*)ALIGN_NEXT((u32)&menuWorkBuffer, 32));
        isSeason = isSeasonWanted;
        isSeasonWanted = FALSE;
        isHome = isHomeWanted;
        isHomeWanted = isPlayWanted = FALSE;
        homeTeam = wantedHome;
        isUltimate = !isSeason && (isHome || isReward || (isNextGame ? cardBox_isUltimate() : tournamentPlayers == 0 && sideSelect_isUltimateTeam()));
        hasClubs = isUltimate || isSeason;
        cardBox_setKept(hasClubs);
        isOnlyPage = wantedPage != CARD_PACKS_STEP_ENTER;
        isOnlyPacks = wantedPackTeam != TOURNAMENT_NOBODY && !isOnlyPage;
        cardClub_setSeason(isSeason);
        cardClub_setSeasonTeam(wantedPackTeam);
        wantedPackTeam = TOURNAMENT_NOBODY;
        cardClubMenu_setHome(isHome);
        if (isHome) {
            followPicks();
            openHome();
        } else if (isSeason) {
            cardPictures_useSeason();
            if (isOnlyPage) {
                current = 0;
                initTeam(0);
                if (wantedPage == CARD_PACKS_STEP_TRADE) {
                    cardTradeMenu_openForSeason(cardClub_getSeasonTeam(0));
                } else {
                    seasonKeepsake_open();
                }
                setStep(wantedPage);
                wantedPage = CARD_PACKS_STEP_ENTER;
            } else if (isOnlyPacks) {
                startSeasonPacks();
            } else {
                startSeason();
            }
        } else if (isReward) {
            startReward(0);
        } else if (isNextGame) {
            startNextGame();
        } else if (isUltimate) {
            startUltimate();
        } else {
            cardBox_fill();
            for (team = 0; team < TEAMS_PER_GAME; team++) {
                initTeam(team);
                cardTurns_startRandom(team);
            }
            teamCount = tournamentPlayers != 0 ? tournamentPlayers : TEAMS_PER_GAME;
            isDraft = tournamentPlayers == 0 && sideSelect_isCardDraft();
            firstTeam = randRangeInclusive(0, teamCount - 1);
            packNumber = 0;
            startPack();
        }
        menuDraw_init();
        bigLetters_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        break;
    case CARD_PACKS_STEP_LEAVE:
        if (sceneTransition.covered) {
            isClosing = TRUE;
            if (!cardPictures_close()) {
                break;
            }
            memset(&menuWorkBuffer, 0, sizeof(menuWorkBuffer));
            if (isStartingGame) {
                prepareMatch();
            }
            step = CARD_PACKS_STEP_ENTER;
            isNextGame = isReward = FALSE;
            if (isPlayWanted) {
                sideSelect_openForUltimateTeam();
            }
            changeScreenVariables(tournamentPlayers != 0           ? MENU_SCREEN_TOURNAMENT
                                  : isSeason && !isStartingGame ? MENU_SCREEN_SEASON
                                  : isPlayWanted                  ? MENU_SCREEN_SIDES
                                                                : MENU_SCREEN_MAIN_MENU);
            tournamentPlayers = 0;
        }
        break;
    default:
        cardPictures_update();
        if (sceneTransition.state == SCENE_TRANSITION_NONE) {
            update();
        }
        break;
    }
}

void cardPacksScreen_openHome(void) {
    isHomeWanted = TRUE;
}

void cardPacksScreen_openForTournament(int players) {
    tournamentPlayers = players;
    hasTournamentTeams = FALSE;
}

void cardPacksScreen_openForSeason(void) {
    isSeasonWanted = TRUE;
}

void cardPacksScreen_openSeasonPacks(int seasonTeam) {
    isSeasonWanted = TRUE;
    wantedPackTeam = seasonTeam;
}

void cardPacksScreen_openSeasonTrades(int seasonTeam) {
    cardPacksScreen_openSeasonPacks(seasonTeam);
    wantedPage = CARD_PACKS_STEP_TRADE;
}

void cardPacksScreen_openSeasonKeepsakes(int seasonTeam) {
    cardPacksScreen_openSeasonPacks(seasonTeam);
    wantedPage = CARD_PACKS_STEP_KEEPSAKE;
}

BOOL cardPacksScreen_hasTournamentTeams(void) {
    BOOL result = hasTournamentTeams;

    hasTournamentTeams = FALSE;
    return result;
}

BOOL cardPacksScreen_takeResult(void) {
    BOOL result = isStartingGame;

    isStartingGame = FALSE;
    return result;
}
