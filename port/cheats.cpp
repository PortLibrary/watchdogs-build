// Cheats for Watch Dogs, game.xex 0.0.0.6 (title 555308B7, disc 2, media 54A95DF1).
//
// The retail game still reads several of the developers' own cheat flags. They are fields of its
// settings object (CGameConfig, filled from engine\settings\DefaultGameConfig.xml): with them set,
// reloading does not use up the spare ammunition, the battery and Focus always count as full, and the player's car
// takes no damage. Other flags in the same object (GodMode, IgnorePlayer, reliability_unlimited,
// AllWeaponsUnlock) are read by nothing any more; invincibility and the police go through the
// functions the mission scripts use.
//
// Everything but the clip (the last hook) is carried out between two passes of the game's main loop,
// on its own thread.
#include "watchdogs_pch.h"

#include "cheats.h"

#include <rex/logging/log_category.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iterator>

REX_EXTERN(sub_831E9530);  // the local player's entity ID, 64 bits, into *r3; -1 without one
REX_EXTERN(sub_82627ED8);  // ActivateInvincibility (entity)
REX_EXTERN(sub_82627F50);  // RemoveInvincibility (entity)
REX_EXTERN(sub_82601AA0);  // FelonySystemEnable (on)
REX_EXTERN(sub_82608D28);  // ForceSetXP (points); also works out the level
REX_EXTERN(sub_826417A0);  // StartTimeLapse (hour, minute, seconds it takes)
REX_EXTERN(sub_82608FF0);  // IsLoadingScreenDisplayed

