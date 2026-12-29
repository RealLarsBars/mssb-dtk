#include "menus/mods_menu/profile_merge.h"
#include "main/mcard/mcard.h"
#include "main/mods/saved_teams.h"
#include "string.h"

#define SNAPSHOT_MAGIC 'GIVN'
#define MOST_COUNTED 0xFFFF

MergeLine mergeLines[PROFILE_COUNT];
int mergeTeams;

// The main card gets the games of the other one, and gives it the totals. It is the one here, or the one in Slot B.
static BOOL isReversed;
static Profile* mine; // on the main card
static CardSharing* hub;
static CardSharing hubInSlotB;
static CardSharing other;
static Profile kept[PROFILE_COUNT]; // of Slot A, before the main card in Slot B gave it the totals
static CardSharing keptSharing;
static Profile* theirs;
static const GivenCard* earlier; // what this card knows about the other one. NULL: nothing yet
static const Snapshot* baseline; // of the games that this card has already, or NULL
static BOOL isBaselineLost;      // they shared before, but one of the cards is an old copy
static const Profile nothing;
static Profile ours; // a profile here, with its records in the order of the other card

static u16 getCrc(Snapshot* snapshot) {
    return mcardCrc16((u8*)&snapshot->round, sizeof(*snapshot) - OFFSET_OF(Snapshot, round));
}

static BOOL isMade(int target) {
    return profiles_isUsed(&mine[target]);
}

const char* profileMerge_getName(int target) {
    return profiles_getNameOf(&mine[target], target);
}

const char* profileMerge_getNameInSlotB(int place) {
    const Profile* inSlotB = isReversed ? mine : theirs;

    return profiles_isUsed(&inSlotB[place]) ? profiles_getNameOf(&inSlotB[place], place) : NULL;
}

int profileMerge_countGames(int target) {
    return mine[target].wins + mine[target].losses;
}

static GivenCard* findGiven(u32 cardID) {
    int i;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        if (hub->given[i].cardID == cardID) {
            return &hub->given[i];
        }
    }
    return NULL;
}

// ---- Numbers ----

// The stats are 16-bit counts, apart from these.
static BOOL isBest(int kind, int offset) {
    return kind == 0 ? offset == OFFSET_OF(CareerStats, longestHomer) / 2
                     : offset == OFFSET_OF(CareerDetails, topHitSpeed) / 2 ||
                           offset == OFFSET_OF(CareerDetails, topPitchSpeed) / 2;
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

// TRUE if both come from the same card: they have a character with the same stats, down to the speed of all hits
// together.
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

// Like `ours`, for a profile whose earlier games aren't known: only what it has more than the one here gets added.
static const Profile* findOurs(int from) {
    const Profile* to = &mine[mergeLines[from].target];
    int i;

    ours = *to;
    for (i = 0; i < PROFILE_COUNT; i++) {
        int opponent =
            i == from || mergeLines[i].target == PROFILE_NONE ? mergeLines[from].target : mergeLines[i].target;

        ours.records[i] = to->records[opponent];
    }
    return &ours;
}

// The baseline is about this profile, and nobody else got its place. It may have a new name since then.
static BOOL isInBaseline(int from) {
    return baseline != NULL && baseline->names[from][0] != '\0' &&
           hasAtLeast(&theirs[from], &baseline->saved[from]) &&
           (strcmp(baseline->names[from], mergeLines[from].name) == 0 ||
            isSameOrigin(&theirs[from], &baseline->saved[from]));
}

// What this profile of the other card had when the one on the main card last got its games.
static const Profile* findBefore(int from) {
    const MergeLine* line = &mergeLines[from];

    if (line->isNew) {
        return &nothing;
    }
    if (line->isLinked && !isBaselineLost) {
        return &baseline->saved[from];
    }
    if (line->isLinked || (isBaselineLost && strcmp(line->name, profileMerge_getName(line->target)) == 0) ||
        isSameOrigin(&theirs[from], &mine[line->target])) {
        return findOurs(from);
    }
    return &nothing;
}

// ---- The plan ----

static BOOL isTarget(int target) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL && mergeLines[i].target == target) {
            return TRUE;
        }
    }
    return FALSE;
}

static int findTarget(int from) {
    const char* name = mergeLines[from].name;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        // Two people who never changed the name that they got aren't the same one.
        if (!isTarget(i) && isMade(i) && strcmp(profileMerge_getName(i), name) == 0 &&
            (!profiles_isFirstName(name) || isSameOrigin(&theirs[from], &mine[i]))) {
            return i;
        }
    }
    return PROFILE_NONE;
}

