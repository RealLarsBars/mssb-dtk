// Talks with helper/3ds_helper.py on a PC in the same network: it fetches the logs, and brings a new version of the app.
// The PC calls out and the 3DS answers, so the PC's firewall has nothing to ask. Nothing of this runs while a match is timed.
#ifndef LINK_H
#define LINK_H
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#define LINK_PORT 29318
#define LINK_MEMORY 0x40000
#define CRASH_FOLDER "sdmc:/luma/dumps/arm11"
#define APP_PATH "sdmc:/3ds/" APP_FILE ".3dsx"
enum { LINK_NOTHING, LINK_DONE, LINK_UPDATED };

static int linkCaller = -1, linkDoor = -1;
static u32* linkMemory;
static char appPath[256] = APP_PATH;
static const char buildMark[] = "MSSB3DS-BUILD:" BUILD_ID; // the helper looks for this in the file
static void closePack(void);

static void link_close(void) {
    if (!linkMemory) return;
    if (linkCaller >= 0) close(linkCaller);
    if (linkDoor >= 0) close(linkDoor);
    linkCaller = linkDoor = -1;
    socExit();
    free(linkMemory);
    linkMemory = NULL;
}
static int linkError; // the step that failed, and errno or the system's answer
static u32 linkReason;
static bool link_failed(int step, u32 reason) {
    linkError = step, linkReason = reason;
    link_close();
    return false;
}
static bool link_open(void) { // false: no network
    struct sockaddr_in here = { .sin_family = AF_INET, .sin_port = htons(LINK_PORT) };
    int yes = 1;
    Result answer;

    if (linkMemory) return true;
    linkMemory = memalign(0x1000, LINK_MEMORY);
    if (!linkMemory) return link_failed(1, 0);
    answer = socInit(linkMemory, LINK_MEMORY);
    if (R_FAILED(answer)) {
        free(linkMemory);
        linkMemory = NULL;
        return link_failed(2, answer);
    }
    here.sin_addr.s_addr = INADDR_ANY;
    linkCaller = socket(AF_INET, SOCK_DGRAM, 0);
    linkDoor = socket(AF_INET, SOCK_STREAM, 0);
    if (linkDoor >= 0) setsockopt(linkDoor, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (linkCaller < 0 || linkDoor < 0) return link_failed(3, errno);
    if (bind(linkCaller, (struct sockaddr*)&here, sizeof(here)) != 0) return link_failed(4, errno);
    if (bind(linkDoor, (struct sockaddr*)&here, sizeof(here)) != 0) return link_failed(5, errno);
    if (listen(linkDoor, 1) != 0) return link_failed(6, errno);
    fcntl(linkCaller, F_SETFL, fcntl(linkCaller, F_GETFL, 0) | O_NONBLOCK);
    fcntl(linkDoor, F_SETFL, fcntl(linkDoor, F_GETFL, 0) | O_NONBLOCK);
    return true;
}

static bool link_wait(int s, short what) { // 8 seconds without a word are too long
    struct pollfd p = { s, what, 0 };
    return poll(&p, 1, 8000) > 0 && !(p.revents & (POLLERR | POLLNVAL));
}
static bool link_get(int s, void* to, u32 size) {
    u8* at = to;

    while (size != 0) {
        int n;
        if (!link_wait(s, POLLIN)) return false;
        n = recv(s, at, size > 0x4000 ? 0x4000 : size, 0);
        if (n < 0 && errno == EAGAIN) continue;
        if (n <= 0) return false;
        at += n, size -= n;
    }
    return true;
}
static bool link_put(int s, const void* from, u32 size) {
    const u8* at = from;

    while (size != 0) {
        int n;
        if (!link_wait(s, POLLOUT)) return false;
        n = send(s, at, size > 0x4000 ? 0x4000 : size, 0);
        if (n < 0 && errno == EAGAIN) continue;
        if (n <= 0) return false;
        at += n, size -= n;
    }
    return true;
}

static u32 crcOf(u32 crc, const u8* data, u32 size) {
    static u32 table[256];
    u32 i, k;

    if (table[1] == 0) {
        for (i = 0; i < 256; i++) {
            u32 c = i;
            for (k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1;
            table[i] = c;
        }
    }
    for (crc = ~crc; size != 0; size--) crc = crc >> 8 ^ table[(crc ^ *data++) & 255];
    return ~crc;
}

// Every file of the logs and every crash report: its size and its name. The log that is being written comes the next time.
static bool link_list(int s) {
    static const char* folders[] = { LOG_FOLDER, CRASH_FOLDER };
    char line[400], path[300];
    struct dirent* entry;
    struct stat info;
    int i;

    for (i = 0; i < 2; i++) {
        DIR* folder = opendir(folders[i]);

        while (folder && (entry = readdir(folder)) != NULL) {
            snprintf(path, sizeof(path), "%s/%.200s", folders[i], entry->d_name);
            if ((result && strcmp(path, logPath) == 0) || stat(path, &info) != 0 || !S_ISREG(info.st_mode)) continue;
            snprintf(line, sizeof(line), "%ld %s\n", (long)info.st_size, path);
            if (!link_put(s, line, strlen(line))) {
                closedir(folder);
                return false;
            }
        }
        if (folder) closedir(folder);
    }
    return link_put(s, "\n", 1);
}
static bool link_sendFile(int s, const char* path, u8* space, u32 room) {
    FILE* file = strstr(path, "..") || (strncmp(path, LOG_FOLDER "/", strlen(LOG_FOLDER) + 1) && strncmp(path, CRASH_FOLDER "/", strlen(CRASH_FOLDER) + 1)) ? NULL : fopen(path, "rb");
    u32 size = 0, n;
    bool isGood;

    if (file) fseek(file, 0, SEEK_END), size = ftell(file), fseek(file, 0, SEEK_SET);
    isGood = link_put(s, &size, 4);
    while (isGood && size != 0) {
        n = size > room ? room : size;
        if (fread(space, 1, n, file) != n) memset(space, 0, n);
        isGood = link_put(s, space, n), size -= n;
    }
    if (file) fclose(file);
    return isGood;
}

static u32 filesIn(const char* path) { // where in an app's file the game's files begin, 0: it has none
    u32 head[11] = { 0 };
    FILE* file = fopen(path, "rb");

    if (file) fread(head, 4, 11, file), fclose(file);
    return head[0] == 0x58534433 && (head[1] & 0xFFFF) > 0x20 ? head[10] : 0;
}

// The new version: its size, its checksum, how much of its end is the same as the old one's, then the part before that.
// It is written next to the old one, and takes its place only if all of it is right.
static bool link_update(int s, u8* space, u32 room) {
    char newPath[270];
    u32 head[3], left, n, crc = 0, answer = 0, start, shown = 0;
    FILE *from, *to;
    bool isGood = true;

    if (!link_get(s, head, sizeof(head)) || head[2] > head[0]) return false;
    snprintf(newPath, sizeof(newPath), "%s.new", appPath);
    from = fopen(appPath, "rb"), to = fopen(newPath, "wb");
    printf("\nA new version is coming...\n");
    if (to) ftruncate(fileno(to), head[0]); // its room at once, which the SD card does far faster than bit by bit
    for (left = head[0] - head[2]; isGood && left != 0; left -= n) {
        n = left > room ? room : left;
        isGood = link_get(s, space, n);
        if (!isGood) break;
        if (to && fwrite(space, 1, n, to) != n) answer = 1;
        crc = crcOf(crc, space, n);
        if ((shown += n) >= 0x40000) shown = 0, printf("."), fflush(stdout);
    }
    if (isGood && head[2] != 0) {
        if (from) fseek(from, 0, SEEK_END), start = ftell(from), fseek(from, start - head[2], SEEK_SET);
        for (left = head[2]; left != 0 && from && to; left -= n) {
            n = left > room ? room : left;
            if (fread(space, 1, n, from) != n || fwrite(space, 1, n, to) != n) {
                answer = 1;
                break;
            }
            crc = crcOf(crc, space, n);
            if ((shown += n) >= 0x100000) {
                shown = 0, printf("."), fflush(stdout);
                if (!link_put(s, "\x02\0\0\0", 4)) isGood = false; // still here
            }
        }
    }
    if (from) fclose(from);
    if (!to || fclose(to) != 0 || crc != head[1]) answer = 1;
    if (isGood && answer == 0) {
        char oldPath[270];

        snprintf(oldPath, sizeof(oldPath), "%s.old", appPath);
        remove(oldPath);
        closePack(); // the app's own file is open for the game's files
        if (rename(appPath, oldPath) != 0) {
            answer = 1;
        } else if (rename(newPath, appPath) != 0) {
            answer = 1, rename(oldPath, appPath);
        } else if (filesIn(oldPath) != 0 && filesIn(appPath) == 0) { // only the program is new: the old app keeps the game's files for it
            char filesPath[270];

            snprintf(filesPath, sizeof(filesPath), "%s.files", appPath);
            remove(filesPath);
            rename(oldPath, filesPath);
        } else {
            remove(oldPath);
        }
        if (answer) openPack();
    } else {
        remove(newPath);
    }
    printf(answer || !isGood ? "\nThat didn't work. The old one stays.\n" : "\nDone.\n");
    return isGood && link_put(s, &answer, 4) && answer == 0;
}

// Call it while nothing else goes on
static int link_poll(void) {
    struct sockaddr_in who;
    socklen_t size = sizeof(who);
    char text[300];
    u8* space;
    u32 room = 0x40000;
    int n, s, done = LINK_NOTHING;

    if (!linkMemory) { // the Wi-Fi may need a while
        static int count;
        if (++count % 120 != 0 || !link_open()) return LINK_NOTHING;
    }
    n = recvfrom(linkCaller, text, sizeof(text) - 1, 0, (struct sockaddr*)&who, &size);
    if (n == 8 && memcmp(text, "MSSB3DS?", 8) == 0) sendto(linkCaller, "MSSB3DS!", 8, 0, (struct sockaddr*)&who, size);
    size = sizeof(who);
    s = accept(linkDoor, (struct sockaddr*)&who, &size);
    if (s < 0) return LINK_NOTHING;
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    while (!(space = malloc(room)) && room > 0x4000) room /= 2;
    // The PC has to know the word that the app was built with
    memset(text, 0, sizeof(text));
    if (space && link_get(s, text, 32) && strcmp(text, LINK_KEY) == 0) {
        snprintf(text, sizeof(text), "%-32s%-16s%-16s", APP_FILE, VERSION, buildMark + 14);
        if (link_put(s, text, 64)) {
            done = LINK_DONE;
            while (link_get(s, text, 1)) {
                if (text[0] == 'L') {
                    if (!link_list(s)) break;
                } else if (text[0] == 'G') {
                    u8 length;
                    if (!link_get(s, &length, 1) || !link_get(s, text, length)) break;
                    text[length] = 0;
                    if (!link_sendFile(s, text, space, room)) break;
                } else if (text[0] == 'P') {
                    if (link_update(s, space, room)) done = LINK_UPDATED;
                    break;
                } else {
                    break;
                }
            }
        }
    }
    free(space);
    close(s);
    return done;
}

// Has the Homebrew Launcher's loader start the app's file again after this one ends (Luma's hb:ldr, as the launcher does it)
static void link_startAgain(void) {
    static u32 arguments[0x100];
    const char* path = appPath + 5; // without sdmc:
    Handle loader;
    u32* words = getThreadCommandBuffer();

    if (R_FAILED(svcConnectToPort(&loader, "hb:ldr"))) return;
    words[0] = IPC_MakeHeader(2, 0, 2), words[1] = IPC_Desc_StaticBuffer(strlen(path) + 1, 0), words[2] = (u32)path;
    svcSendSyncRequest(loader);
    arguments[0] = 1;
    strcpy((char*)&arguments[1], appPath);
    words[0] = IPC_MakeHeader(3, 0, 2), words[1] = IPC_Desc_StaticBuffer(sizeof(arguments), 1), words[2] = (u32)arguments;
    svcSendSyncRequest(loader);
    svcCloseHandle(loader);
    aptSetChainloaderToSelf();
}
#endif
