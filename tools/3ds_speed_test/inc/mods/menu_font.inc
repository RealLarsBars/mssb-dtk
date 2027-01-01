#define MENU_FONT_WIDTH 64
#define MENU_FONT_HEIGHT 64
#define MENU_FONT_LINE LETTER_ROWS
#define MENU_FONT_CAPITAL LETTER_CAPITAL
#define MENU_FONT_ABOVE LETTER_ABOVE
#define MENU_FONT_LETTERS 52
#define MENU_FONT_CHARACTERS 100
static const s8 menuFontIndex[128];
static const u16 menuFontLetters[MENU_FONT_CHARACTERS + MENU_FONT_LETTERS][5];
typedef struct MenuFont { u16 outlinePalette[16]; u16 facePalette[16]; u8 pixels[MENU_FONT_WIDTH * MENU_FONT_HEIGHT / 2]; } MenuFont;
static struct { MenuFont font; u8 room[32]; } menuFontFile;
