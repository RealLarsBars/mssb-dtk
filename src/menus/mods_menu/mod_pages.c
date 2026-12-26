#include "menus/mods_menu/mod_pages.h"

#define ORANGE_TITLE 0xFFB246FF, 0xF08214FF
#define PURPLE_TITLE 0xE196FFFF, 0xB45AEBFF
#define RED_TITLE 0xFF6E6EFF, 0xF03C3CFF
#define GREEN_TITLE 0x96F082FF, 0x46BE46FF
#define BLUE_TITLE 0x82D2FFFF, 0x3C96F0FF
#define YELLOW_TITLE 0xFFF08CFF, 0xF0C832FF

const ModPage modsMainMenuPage = {
    "Mods", { "Change the rules, the players", "and the way you play." }, GREEN_TITLE, 133, 27, 87, 0, 0, 0,
};

const ModPage modPages[MOD_PAGE_COUNT] = {
    { "Presets", { "Save your setups, load them", "and share them as codes." }, BLUE_TITLE, 50, 25, 74, 50, 0, 0 },
    { "Rules", { "Innings, mercy, star", "skills and pausing." }, ORANGE_TITLE, 31, 38, MOD_PAGE_NO_CHARACTER, 0,
      MOD_INNINGS, MOD_BATS - MOD_INNINGS },
    { "Batting", { "Bats, slice hits, bunts", "and star swings." }, RED_TITLE, 226, 42, 95, 0, MOD_BATS,
      MOD_STAR_PITCH - MOD_BATS },
    { "Pitching", { "Stamina, slow pitches,", "star pitches and a clock." }, PURPLE_TITLE, 397, 39, 94, 50, MOD_STAR_PITCH,
      MOD_BOBBLES - MOD_STAR_PITCH },
    { "Fielding", { "Bobbles, bad throws, bunt", "defense and the drop spot." }, GREEN_TITLE, 227, 28, 91, 70, MOD_BOBBLES,
      MOD_RANDOM_STATS - MOD_BOBBLES },
    { "Teams", { "Player stats, chemistry", "and captains." }, YELLOW_TITLE, 30, 41, 86, 60, MOD_RANDOM_STATS,
      MOD_MARIO_STADIUM - MOD_RANDOM_STATS },
    { "Stadiums", { "Night games, blocks", "and shaking ground." }, BLUE_TITLE, 287, 34, MOD_PAGE_NO_CHARACTER, 0,
      MOD_MARIO_STADIUM, MOD_REPLAYS - MOD_MARIO_STADIUM },
    { "Extras", { "Replays and", "ball effects." }, ORANGE_TITLE, 135, 26, 90, 0, MOD_REPLAYS, MOD_COUNT - MOD_REPLAYS },
};

