#include "main/mods/career_stats.h"

#define OUTS_PER_GAME 27

int careerStats_getAverage(const CareerStats* career) {
    if (career->atBats == 0) {
        return -1;
    }
    return (career->hits * 1000 + career->atBats / 2) / career->atBats;
}

int careerStats_getEarnedRunAverage(const CareerStats* career) {
    if (career->outsPitched == 0) {
        return -1;
    }
    return (career->earnedRuns * OUTS_PER_GAME * 100 + career->outsPitched / 2) / career->outsPitched;
}

void careerStats_writeAverage(int average, char* text) {
    int divisor;

    if (average >= 1000) {
        *text++ = '0' + average / 1000;
    }
    *text++ = '.';
    for (divisor = 100; divisor > 0; divisor /= 10) {
        *text++ = '0' + average / divisor % 10;
    }
    *text = '\0';
}

static char* writeNumber(int number, char* text) {
    if (number >= 10) {
        text = writeNumber(number / 10, text);
    }
    *text++ = '0' + number % 10;
    return text;
}

void careerStats_writeHundredths(int value, char* text) {
    text = writeNumber(value / 100, text);
    *text++ = '.';
    *text++ = '0' + value / 10 % 10;
    *text++ = '0' + value % 10;
    *text = '\0';
}