static int getLink(int from) {
    int link = earlier != NULL ? ((earlier->links >> (from * SHARING_LINK_BITS)) & 7) - 1 : PROFILE_NONE;

    return link != PROFILE_NONE && link < PROFILE_COUNT && isMade(link) ? link : PROFILE_NONE;
}

static int countAll(const Profile* player) {
    return player->wins + player->losses;
}

static void countGames(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        MergeLine* line = &mergeLines[i];
        int games;

        line->games = 0;
        line->gamesOwed = 0;
        if (line->name == NULL || line->target == PROFILE_NONE) {
            continue;
        }
        if (line->isSent) {
            line->gamesOwed = countAll(&mine[line->target]);
            continue;
        }
        games = countAll(&theirs[i]) - countAll(findBefore(i));
        line->games = games > 0 ? games : 0;
        if (!line->isNew) {
            games = countAll(&mine[line->target]) + line->games - countAll(&theirs[i]);
            line->gamesOwed = games > 0 ? games : 0;
        }
    }
}

// The ones who are only here go to the free places of the other card. Those who were erased there don't go again.
static void planSent(void) {
    int i, k;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].isSent) {
            memset(&mergeLines[i], 0, sizeof(mergeLines[i]));
        }
    }
    for (k = 0; k < PROFILE_COUNT; k++) {
        BOOL isErased = FALSE;

        for (i = 0; i < PROFILE_COUNT; i++) {
            isErased = isErased || (baseline != NULL && baseline->isGiven && baseline->names[i][0] != '\0' && getLink(i) == k);
        }
        for (i = 0; !isErased && isMade(k) && !isTarget(k) && i < PROFILE_COUNT; i++) {
            if (mergeLines[i].name == NULL) {
                mergeLines[i].name = profileMerge_getName(k);
                mergeLines[i].target = k;
                mergeLines[i].isSent = TRUE;
            }
        }
    }
}

// Those who aren't here yet get the free places.
static void planNew(void) {
    int i, k;

    for (i = 0; i < PROFILE_COUNT; i++) {
        MergeLine* line = &mergeLines[i];

        for (k = 0; line->name != NULL && line->target == PROFILE_NONE && k < PROFILE_COUNT; k++) {
            if (!isTarget(k) && !isMade(k)) {
                line->target = k;
                line->isNew = TRUE;
            }
        }
    }
}

static void planProfiles(void) {
    int i;

    memset(mergeLines, 0, sizeof(mergeLines));
    for (i = 0; i < PROFILE_COUNT; i++) {
        mergeLines[i].target = PROFILE_NONE;
    }
    // First those who shared before, then those with the same name.
    for (i = 0; i < PROFILE_COUNT; i++) {
        MergeLine* line = &mergeLines[i];

        if (profiles_isUsed(&theirs[i])) {
            int link = getLink(i);

            line->name = profiles_getNameOf(&theirs[i], i);
            if (link != PROFILE_NONE && !isTarget(link) && (isBaselineLost || isInBaseline(i))) {
                line->target = link;
                line->isLinked = TRUE;
            }
        }
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL && mergeLines[i].target == PROFILE_NONE) {
            mergeLines[i].target = findTarget(i);
        }
    }
    planNew();
    planSent();
    countGames();
}