// In the order of MOD.
const ModText modTexts[MOD_COUNT] = {
    // Rules
    { "Innings" },
    { "Mercy Rule" },
    { "Extra Innings",
      { "NORMAL", "NO LIMIT" },
      { "A tied game ends after 3 extra innings.", "A tied game goes on until someone wins." } },
    { "Star Skills",
      { "OFF", "NORMAL", "UNLIMITED" },
      { "No star pitches or star swings.", "Star skills use up team stars.", "Team stars never run out." } },
    { "Starting Stars",
      { "AUTO", "0", "1", "2", "3", "4", "5" },
      { "Chemistry decides how many stars a team has.", "Both teams start with no stars.",
        "Both teams start with 1 star.", "Both teams start with 2 stars.", "Both teams start with 3 stars.",
        "Both teams start with 4 stars.", "Both teams start with 5 stars." } },
    { "Star Cost",
      { "NORMAL", "1 STAR" },
      { "Captains who aren't your captain pay 2 stars.", "Every captain's star skill costs 1 star." } },
    { "Star Chances",
      { "NORMAL", "MORE" },
      { "Star chances come up as often as usual.", "Star chances come up more often." } },
    { "Batter Pausing",
      { "ON", "LIMITED", "OFF" },
      { "The batter can always pause.", "The batter can't pause during a swing or a bunt.", "The batter can't pause." } },
    // Batting
    { "Bats",
      { "NORMAL", "LEFTY", "RIGHTY" },
      { "Bats hit the way they always do.", "Every bat hits like a lefty bat.", "Every bat hits like a righty bat." } },
    { "Slice Hits",
      { "NORMAL", "NO LATE", "OFF" },
      { "Early and late swings can slice down the line.", "Late slices go foul.", "Early and late slices go foul." } },
    { "Bunting", { "ON", "OFF" }, { "Batters can bunt.", "Nobody can bunt." } },
    { "Star Swing",
      { "NORMAL", "RANDOM" },
      { "Captains use their own star swing.", "Star swings are random captain star swings." } },
    // Pitching
    { "Star Pitch",
      { "NORMAL", "RANDOM" },
      { "Captains use their own star pitch.", "Star pitches are random captain star pitches." } },
    { "Stamina",
      { "NORMAL", "LOW", "ENDLESS" },
      { "Pitchers get tired as usual.", "Pitchers start out tired.", "Pitchers never get tired." } },
    { "Pitch Clock", { "OFF", "ON" }, { "Take all the time you need.", "Pitch in time, or the game pitches for you." } },
    { "Eephus Pitch", { "OFF", "ON" }, { "No eephus pitch.", "Hold up on the D-Pad for a very slow pitch." } },
    // Fielding
    { "Bobbles",
      { "NORMAL", "LESS", "OFF", "ALWAYS" },
      { "Fielders bobble as usual.", "Only hard hits can be bobbled.", "Fielders never bobble.",
        "Fielders bobble every time they can." } },
    { "Bad Throws",
      { "NORMAL", "HALF", "ALWAYS" },
      { "Bad chemistry sometimes ruins a throw.", "Bad chemistry ruins half of the throws.",
        "Bad chemistry ruins every throw." } },
    { "Bunt Defense",
      { "NORMAL", "HOLD Z" },
      { "The corners run in when the batter bunts.", "The corners only run in while you hold Z." } },
    { "Drop Spot",
      { "LANDING", "SHADOW", "OFF" },
      { "The marker shows where the ball will land.", "The marker shows where the ball is now.", "No marker." } },
    // Teams
    { "Random Stats", { "OFF", "ON" }, { "Players have their usual stats.", "Every game gives players random stats." } },
    { "Chemistry",
      { "NORMAL", "EASIER", "ALL GOOD", "ALL BAD" },
      { "Players have their usual chemistry.", "More players have good chemistry.", "Everyone gets along.",
        "Nobody gets along." } },
    { "Captain Stars",
      { "CAPTAIN", "REGULAR" },
      { "Captains have their own star skills.", "Captains have regular star skills." } },
    { "Monty Speed", { "NORMAL", "70" }, { "Monty Mole has his usual speed of 60.", "Monty Mole is faster, with a speed of 70." } },
    { "Toads",
      { "NORMAL", "FIXED" },
      { "Red Toad's reach is different from the other Toads'.",
        "Every Toad has the longer reach, at bat and in the field." } },
    // Stadiums
    { "Mario Stadium", { "DAY", "NIGHT" }, { "Mario Stadium by day.", "Mario Stadium at night." } },
    { "Garden Blocks",
      { "MIXED", "BRICK", "METAL", "NOTE", "MYSTERY" },
      { "Peach Garden has its usual blocks.", "Every block in Peach Garden is brick.",
        "Every block in Peach Garden is metal.", "Every block in Peach Garden is a note block.",
        "Every block in Peach Garden is a mystery block." } },
    { "Castle Shake", { "ON", "OFF" }, { "Thwomps shake the screen.", "Thwomps don't shake the screen." } },
    // Extras
    { "Replays", { "ON", "OFF" }, { "Big plays get a replay.", "No replays." } },
    { "Ball Trail", { "ON", "OFF" }, { "The ball leaves a trail.", "The ball leaves no trail." } },
};
