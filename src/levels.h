#pragma once
#include "common.h"
struct ExtraLevel { std::wstring title; int diff = 1; unsigned seed = 1; int song = 0, bonus = 0, week = 0; bool current = false, fresh = false; };   // bonus: 1..5, otherwise a weekly level
extern const wchar_t* DIFF_NAME[6];
void installLevels(HMODULE cocos, HMODULE exe, bool knownBuild);
bool levelsAvailable();
void levelsFrame(bool mainMenu);
const std::vector<ExtraLevel>& extraLevels();        // this week and earlier weeks first, then the bonus levels
bool haveThisWeek(); int currentWeek();
void playExtra(int index);
void buildWeekly(const std::wstring& file, int difficulty);
void pickSong(); void setPicked(const std::wstring& file); std::wstring picked();
bool levelsBusy(); std::wstring levelsStatus();
