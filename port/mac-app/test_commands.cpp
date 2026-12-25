// Test commands for the macOS build only; the iOS app does not contain them.
//
// Missions, spawning and loading are scripted in Lua 5.1, and the retail executable still has the
// Lua compiler and the whole script library. A line "cmd lua <code>" or "cmd file <path>" in the
// input script (input_script.cpp) runs a chunk in the game's script state, between two passes of the
// main loop, and prints what the chunk returns. That reaches places and missions without
// playing up to them, so that more of the game can be loaded and its shaders recorded. A chunk
// that defines a global function WD_TICK has it called in every pass of the main loop.
//
// Addresses belong to game.xex 0.0.0.6 (title 555308B7, media 54A95DF1).
#include "watchdogs_pch.h"

#include "cheats.h"

#include <atomic>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>

REX_EXTERN(sub_8252BE40);         // game allocator (size)
REX_EXTERN(sub_82403398);         // and its free
REX_EXTERN(sub_8332CE00);         // lua_gettop
REX_EXTERN(sub_8332CE18);         // lua_settop
REX_EXTERN(sub_8332D468);         // lua_tolstring
REX_EXTERN(sub_8332FCC0);         // luaL_loadbuffer
REX_EXTERN(__imp__sub_8332E260);  // lua_pcall
REX_EXTERN(sub_831954E0);         // finds one of the game mode's services by the hash of its name
REX_EXTERN(sub_82636F50);         // the local player
REX_EXTERN(sub_82CAC140);         // CMissionActivationService::StopMission (player, mission, reason)
REX_EXTERN(sub_82C95330);         // CMissionActivationService::StartMission (player, mission, flag)

namespace {
std::mutex g_mutex;
std::string g_code;
std::atomic<bool> g_has_code{false};

std::atomic<bool> g_tick{false};  // a chunk defined a function WD_TICK: call it in every pass

void RunChunk(PPCContext& ctx, uint8_t* base, u32 state, const std::string& code, bool quiet = false) {
  const std::string text = "local f,e=loadstring([=====[" + code +
                           "]=====]) if not f then return e end "
                           "local ok,r=pcall(f) return (ok and '' or 'ERROR ')..tostring(r)";
  const PPCContext saved = ctx;
  ctx.r1.u64 -= 256;
  ctx.r3.u64 = text.size() + 16;
  sub_8252BE40(ctx, base);
  const u32 buffer = ctx.r3.u32;
  if (buffer) {
    for (size_t i = 0; i <= text.size(); ++i) REX_STORE_U8(buffer + 8 + i, text[i]);
    for (size_t i = 0; i < 6; ++i) REX_STORE_U8(buffer + i, "=test"[i]);
    ctx.r3.u64 = state;
    sub_8332CE00(ctx, base);
    const u32 top = ctx.r3.u32;
    ctx.r3.u64 = state;
    ctx.r4.u64 = buffer + 8;
    ctx.r5.u64 = text.size();
    ctx.r6.u64 = buffer;
    sub_8332FCC0(ctx, base);
    if (ctx.r3.u32 == 0) {
      ctx.r3.u64 = state;
      ctx.r4.u64 = 0;
      ctx.r5.u64 = 1;
      ctx.r6.u64 = 0;
      __imp__sub_8332E260(ctx, base);
    }
    ctx.r3.u64 = state;
    ctx.r4.s64 = -1;
    ctx.r5.u64 = 0;
    sub_8332D468(ctx, base);
    std::string out;
    for (u32 a = ctx.r3.u32; a && out.size() < 60000; ++a) {
      const char c = static_cast<char>(REX_LOAD_U8(a));
      if (!c) break;
      out += c;
    }
    if (!quiet || out != "nil") std::fprintf(stderr, "lua[%08X]: %s\n", state, out.c_str());
    if (quiet && out.starts_with("ERROR")) g_tick.store(false);
    ctx.r3.u64 = state;
    ctx.r4.u64 = top;
    sub_8332CE18(ctx, base);
    ctx.r3.u64 = buffer;
    sub_82403398(ctx, base);
  }
  ctx = saved;
}

// Missions are identified by the CRC-32 of their name, for example "Main_Missions.A01_M01".
u32 MissionId(const std::string& name) {
  u32 crc = ~0u;
  for (const unsigned char c : name) {
    crc ^= c;
    for (int bit = 0; bit < 8; ++bit) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
  }
  return ~crc;
}

std::atomic<u32> g_stop{0}, g_start{0}, g_reason{3};

void ChangeMission(PPCContext& ctx, uint8_t* base, u32 stop, u32 start) {
  const PPCContext saved = ctx;
  ctx.r1.u64 -= 256;
  const u32 key = ctx.r1.u32 + 128;
  REX_STORE_U32(key, 0xD434C61Du);
  ctx.r3.u64 = REX_LOAD_U32(0x84085960u);
  ctx.r4.u64 = key;
  sub_831954E0(ctx, base);
  const u32 service = ctx.r3.u32 ? REX_LOAD_U32(ctx.r3.u32 + 80) : 0;
  REX_STORE_U32(key, 0x187A7489u);
  ctx.r3.u64 = REX_LOAD_U32(0x84085960u);
  ctx.r4.u64 = key;
  sub_831954E0(ctx, base);
  if (ctx.r3.u32) sub_82636F50(ctx, base);
  const u32 player = ctx.r3.u32 ? REX_LOAD_U32(ctx.r3.u32 + 24) : 0;
  std::fprintf(stderr, "mission: service %08X player %08X stop %08X start %08X\n", service, player,
               stop, start);
  if (service) {
    if (stop) {
      ctx.r3.u64 = service;
      ctx.r4.u64 = player;
      ctx.r5.u64 = stop;
      ctx.r6.u64 = g_reason.load();  // 3 succeeded; after an abort (1) the game starts it again
      sub_82CAC140(ctx, base);
    }
    if (start) {
      ctx.r3.u64 = service;
      ctx.r4.u64 = player;
      ctx.r5.u64 = start;
      ctx.r6.u64 = 0;
      sub_82C95330(ctx, base);
    }
  }
  ctx = saved;
}
}  // namespace