BOOL profileMerge_changeTarget(int from, int direction) {
    MergeLine* line = &mergeLines[from];
    s8 choices[PROFILE_COUNT];
    BOOL hasNew = FALSE;
    int count = 0;
    int now = -1;
    int i;

    if (line->name == NULL || line->isLinked || line->isSent) {
        return FALSE;
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        BOOL isOther = FALSE;
        BOOL isFree = !isMade(i);
        int k;

        for (k = 0; k < PROFILE_COUNT; k++) {
            isOther = isOther ||
                      (k != from && mergeLines[k].name != NULL && !mergeLines[k].isSent && mergeLines[k].target == i);
        }
        // One free place is enough to choose from.
        if (isOther || (isFree && (line->isNew ? i != line->target : hasNew))) {
            continue;
        }
        hasNew = hasNew || isFree;
        if (i == line->target) {
            now = count;
        }
        choices[count++] = i;
    }
    if (count == 0 || (count == 1 && now == 0)) {
        return FALSE;
    }
    line->target = now < 0 ? choices[0] : choices[(now + count + direction) % count];
    line->isNew = !isMade(line->target);
    planSent();
    planNew(); // there may be room for one more now
    countGames();
    return TRUE;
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

static const Snapshot* findSnapshot(SharedProfiles* shared, int round, BOOL isGiven) {
    int i;

    for (i = 0; i < SHARED_PARTS; i++) {
        Snapshot* snapshot = &shared->parts[i].snapshot;

        if (snapshot->magic == SNAPSHOT_MAGIC && snapshot->cardID == other.cardID && snapshot->round == round &&
            snapshot->isGiven == isGiven && snapshot->crc == getCrc(snapshot)) {
            return snapshot;
        }
    }
    return NULL;
}

// After sharing, both cards have the same round. If only this one has it, the other one stopped before it got the
// totals, and this one has the games that it had when they were taken.
static void findBaseline(SharedProfiles* shared) {
    baseline = NULL;
    if (earlier == NULL) {
        isBaselineLost = other.mainCardID != 0; // this card is a copy from before they shared
        return;
    }
    if (earlier->round > other.round) {
        baseline = findSnapshot(shared, earlier->round, FALSE);
    }
    if (baseline == NULL && earlier->round >= other.round) {
        baseline = findSnapshot(shared, other.round, TRUE);
    }
    isBaselineLost = baseline == NULL;
}

static BOOL hasGiven(const CardSharing* sharing) {
    int i;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        if (sharing->given[i].cardID != 0) {
            return TRUE;
        }
    }
    return FALSE;
}

MERGE_CHECK profileMerge_check(u8* padding, SharedProfiles* shared) {
    Profile* inSlotB = profiles_findIn(padding);
    CardSharing sharing;
    int i;

    isReversed = FALSE;
    cardSharing_read(padding, &sharing);
    if (inSlotB == NULL) {
        return MERGE_CHECK_NO_PROFILES;
    }
    if (sharing.cardID != 0 && sharing.cardID == cardSharing.cardID) {
        return MERGE_CHECK_SAME_CARD;
    }
    if (cardSharing.mainCardID != 0 && cardSharing.mainCardID != sharing.cardID) {
        return MERGE_CHECK_NOT_MAIN;
    }
    if (sharing.mainCardID != 0 && sharing.mainCardID != cardSharing.cardID) {
        return MERGE_CHECK_OTHER_MAIN;
    }
    if (hasGiven(&sharing) && hasGiven(&cardSharing)) {
        return MERGE_CHECK_TWO_MAINS;
    }
    isReversed = cardSharing.mainCardID != 0 || hasGiven(&sharing);
    if (isReversed) {
        hubInSlotB = sharing;
        hub = &hubInSlotB;
        mine = inSlotB;
        other = cardSharing;
        theirs = profiles;
    } else {
        hub = &cardSharing;
        mine = profiles;
        other = sharing;
        theirs = inSlotB;
    }
    earlier = other.cardID != 0 ? findGiven(other.cardID) : NULL;
    if (earlier == NULL && findGiven(0) == NULL) {
        return MERGE_CHECK_TOO_MANY;
    }
    findBaseline(shared);
    planProfiles();
    planTeams(padding);
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL) {
            return MERGE_CHECK_OK;
        }
    }
    return MERGE_CHECK_NO_PROFILES;
}

BOOL profileMerge_isSure(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL && !mergeLines[i].isLinked && !mergeLines[i].isSent) {
            return FALSE;
        }
    }
    return !isBaselineLost;
}

BOOL profileMerge_isReversed(void) {
    return isReversed;
}

// ---- Merging ----

static int getNextRound(void) {
    int round = earlier != NULL ? earlier->round : 0;

    return (round > other.round ? round : other.round) + 1;
}

// Writes the profiles of the other card in the part that isn't needed if everything stops now. Returns which one.
static int takeSnapshot(SharedProfiles* shared, const Snapshot* needed, int round, BOOL isGiven) {
    int part = needed == &shared->parts[0].snapshot;
    Snapshot* snapshot = &shared->parts[part].snapshot;
    int i;

    memset(&shared->parts[part], 0, sizeof(shared->parts[part]));
    strcpy(shared->parts[part].comment[0], "Mario Superstar Baseball");
    strcpy(shared->parts[part].comment[1], "Shared profiles");
    snapshot->magic = SNAPSHOT_MAGIC;
    snapshot->round = round;
    snapshot->cardID = other.cardID;
    snapshot->isGiven = isGiven;
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL && mergeLines[i].target != PROFILE_NONE && (isGiven || !mergeLines[i].isSent)) {
            strcpy(snapshot->names[i], mergeLines[i].name);
            snapshot->saved[i] = theirs[i];
        }
    }
    snapshot->crc = getCrc(snapshot);
    return part;
}

