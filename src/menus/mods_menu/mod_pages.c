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

const ModPage playBallMainMenuPage = {
    "Play Ball", { "Pick your profiles, sides and", "series, then play a game." }, ORANGE_TITLE, 30, 31, MOD_PAGE_NO_CHARACTER, 0, 0, 0,
};

const ModPage tournamentMainMenuPage = {
    "Tournament", { "Win a bracket of 4 or 8 teams,", "or a season with your friends." }, YELLOW_TITLE, 30, 38, MOD_PAGE_NO_CHARACTER, 0, 0, 0,
};

const ModPage ultimateTeamMainMenuPage = {
    "Ultimate Team", { "Open packs, build a team of", "your own cards and play." }, PURPLE_TITLE, 30, 29, MOD_PAGE_NO_CHARACTER, 0, 0, 0,
};

const ModPage modPages[MOD_PAGE_COUNT] = {
    { "Presets", { "Save your setups, load them", "and share them as codes." }, BLUE_TITLE, 50, 25, 74, 50, 0, 0 },
    { "Rules", { "Innings, mercy, extra", "innings and stars." }, ORANGE_TITLE, 31, 38, MOD_PAGE_NO_CHARACTER, 0,
      MOD_INNINGS, MOD_BATS - MOD_INNINGS },
    { "Batting", { "Bats, bunting, pausing,", "star swings and streaks." }, RED_TITLE, 226, 42, 95, 0, MOD_BATS,
      MOD_STAR_PITCH - MOD_BATS },
    { "Pitching", { "Stamina, slow pitches,", "star pitches and a clock." }, PURPLE_TITLE, 397, 39, 94, 50, MOD_STAR_PITCH,
      MOD_BOBBLES - MOD_STAR_PITCH },
    { "Fielding", { "Bobbles, bad throws", "and the drop spot." }, GREEN_TITLE, 227, 28, 91, 70, MOD_BOBBLES,
      MOD_DUPLICATES - MOD_BOBBLES },
    { "Teams", { "Copies, stars, stats,", "chemistry and captains." }, YELLOW_TITLE, 30, 41, 86, 60, MOD_DUPLICATES,
      MOD_HAZARDS - MOD_DUPLICATES },
    { "Stadiums", { "Hazards, night games,", "blocks and wind." }, BLUE_TITLE, 287, 34, MOD_PAGE_NO_CHARACTER, 0,
      MOD_HAZARDS, MOD_REPLAYS - MOD_HAZARDS },
    { "Extras", { "Replays, intros, live", "stats and homer distance." }, ORANGE_TITLE, 135, 26, 90, 0, MOD_REPLAYS, MOD_SERIES - MOD_REPLAYS },
};