void RunEngineCommand(const std::string& text) {
  std::istringstream words(text);
  std::string name, rest;
  words >> name;
  std::getline(words >> std::ws, rest);
  if (name == "mission") {  // mission <to start or -> [<to stop> [abort]]
    std::istringstream names(rest);
    std::string start, stop;
    names >> start >> stop;
    std::string how;
    names >> how;
    g_reason.store(how == "abort" ? 1 : 3);
    g_stop.store(stop.empty() ? 0 : MissionId(stop));
    g_start.store(start == "-" ? 0 : MissionId(start));
    return;
  }
  if (name == "stall") {  // holds the main loop for that many seconds, as a long shader build does
    std::this_thread::sleep_for(std::chrono::seconds(std::atoi(rest.c_str())));
    std::fprintf(stderr, "stall over\n");
    return;
  }
  if (name == "cheat") {  // cheat <number> [on|off]; without a number, the list
    std::istringstream words2(rest);
    size_t index = 0;
    std::string how;
    if (!(words2 >> index)) {
      for (size_t i = 0; i < watchdogs::Cheats().size(); ++i) {
        std::fprintf(stderr, "cheat %zu: %s %s\n", i, watchdogs::Cheats()[i].name,
                     watchdogs::CheatIsOn(i) ? "on" : "");
      }
    } else if (words2 >> how) {
      watchdogs::SetCheat(index, how == "on");
    } else {
      watchdogs::RunCheat(index);
    }
    return;
  }
  if (name == "file") {
    std::ifstream in(rest);
    std::stringstream all;
    all << in.rdbuf();
    rest = all.str();
  } else if (name != "lua") {
    std::fprintf(stderr, "cmd: no command '%s'\n", name.c_str());
    return;
  }
  std::lock_guard lock(g_mutex);
  g_code = rest;
  g_has_code.store(true);
}

// The main thread's script state, taken from the last script call the game made there.
namespace {
std::atomic<u32> g_state{0};
thread_local bool t_main = false;
}  // namespace

REX_HOOK_RAW(sub_8332E260) {
  if (t_main) g_state.store(ctx.r3.u32, std::memory_order_relaxed);
  __imp__sub_8332E260(ctx, base);
}

// Before every pass of the main loop, from the hook in cheats.cpp.
namespace watchdogs {
extern void (*g_test_pass)(PPCContext& ctx, uint8_t* base);
}
static void TestPass(PPCContext& ctx, uint8_t* base) {
  t_main = true;
  if (g_start.load(std::memory_order_relaxed) || g_stop.load(std::memory_order_relaxed)) {
    const u32 stop = g_stop.exchange(0);
    ChangeMission(ctx, base, stop, g_start.exchange(0));
  }
  const u32 state = g_state.load(std::memory_order_relaxed);
  if (state && g_has_code.load(std::memory_order_relaxed) && g_has_code.exchange(false)) {
    std::string code;
    {
      std::lock_guard lock(g_mutex);
      code = g_code;
    }
    if (code.find("WD_TICK") != std::string::npos) g_tick.store(true);
    RunChunk(ctx, base, state, code);
  }
  if (state && g_tick.load(std::memory_order_relaxed)) {
    RunChunk(ctx, base, state, "if WD_TICK then return WD_TICK() end return nil", true);
  }
}
static const bool g_installed = (watchdogs::g_test_pass = &TestPass, true);