namespace watchdogs {
namespace {

constexpr u32 kConfig = 0x8408983C;       // -> the settings object
constexpr u32 kProgression = 0x8406F870;  // -> money +100, skill points +104, XP +112
constexpr int32_t kMostMoney = 9'999'999;

enum Id : size_t {
  kInvincible, kAmmo, kFocus, kBattery, kCar, kNoPolice,
  kMoney, kSkillPoints, kXp,
  kMorning, kNoon, kEvening, kNight,
  kCount,
};

constexpr Cheat kCheats[] = {
    {"Switches", "Invincible", "", true},
    {"Switches", "Unlimited Ammo", "No reloading either", true},
    {"Switches", "Unlimited Focus", "", true},
    {"Switches", "Unlimited Battery", "For hacking", true},
    {"Switches", "Indestructible Car", "The one you drive", true},
    {"Switches", "No Police", "Turn off if a mission needs a chase", true},
    {"Give", "Money", "+$10,000", false},
    {"Give", "Skill Points", "+5", false},
    {"Give", "XP", "+1,000", false},
    {"Time of Day", "Morning", "", false},
    {"Time of Day", "Noon", "", false},
    {"Time of Day", "Evening", "", false},
    {"Time of Day", "Night", "", false},
};
static_assert(std::size(kCheats) == kCount);

// Flags the game reads from its settings object.
struct Flag {
  Id cheat;
  u32 offset;
};
constexpr Flag kFlags[] = {
    {kAmmo, 164},     // ammo_unlimited
    {kFocus, 180},    // adrenaline_unlimited
    {kBattery, 176},  // battery_unlimited
    {kCar, 156},      // CarSuperHealth
};

std::atomic<bool> g_on[kCount];
std::atomic<int> g_request{-1};
std::atomic<int64_t> g_deadline{0};
std::atomic<CheatState> g_state{CheatState::kIdle};
std::atomic<bool> g_forget{false};

// Main loop only: what has been done so far.
bool g_applied[kCount];
int64_t g_next_check = 0;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// The player's entity, or 0 while there is none or a loading screen is up.
u64 Player(PPCContext& ctx, uint8_t* base) {
  sub_82608FF0(ctx, base);
  if (ctx.r3.u32 & 0xFF) {
    return 0;
  }
  const u32 out = ctx.r1.u32 + 128;
  ctx.r3.u64 = out;
  sub_831E9530(ctx, base);
  const u64 entity = REX_LOAD_U64(out);
  return entity == ~u64{0} ? 0 : entity;
}

bool Give(PPCContext& ctx, uint8_t* base, size_t cheat) {
  const u32 progression = REX_LOAD_U32(kProgression);
  const auto add = [&](u32 offset, int32_t amount, int32_t most) {
    const int32_t now = static_cast<int32_t>(REX_LOAD_U32(progression + offset));
    return now >= most ? now : std::min(now + amount, most);
  };
  const auto time = [&](u32 hour) {
    ctx.r3.u64 = hour;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 2;
    sub_826417A0(ctx, base);
    return true;
  };
  switch (cheat) {
    case kMoney:
    case kSkillPoints:
    case kXp:
      if (!progression) {
        return false;
      }
      if (cheat == kMoney) {
        REX_STORE_U32(progression + 100, add(100, 10'000, kMostMoney));
      } else if (cheat == kSkillPoints) {
        REX_STORE_U32(progression + 104, add(104, 5, 99));
      } else {
        ctx.r3.u64 = static_cast<u32>(add(112, 1'000, 999'999));
        sub_82608D28(ctx, base);
      }
      return true;
    case kMorning: return time(7);
    case kNoon: return time(13);
    case kEvening: return time(19);
    case kNight: return time(23);
    default: return false;
  }
}

}  // namespace

std::span<const Cheat> Cheats() { return kCheats; }

void SetCheat(size_t index, bool on) {
  if (index < kCount && kCheats[index].is_switch) {
    g_on[index].store(on);
    REXLOG_INFO("Cheat '{}' {}", kCheats[index].name, on ? "on" : "off");
  }
}

bool CheatIsOn(size_t index) { return index < kCount && g_on[index].load(); }

void RunCheat(size_t index) {
  if (index >= kCount || kCheats[index].is_switch) {
    return;
  }
  g_deadline.store(NowMs() + 1500);
  g_state.store(CheatState::kWaiting);
  g_request.store(static_cast<int>(index));
}

CheatState GetCheatState() {
  if (int index = g_request.load(); index >= 0 && NowMs() > g_deadline.load() &&
                                    g_request.compare_exchange_strong(index, -1)) {
    g_state.store(CheatState::kNotNow);
  }
  return g_state.load();
}

void ForgetCheats() {
  for (auto& on : g_on) {
    on.store(false);
  }
  g_request.store(-1);
  g_state.store(CheatState::kIdle);
  g_forget.store(true);
}

// Called by the hook below before every pass of the main loop.
void ApplyCheats(PPCContext& ctx, uint8_t* base) {
  if (g_forget.exchange(false)) {
    std::ranges::fill(g_applied, false);
    g_next_check = 0;
  }
  // The game itself clears ammo_unlimited now and then, so the flags are set in every pass.
  if (const u32 config = REX_LOAD_U32(kConfig)) {
    for (const Flag& flag : kFlags) {
      const bool on = g_on[flag.cheat].load(std::memory_order_relaxed);
      if (on || g_applied[flag.cheat]) {
        REX_STORE_U32(config + flag.offset, on ? 1 : 0);
        g_applied[flag.cheat] = on;
      }
    }
  }
  const int64_t now = NowMs();
  const bool asked = g_request.load(std::memory_order_relaxed) >= 0;
  const bool changed = g_on[kInvincible] != g_applied[kInvincible] ||
                       g_on[kNoPolice] != g_applied[kNoPolice];
  const bool held = g_applied[kInvincible] || g_applied[kNoPolice];
  // Missions and reloads undo both, so they are asked for again twice a second.
  if (!asked && !((changed || held) && now >= g_next_check)) {
    return;
  }
  const PPCContext saved = ctx;
  ctx.r1.u64 -= 256;
  if (const u64 player = Player(ctx, base)) {
    if (now >= g_next_check) {
      g_next_check = now + 500;
      if (const bool on = g_on[kInvincible]; on || g_applied[kInvincible]) {
        ctx.r3.u64 = player;
        on ? sub_82627ED8(ctx, base) : sub_82627F50(ctx, base);
        g_applied[kInvincible] = on;
      }
      if (const bool on = g_on[kNoPolice]; on || g_applied[kNoPolice]) {
        ctx.r3.u64 = on ? 0 : 1;
        sub_82601AA0(ctx, base);
        g_applied[kNoPolice] = on;
      }
    }
    if (int index = g_request.load(); index >= 0 && now <= g_deadline.load() &&
                                      g_request.compare_exchange_strong(index, -1)) {
      const bool done = Give(ctx, base, static_cast<size_t>(index));
      g_state.store(done ? CheatState::kDone : CheatState::kNotNow);
      REXLOG_INFO("Cheat '{}' {}", kCheats[index].name, done ? "given" : "not possible now");
    }
  }
  ctx = saved;
}

// Mac test build only (mac-app/test_commands.cpp): runs in the same place.
void (*g_test_pass)(PPCContext& ctx, uint8_t* base) = nullptr;

}  // namespace watchdogs

// One pass of the main loop.
REX_EXTERN(__imp__sub_8257E590);
REX_HOOK_RAW(sub_8257E590) {
  watchdogs::ApplyCheats(ctx, base);
  if (watchdogs::g_test_pass) {
    watchdogs::g_test_pass(ctx, base);
  }
  __imp__sub_8257E590(ctx, base);
}

// One shot of a weapon, r3. The developers' flag covers only the spare ammunition, so the player's
// clip is put back here. Everybody's weapons come this way.
REX_EXTERN(__imp__sub_82ADFC60);
REX_HOOK_RAW(sub_82ADFC60) {
  using namespace watchdogs;
  const u32 weapon = ctx.r3.u32;
  const bool players = REX_LOAD_U8(weapon + 140) != 0;
  const u32 clip = REX_LOAD_U32(weapon + 100);
  __imp__sub_82ADFC60(ctx, base);
  if (players && g_on[kAmmo].load(std::memory_order_relaxed)) {
    REX_STORE_U32(weapon + 100, clip);
  }
}