// In the order of MOD. A help text has one or two lines, and each line has to fit the help panel.
const ModText modTexts[MOD_COUNT] = {
    // Rules
    { "Innings" },
    { "Mercy Rule" },
    { "Extra Innings",
      { "NORMAL", "NO LIMIT", "RUNNER ON 2ND" },
      { "A tied game gets up to 3 extra innings.\n"
          "If it's still tied after those, it ends as a tie.",
        "A tied game keeps getting extra innings\n"
          "until one team wins.",
        "Like NO LIMIT, but each team starts with a runner on\n"
          "2nd, whose chemistry is off until they next bat." } },
    { "Star Skills",
      { "OFF", "NORMAL", "UNLIMITED" },
      { "Nobody can use star pitches or star swings,\n"
          "and there are no star chances.",
        "Star pitches and star swings cost team stars.\n"
          "A team can hold up to 5.",
        "Both teams are filled back up to 5 stars\n"
          "before every pitch." } },
    { "Star Cost",
      { "NORMAL", "1 STAR" },
      { "Captain star skills cost your team's captain 1 star.\n"
          "They cost other captains on your team 2 stars.",
        "Captain star skills cost 1 star for everyone,\n"
          "even if they aren't your team's captain." } },
    { "Star Chances",
      { "NORMAL", "MORE" },
      { "3 of 10 at bats with empty bases are star chances.\n"
          "The team that wins the at bat gets a star.",
        "3 of 4 at bats with empty bases are star chances.\n"
          "The team that wins the at bat gets a star." } },
    // Batting
    { "Bats",
      { "NORMAL", "LEFTY", "RIGHTY" },
      { "Lefty bats have their sweet spot on the wrong side.\n"
          "This is a mistake in the original game.",
        "Righties get the lefty mistake too, so every bat\n"
          "has its sweet spot on the wrong side.",
        "Fixes the mistake for lefties, so every bat\n"
          "has its sweet spot in the right place." } },
    { "Bunting",
      { "ON", "OFF" },
      { "Hold B to bunt.",
        "Nobody can bunt. Holding B does nothing." } },
    { "Star Swing",
      { "NORMAL", "RANDOM" },
      { "Every character uses their own star swing.",
        "Every batter gets a random captain's star swing,\n"
          "with a new one each time they come up to bat." } },
    { "Hot Streaks",
      { "OFF", "ON" },
      { "Getting hits doesn't change how a player bats.",
        "3 hits in a row add 10 percent power to charged swings\n"
          "and aim others at gaps. 4 hits double it. Outs end it." } },
    { "Batter Pausing",
      { "ON", "LIMITED", "OFF" },
      { "The batting team can pause at any time.",
        "The batting team can't pause while the batter\n"
          "swings, charges or bunts. The pitching team can.",
        "The batting team can never pause.\n"
          "The pitching team still can." } },
    // Pitching
    { "Star Pitch",
      { "NORMAL", "RANDOM" },
      { "Every character uses their own star pitch.",
        "Every pitcher gets a random captain's star pitch,\n"
          "with a new one for each batter." } },
    { "Stamina",
      { "NORMAL", "LOW", "ENDLESS" },
      { "Pitchers tire after 7 star pitches or runs in total.\n"
          "After that, charge pitches slow down and curves are gone.",
        "Pitchers tire after 1 star pitch or run.\n"
          "After that, charge pitches slow down and curves are gone.",
        "Pitchers never get tired, no matter how many\n"
          "star pitches they throw or runs they give up." } },
    { "Star Fatigue",
      { "ON", "OFF" },
      { "Each star pitch tires the pitcher as much as\n"
          "giving up a run does.",
        "Star pitches don't tire the pitcher.\n"
          "Only giving up runs does." } },
    { "Pitch Clock",
      { "OFF", "ON" },
      { "There is no time limit to pitch.",
        "The pitcher has 10 seconds to start each pitch.\n"
          "After that, the ball is thrown automatically." } },
    { "Eephus Pitch",
      { "OFF", "ON" },
      { "Holding up on the D-Pad does nothing.",
        "Hold up on the D-Pad while pitching for a pitch at\n"
          "speed 65, about half as fast as a normal one." } },
    // Fielding
    { "Bobbles",
      { "NORMAL", "LESS", "OFF", "ALWAYS" },
      { "Fielders drop 1 to 10 of every 100 normal hits,\n"
          "and up to 15 of every 100 very hard hits.",
        "Fielders never drop normal hits, but still drop\n"
          "up to 15 of every 100 very hard hits.",
        "Fielders never drop a hit.",
        "Fielders drop every hit that they reach\n"
          "before it has rolled or touched a wall." } },
    { "Bad Throws",
      { "NORMAL", "HALF", "ALWAYS" },
      { "20 of every 100 throws between teammates\n"
          "with bad chemistry miss their target.",
        "Half of all throws between teammates\n"
          "with bad chemistry miss their target.",
        "Every throw between teammates\n"
          "with bad chemistry misses its target." } },
    { "Drop Spot",
      { "LANDING", "SHADOW", "OFF" },
      { "The marker on the ground shows\n"
          "where a hit ball will land.",
        "The marker stays right under the ball.\n"
          "It doesn't show where the ball will land.",
        "There is no marker on the ground.\n"
          "You have to judge where the ball will land." } },
    // Teams
    { "Copies",
      { "OFF", "ON" },
      { "Once a character is picked, nobody can pick\n"
          "that character again, not even in another color.",
        "Pick anyone again, even captains. Random teams can\n"
          "repeat too. Copies have good chemistry. Not in Challenge." } },
    { "Captains",
      { "ON TEAM", "OPTIONAL" },
      { "The captain you choose always plays on the team.",
        "Teams start empty, and random teams leave your captain\n"
          "out. You can still pick them. Not in Challenge." } },
    { "Starting Stars",
      { "AUTO", "0", "1", "2", "3", "4", "5" },
      { "Each team starts with the stars shown at team select.\n"
          "Better chemistry with the captain gives more.",
        "Both teams start the game with no stars.",
        "Both teams start the game with 1 star.",
        "Both teams start the game with 2 stars.",
        "Both teams start the game with 3 stars.",
        "Both teams start the game with 4 stars.",
        "Both teams start the game with 5 stars." } },
    { "Character Stats",
      { "NORMAL", "EDITED", "RANDOM" },
      { "Every character has their usual stats.\n"
          "Press Y to change them.",
        "Characters have the stats that you gave them,\n"
          "in every mode. Press Y to change them.",
        "Batting, bunting, speed, throwing and pitching stats\n"
          "are random and new every game. Not in Challenge." } },
    { "Chemistry",
      { "NORMAL", "VARIANTS", "ALL GOOD", "ALL BAD" },
      { "Pairs have a chemistry score from 0 to 100.\n"
          "90 or more is good. Under 20 is bad.",
        "Copies and color variants of the same character get\n"
          "a score of 99, which is good. Others stay the same.",
        "Every pair has a score of 100. Everyone throws fast\n"
          "to each other and hits better with runners on base.",
        "Every pair has a score of 0. No fast throws,\n"
          "and any throw can miss its target." } },
    { "Captain Stars",
      { "CAPTAIN", "REGULAR" },
      { "Captains have their special star pitch and swing,\n"
          "such as Mario's fireball.",
        "Captains lose their special star skills and use\n"
          "a regular star pitch and swing." } },
    { "Monty Speed",
      { "NORMAL", "70" },
      { "Monty Mole's running speed is 60, as usual.",
        "Monty Mole's running speed goes up from 60 to 70." } },
    { "Toads",
      { "NORMAL", "FIXED" },
      { "Red Toad's bat reaches farther than other Toads'.\n"
          "The other Toads catch from farther away than Red.",
        "All 5 Toads get Red Toad's longer bat reach\n"
          "and the other Toads' longer catching reach." } },
    // Stadiums
    { "Hazards",
      { "ON", "OFF" },
      { "Every stadium has its hazards, such as Thwomps,\n"
          "Chain Chomps, barrel cannons and spinning floors.",
        "Nothing on any field can stop the ball or a player.\n"
          "Peach Garden's blocks and all star targets are gone." } },
    { "Stadium Look",
      { "ORIGINAL", "NIGHT", "SECOND", "RANDOM" },
      { "Every stadium looks as it does in the original game.",
        "Games are played at night, under the moon,\n"
          "with lamps, torches and lit windows.",
        "Sunset, lava glow, blue skies, autumn or cherry\n"
          "blossom. Each stadium has its own second look.",
        "Each game picks one of the three looks by chance." } },
    { "Garden Blocks",
      { "MIXED", "BRICK", "METAL", "NOTE", "MYSTERY" },
      { "Peach Garden has 6 mystery, 4 note,\n"
          "4 metal and 2 brick blocks.",
        "All 16 blocks in Peach Garden are brick. When hit,\n"
          "they break or turn into a metal or note block.",
        "All 16 blocks in Peach Garden are metal.\n"
          "The ball bounces off and they never break.",
        "All 16 blocks in Peach Garden are note blocks.\n"
          "They spring the ball back.",
        "All 16 blocks in Peach Garden are mystery blocks.\n"
          "They break or turn into a metal or note block." } },
    { "Castle Shake",
      { "ON", "OFF" },
      { "In Bowser's Castle, the screen shakes for 1 second\n"
          "when a Thwomp hits the ground.",
        "In Bowser's Castle, the screen stays still\n"
          "when a Thwomp hits the ground." } },
    { "Wind",
      { "OFF", "ON" },
      { "There is no wind in any stadium.",
        "Wind of 5 to 20 mph pushes hit balls. It changes every\n"
          "inning, and the arrow at the top right shows it." } },
    // Extras
    { "Replays",
      { "ON", "OFF" },
      { "Big plays and strikeouts for the third out are shown\n"
          "again, hits with their speed, angle and distance.",
        "The game goes on right after a big play,\n"
          "with no replay." } },
    { "Ball Trail",
      { "ON", "OFF" },
      { "Pitches and hits leave a colored streak\n"
          "behind the ball.",
        "Pitches and hits leave no streak behind the ball." } },
    { "Homer Distance",
      { "OFF", "ON" },
      { "Home runs don't show how far they went.",
        "After a home run, the screen shows how many feet\n"
          "from home plate the ball lands." } },
    { "Live Stats",
      { "OFF", "NEW BATTER", "ALWAYS" },
      { "The batter and the pitcher only have\n"
          "their pictures on the screen.",
        "Shows the batter's hits and average and the pitcher's\n"
          "pitch count for 5 seconds when a new batter comes up.",
        "Shows the batter's hits and average and the pitcher's\n"
          "pitch count before every pitch." } },
    { "Intros",
      { "ON", "OFF" },
      { "A stadium tour and the lineups open the game. The batter\n"
          "and pitcher face off in a short scene in key moments.",
        "The game starts as soon as the teams have loaded.\n"
          "The batter and pitcher have no face-off scenes." } },
    { "Stadium Organ",
      { "OFF", "ON" },
      { "The stadium's music plays between pitches,\n"
          "and some at bats have no music.",
        "An organ plays between pitches with a runner on\n"
          "2nd or 3rd, for some new batters and strikeouts." } },
    { "7th Inning Stretch",
      { "OFF", "ON" },
      { "The 7th inning has no break for a song.",
        "In the middle of the 7th, the fielding team sings\n"
          "Take Me Out to the Ball Game. Press A to skip." } },
    // On the Play Ball page
    { "Series" },
};
