// Cheats for Watch Dogs: switches and one-time gifts, shown by ios-app/game_cheats.mm.
#pragma once

#include <cstddef>
#include <span>

namespace watchdogs {

struct Cheat {
  const char* section;
  const char* name;
  const char* note;  // may be empty
  bool is_switch;    // stays on until it is switched off; otherwise it happens once
};

std::span<const Cheat> Cheats();

// All of these from any thread. Switches are off whenever the game starts.
void SetCheat(size_t index, bool on);
bool CheatIsOn(size_t index);

enum class CheatState {
  kIdle,
  kWaiting,  // asked for, not carried out yet
  kDone,
  kNotNow,  // the player was not in the city: a menu, a film or a loading screen
};
void RunCheat(size_t index);  // one that happens once
CheatState GetCheatState();   // of the last RunCheat

// The game is starting (Xenith can start it more than once in one process).
void ForgetCheats();

}  // namespace watchdogs
