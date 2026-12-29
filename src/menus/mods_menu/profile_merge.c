#include "menus/mods_menu/profile_merge.h"
#include "main/mcard/mcard.h"
#include "main/mods/saved_teams.h"
#include "string.h"

#define SHARED_MAGIC 'GIVN'
#define MOST_COUNTED 0xFFFF

MergeLine mergeLines[PROFILE_COUNT];
int mergeTeams;

static CardSharing other;
static Profile* theirs;
static BOOL isKnown[PROFILE_COUNT]; // `given` is about this profile
static BOOL isAllGiven;             // the last time stopped halfway: the games are here already, but the other card doesn't know
static const Profile nothing;
static Profile ours; // the profile here that one of a copied card goes into, with its records in the order of that card

static u16 getCrc(SharedProfiles* shared) {
    return mcardCrc16((u8*)&shared->round, sizeof(*shared) - OFFSET_OF(SharedProfiles, round));
}

static GivenCard* findGiven(u32 cardID) {
    int i;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        if (cardSharing.given[i].cardID == cardID) {
            return &cardSharing.given[i];
        }
    }
    return NULL;
}

// ---- Numbers ----

// The stats are 16-bit counts, apart from these.
static BOOL isBest(int kind, int offset) {
    return kind == 0 ? offset == OFFSET_OF(CareerStats, longestHomer) / 2
                     : offset == OFFSET_OF(CareerDetails, topHitSpeed) / 2 || offset == OFFSET_OF(CareerDetails, topPitchSpeed) / 2;
}

static void addCount(u16* to, u16 now, u16 before) {
    u32 sum = *to + (now > before ? now - before : 0);

    *to = sum > MOST_COUNTED ? MOST_COUNTED : sum;
}

static void addCounts(u16* to, const u16* now, const u16* before, int first, int count, int kind) {
    int i;

    for (i = first; i < count; i++) {
        if (!isBest(kind, i)) {
            addCount(&to[i], now[i], before[i]);
        } else if (now[i] > to[i]) {
            to[i] = now[i];
        }
    }
}

static void addRecord(ProfileRecord* to, const ProfileRecord* now, const ProfileRecord* before) {
    addCount(&to->wins, now->wins, before->wins);
    addCount(&to->losses, now->losses, before->losses);
    addCount(&to->runsFor, now->runsFor, before->runsFor);
    addCount(&to->runsAgainst, now->runsAgainst, before->runsAgainst);
}

// Profiles only ever get more. One that has less than before was erased, and somebody else has its place.
static BOOL hasAtLeast(const Profile* now, const Profile* before) {
    int i;

    if (now->wins < before->wins || now->losses < before->losses) {
        return FALSE;
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (now->stats[i].games < before->stats[i].games || now->stats[i].atBats < before->stats[i].atBats ||
            now->stats[i].outsPitched < before->stats[i].outsPitched) {
            return FALSE;
        }
    }
    return TRUE;
}

// TRUE if both come from the same card: they have a character with the same stats, down to the speed of all hits together.
static BOOL isSameOrigin(const Profile* a, const Profile* b) {
    int i;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        if (a->stats[i].games != 0 && a->details[i].totalHitSpeed != 0 &&
            memcmp(&a->stats[i], &b->stats[i], sizeof(a->stats[i])) == 0 &&
            memcmp(&a->details[i], &b->details[i], sizeof(a->details[i])) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

// What this profile of the other card already had when the cards last had the same games.
static const Profile* findBefore(int from, const SharedProfiles* shared) {
    const MergeLine* line = &mergeLines[from];
    const Profile* to = &profiles[line->target];
    int i;

    if (isKnown[from]) {
        return &shared->given[from];
    }
    if (line->isNew || !isSameOrigin(&theirs[from], to)) {
        return &nothing;
    }
    // A copy of this card, so everything that is here counts already.
    ours = *to;
    for (i = 0; i < PROFILE_COUNT; i++) {
        int opponent = i == from || mergeLines[i].target == PROFILE_NONE ? line->target : mergeLines[i].target;

        ours.records[i] = to->records[opponent];
    }
    return &ours;
}

// ---- The plan ----

static int findTarget(const char* name, const BOOL* isTaken) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (!isTaken[i] && profiles_isMade(i) && strcmp(profiles_getName(i), name) == 0) {
            return i;
        }
    }
    return PROFILE_NONE;
}