// The card that isn't the main one keeps its own part of the save file.
static void storeOther(u8* padding) {
    if (isReversed) {
        cardSharing = other;
        profiles_noteChange();
    } else {
        cardSharing_write(padding, &other);
        profiles_stampIn(padding);
    }
}

BOOL profileMerge_makeID(void) {
    if (!isReversed || other.cardID != 0) {
        return FALSE;
    }
    other.cardID = cardSharing_makeID();
    storeOther(NULL);
    return TRUE;
}

int profileMerge_stamp(u8* padding, SharedProfiles* shared) {
    if (hub->cardID == 0) {
        hub->cardID = cardSharing_makeID();
    }
    if (other.cardID == 0) {
        other.cardID = cardSharing_makeID() ^ 0x5A5A5A5A;
        storeOther(padding);
    }
    return takeSnapshot(shared, baseline, getNextRound(), FALSE);
}

static void addProfile(int from, const Profile* before) {
    const MergeLine* line = &mergeLines[from];
    const Profile* now = &theirs[from];
    Profile* to = &mine[line->target];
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

        addCounts((u16*)&to->stats[i], (const u16*)&now->stats[i], (const u16*)&before->stats[i], 0,
                  sizeof(CareerStats) / 2, 0);
        if (now->details[i].totalHitSpeed > before->details[i].totalHitSpeed) {
            details->totalHitSpeed += now->details[i].totalHitSpeed - before->details[i].totalHitSpeed;
        }
        addCounts((u16*)details, (const u16*)&now->details[i], (const u16*)&before->details[i],
                  OFFSET_OF(CareerDetails, topHitSpeed) / 2, sizeof(CareerDetails) / 2, 1);
    }
}

void profileMerge_apply(u8* padding) {
    const SavedTeam* teams = savedTeams_findIn(padding);
    int round = getNextRound();
    GivenCard* given = findGiven(other.cardID);
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL && mergeLines[i].target != PROFILE_NONE && !mergeLines[i].isSent) {
            addProfile(i, findBefore(i));
        }
    }
    for (i = 0; mergeTeams != 0 && i < SAVED_TEAM_COUNT; i++) {
        if (teams[i].name[0] != '\0' && !savedTeams_isIn(&teams[i])) {
            savedTeams_add(&teams[i]);
        }
    }
    if (given == NULL) {
        given = findGiven(0);
        given->cardID = other.cardID;
    }
    given->round = round;
    given->links = 0;
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (mergeLines[i].name != NULL) {
            given->links |= (mergeLines[i].target + 1) << (i * SHARING_LINK_BITS);
        }
    }
    other.round = round;
    other.mainCardID = hub->cardID;
    if (isReversed) {
        cardSharing_write(padding, hub);
        profiles_stampIn(padding);
    }
    profiles_noteChange();
}

void profileMerge_undoGiveBack(void) {
    memcpy(profiles, kept, sizeof(kept));
    cardSharing = keptSharing;
}

int profileMerge_giveBack(u8* padding, SharedProfiles* shared) {
    const Snapshot* taken = findSnapshot(shared, other.round, FALSE);
    int i, k;

    if (isReversed) {
        memcpy(kept, profiles, sizeof(kept));
        keptSharing = cardSharing;
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];
        Profile* to = &theirs[i];
        const Profile* from = &mine[line->target];
        ProfileRecord records[PROFILE_COUNT];
        char name[PROFILE_NAME_LENGTH + 4];

        if (line->name == NULL || line->target == PROFILE_NONE) {
            continue;
        }
        strcpy(name, line->name);
        memcpy(records, to->records, sizeof(records));
        *to = *from;
        strcpy(to->name, name);
        // The places of the opponents are the other card's own.
        for (k = 0; k < PROFILE_COUNT; k++) {
            if (k == i) {
                to->records[k] = from->records[line->target];
            } else if (mergeLines[k].name != NULL && mergeLines[k].target != PROFILE_NONE) {
                to->records[k] = from->records[mergeLines[k].target];
            } else {
                to->records[k] = records[k];
            }
        }
    }
    storeOther(padding);
    return takeSnapshot(shared, taken, other.round, TRUE);
}