static void planProfiles(const SharedProfiles* shared) {
    BOOL isTaken[PROFILE_COUNT] = { FALSE };
    int i, k;

    for (i = 0; i < PROFILE_COUNT; i++) {
        MergeLine* line = &mergeLines[i];

        line->name = NULL;
        line->target = PROFILE_NONE;
        line->isNew = FALSE;
        line->games = 0;
        if (profiles_isUsed(&theirs[i])) {
            line->name = profiles_getNameOf(&theirs[i], i);
            line->target = findTarget(line->name, isTaken);
            if (line->target != PROFILE_NONE) {
                isTaken[line->target] = TRUE;
            }
        }
    }
    // Those who aren't here yet get the free places.
    for (i = 0; i < PROFILE_COUNT; i++) {
        MergeLine* line = &mergeLines[i];
        const Profile* before;
        int games;

        for (k = 0; line->name != NULL && line->target == PROFILE_NONE && k < PROFILE_COUNT; k++) {
            if (!isTaken[k] && !profiles_isMade(k)) {
                line->target = k;
                line->isNew = TRUE;
                isTaken[k] = TRUE;
            }
        }
        if (line->target == PROFILE_NONE) {
            continue;
        }
        isKnown[i] = shared->magic == SHARED_MAGIC && !line->isNew && strcmp(shared->joined[i], line->name) == 0 &&
                     hasAtLeast(&theirs[i], &shared->given[i]);
        if (isAllGiven && !line->isNew) {
            continue;
        }
        before = findBefore(i, shared);
        games = theirs[i].wins + theirs[i].losses - before->wins - before->losses;
        line->games = games > 0 ? games : 0;
    }
}

static void planTeams(u8* padding) {
    const SavedTeam* teams = savedTeams_findIn(padding);
    int room = 0;
    int i;

    mergeTeams = 0;
    for (i = 0; i < SAVED_TEAM_COUNT; i++) {
        room += !savedTeams_isSaved(i);
    }
    for (i = 0; teams != NULL && i < SAVED_TEAM_COUNT; i++) {
        if (teams[i].name[0] != '\0' && !savedTeams_isIn(&teams[i]) && mergeTeams < room) {
            mergeTeams++;
        }
    }
}

MERGE_CHECK profileMerge_check(u8* padding, SharedProfiles* shared) {
    const GivenCard* given;
    int i;

    theirs = profiles_findIn(padding);
    cardSharing_read(padding, &other);
    if (theirs == NULL) {
        return MERGE_CHECK_NO_PROFILES;
    }
    if (shared->magic != SHARED_MAGIC || shared->crc != getCrc(shared)) {
        memset(shared, 0, sizeof(*shared));
    }
    if (other.cardID != 0 && other.cardID == cardSharing.cardID) {
        return MERGE_CHECK_SAME_CARD;
    }
    if (cardSharing.mainCardID != 0) {
        return MERGE_CHECK_NOT_MAIN;
    }
    if (other.mainCardID != 0 && other.mainCardID != cardSharing.cardID) {
        return MERGE_CHECK_OTHER_MAIN;
    }
    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        if (other.given[i].cardID != 0) {
            return MERGE_CHECK_IS_MAIN;
        }
    }
    given = other.cardID != 0 ? findGiven(other.cardID) : NULL;
    if (given == NULL && findGiven(0) == NULL) {
        return MERGE_CHECK_TOO_MANY;
    }
    isAllGiven = given != NULL && (given->round != other.round || given->round != shared->round || shared->cardID != other.cardID);
    if (given == NULL) {
        // It never gave this card anything, or this one has an older save file.
        memset(shared, 0, sizeof(*shared));
    }
    planProfiles(shared);
    planTeams(padding);
    return MERGE_CHECK_OK;
}

void profileMerge_stamp(u8* padding) {
    if (cardSharing.cardID == 0) {
        cardSharing.cardID = cardSharing_makeID();
    }
    if (other.cardID == 0) {
        other.cardID = cardSharing_makeID() ^ 0x5A5A5A5A;
        cardSharing_write(padding, &other);
    }
}

// ---- Merging ----

static void addProfile(int from, const Profile* before) {
    const MergeLine* line = &mergeLines[from];
    const Profile* now = &theirs[from];
    Profile* to = &profiles[line->target];
    int i;

    if (line->isNew) {
        memset(to, 0, sizeof(*to));
        strcpy(to->name, line->name);
    }
    to->achievements |= now->achievements;
    addCount(&to->wins, now->wins, before->wins);
    addCount(&to->losses, now->losses, before->losses);
    for (i = 0; i < PROFILE_COUNT; i++) {
        // Games against someone who has no place here count like those against a guest.
        int opponent = i == from || mergeLines[i].target == PROFILE_NONE ? line->target : mergeLines[i].target;

        addRecord(&to->records[opponent], &now->records[i], &before->records[i]);
    }
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        CareerDetails* details = &to->details[i];

        addCounts((u16*)&to->stats[i], (const u16*)&now->stats[i], (const u16*)&before->stats[i], 0, sizeof(CareerStats) / 2, 0);
        if (now->details[i].totalHitSpeed > before->details[i].totalHitSpeed) {
            details->totalHitSpeed += now->details[i].totalHitSpeed - before->details[i].totalHitSpeed;
        }
        addCounts((u16*)details, (const u16*)&now->details[i], (const u16*)&before->details[i],
                  OFFSET_OF(CareerDetails, topHitSpeed) / 2, sizeof(CareerDetails) / 2, 1);
    }
}

void profileMerge_apply(u8* padding, const SharedProfiles* shared) {
    const SavedTeam* teams = savedTeams_findIn(padding);
    GivenCard* given = findGiven(other.cardID);
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].target != PROFILE_NONE && (!isAllGiven || mergeLines[i].isNew)) {
            addProfile(i, findBefore(i, shared));
        }
    }
    for (i = 0; teams != NULL && i < SAVED_TEAM_COUNT; i++) {
        if (teams[i].name[0] != '\0' && !savedTeams_isIn(&teams[i])) {
            savedTeams_add(&teams[i]);
        }
    }
    if (given == NULL) {
        given = findGiven(0);
        given->cardID = other.cardID;
        given->round = 0;
    }
    given->round++;
    other.round = given->round;
    other.mainCardID = cardSharing.cardID;
    profiles_noteChange();
}

void profileMerge_giveBack(u8* padding, SharedProfiles* shared) {
    int i, k;

    memset(shared, 0, sizeof(*shared));
    strcpy(shared->comment[0], "Mario Superstar Baseball");
    strcpy(shared->comment[1], "Shared profiles");
    shared->magic = SHARED_MAGIC;
    shared->round = other.round;
    shared->cardID = other.cardID;
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];
        Profile* to = &theirs[i];
        const Profile* from = &profiles[line->target];
        ProfileRecord records[PROFILE_COUNT];

        if (line->target == PROFILE_NONE) {
            continue;
        }
        strcpy(shared->joined[i], line->name);
        memcpy(records, to->records, sizeof(records));
        *to = *from;
        strcpy(to->name, shared->joined[i]);
        // The places of the opponents are the other card's own.
        for (k = 0; k < PROFILE_COUNT; k++) {
            if (k == i) {
                to->records[k] = from->records[line->target];
            } else if (mergeLines[k].target != PROFILE_NONE) {
                to->records[k] = from->records[mergeLines[k].target];
            } else {
                to->records[k] = records[k];
            }
        }
        shared->given[i] = *to;
    }
    shared->crc = getCrc(shared);
    cardSharing_write(padding, &other);
    profiles_stampIn(padding);
}
