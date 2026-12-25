// Watch Dogs, game.xex 0.0.0.6 (title 555308B7, disc 2, media 54A95DF1). Hooks into the translated
// code, added as the port needs them.
#include "watchdogs_pch.h"

#include "cheats.h"

#include <rex/filesystem/file_system.h>
#include <rex/filesystem/mount.h>
#include <rex/kernel/title_paths.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>

#include <sched.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <unordered_set>

// The install disc. Disc 1 holds most of the world (7 GB) in two folders, "installation1" and
// "installation2". On a console the launcher (default.xex) copies each into a content package on
// the hard disk. game.xex then looks for the two packages, opens them as the drives cache_1: and
// cache_2:, and adds "1" and "2" to its list of places to look for a file (sub_831688E8).
//
// The port keeps the Disc 1 image next to the game's and reads the folders where they are: the
// image is mounted as a second device and the two drives are links to its folders, so nothing is
// copied or unpacked.
namespace {

constexpr std::string_view kInstallDevice = "\\Device\\WatchDogsInstallDisc";
constexpr u32 kHardDisk = 1;             // the runtime's only storage device
constexpr u32 kNumberFormat = 0x822F9E08;  // "%d"

void ForgetStartedThreads();  // below, with the thread names

bool MountInstallDisc() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  if (!runtime) {
    return false;
  }
  rex::filesystem::IFileSystem& files = runtime->GetFileSystem();
  if (std::ranges::none_of(files.GetMounts(),
                           [](const auto& mount) { return mount.path == kInstallDevice; })) {
    const std::filesystem::path game = runtime->GetTitlePaths().game_root.Get();
    const std::filesystem::path image =
        game.parent_path() / (game.stem().string() + " Disc 1" + game.extension().string());
    std::error_code ec;
    if (!std::filesystem::is_regular_file(image, ec)) {
      REXLOG_ERROR("Install disc: '{}' is missing; the game cannot start without it",
                   image.string());
      return false;
    }
    if (auto result = files.Mount({std::string(kInstallDevice),
                                   rex::filesystem::ProviderType::kDiscImage,
                                   image,
                                   rex::filesystem::MountFlags::kNone,
                                   {}});
        !result) {
      REXLOG_ERROR("Install disc: cannot mount '{}': {}", image.string(), result.error().message);
      return false;
    }
  }
  for (const char* number : {"1", "2"}) {
    const std::string drive = std::string("cache_") + number + ":";
    (void)files.Unlink(drive);
    if (auto result = files.Link(drive, std::string(kInstallDevice) + "\\installation" + number);
        !result) {
      REXLOG_ERROR("Install disc: cannot link {}: {}", drive, result.error().message);
      return false;
    }
  }
  REXLOG_INFO("Install disc: cache_1: and cache_2: are ready");
  return true;
}

}  // namespace

// Asks the system (XAM message 0x00022005) how this disc's game is stored; the runtime reports
// success without an answer, which the game takes for "nothing installed", and it then skips the
// search above.
REX_EXTERN(__imp__sub_83164D70);
REX_HOOK_RAW(sub_83164D70) {
  // The game asks once, while it starts; Xenith may start it again.
  ForgetStartedThreads();
  watchdogs::ForgetCheats();
  if (MountInstallDisc()) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_83164D70(ctx, base);
}

REX_EXTERN(sub_824F9B78);  // string(result, format, ...)
REX_EXTERN(sub_8250ACD8);  // list<string>::push_back(list, string)
REX_EXTERN(sub_824B4720);  // string::release
REX_EXTERN(__imp__sub_831688E8);
REX_HOOK_RAW(sub_831688E8) {
  if (!MountInstallDisc()) {
    __imp__sub_831688E8(ctx, base);
    return;
  }
  const PPCContext saved = ctx;
  const u32 files = ctx.r3.u32;
  ctx.r1.u64 -= 256;
  const u32 text = ctx.r1.u32 + 128;
  REX_STORE_U32(files + 10328, kHardDisk);
  for (u32 number = 1; number <= 2; ++number) {
    ctx.r3.u64 = text;
    ctx.r4.u64 = kNumberFormat;
    ctx.r5.u64 = number;
    sub_824F9B78(ctx, base);
    ctx.r3.u64 = files + 10332;
    ctx.r4.u64 = text;
    sub_8250ACD8(ctx, base);
    if (REX_LOAD_U32(text) != 0) {
      ctx.r3.u64 = text;
      ctx.r4.u64 = text;
      sub_824B4720(ctx, base);
    }
  }
  ctx = saved;
  ctx.r3.u64 = 1;
}

// Physical memory at exact addresses.
//
// The engine lays its heap out by hand: it asks for 64 KB (or 24 KB) at one physical address after
// another, chosen so that the 4 KB-page window, which starts one page into physical memory, shows
// each slot at a 64 KB boundary, and later finds a block's slot by masking its address. A request
// for an exact place names the first and the last byte. The runtime rounds the last byte up to the
// next page and counts that page in, and as it fills a range from the top, every slot came out
// 4 KB too high. Blocks then reached into memory nobody owned, and the first file read into one
// failed ("Unknown file with ReadFile()"). These two wrappers of XPhysicalAlloc name the start of
// the last page instead, which the runtime does not round. Larger pages are not affected.
namespace {
constexpr u32 kPage = 0x1000;
constexpr u32 kLargerPages = 0x20000000 | 0x80000000;
}  // namespace

REX_EXTERN(__imp__MmAllocatePhysicalMemoryEx);
REX_EXTERN(__imp__sub_824B7598);  // (size, physical address or -1, alignment, protection)
REX_HOOK_RAW(sub_824B7598) {
  const u32 size = ctx.r3.u32;
  const u32 address = ctx.r4.u32;
  if (address != ~0u && (ctx.r6.u32 & kLargerPages) == 0 && size >= kPage &&
      ((size | address) & (kPage - 1)) == 0) {
    const PPCContext saved = ctx;
    ctx.r3.u64 = 0;
    ctx.r4.u64 = size;
    ctx.r5.u64 = saved.r6.u32;
    ctx.r6.u64 = address;
    ctx.r7.u64 = address + size - kPage;
    ctx.r8.u64 = 0;
    __imp__MmAllocatePhysicalMemoryEx(ctx, base);
    const u32 result = ctx.r3.u32;
    ctx = saved;
    if (result != 0) {
      ctx.r3.u64 = result;
      return;
    }
  }
  __imp__sub_824B7598(ctx, base);
}

REX_EXTERN(__imp__sub_824B7620);  // (size, lowest, highest, alignment, protection)
REX_HOOK_RAW(sub_824B7620) {
  if ((ctx.r7.u32 & kLargerPages) == 0 && ctx.r5.u32 != ~0u &&
      (ctx.r5.u32 & (kPage - 1)) == kPage - 1) {
    ctx.r5.u64 = ctx.r5.u32 - (kPage - 1);
  }
  __imp__sub_824B7620(ctx, base);
}

// The XDK Direct3D library waits for the GPU (ring buffer space, fences, the swap) in loops that
// call sub_824BD748 until the GPU has caught up. The check pauses with db16cyc instructions, which
// translate to nothing, so the waiting thread would spin a host core. A check that says "keep
// waiting" (1) yields during the first millisecond of a wait, so short waits end as soon as the GPU
// catches up, and sleeps 0.1 ms at a time after that.
namespace {
using Clock = std::chrono::steady_clock;
thread_local u32 g_gpu_wait = 0;
thread_local Clock::time_point g_gpu_wait_started;
thread_local Clock::time_point g_gpu_wait_checked;
}  // namespace

REX_EXTERN(__imp__sub_824BD748);
REX_HOOK_RAW(sub_824BD748) {
  const u32 wait = ctx.r3.u32;
  __imp__sub_824BD748(ctx, base);
  if (ctx.r3.u32 == 0) {
    g_gpu_wait = 0;
    return;
  }
  const Clock::time_point now = Clock::now();
  if (wait != g_gpu_wait || now - g_gpu_wait_checked > std::chrono::milliseconds(5)) {
    g_gpu_wait = wait;
    g_gpu_wait_started = now;
  }
  if (now - g_gpu_wait_started < std::chrono::milliseconds(1)) {
    sched_yield();
  } else {
    const timespec pause = {0, 100000};
    nanosleep(&pause, nullptr);
  }
  g_gpu_wait_checked = Clock::now();
}

// Thread names.
//
// The game creates its threads running and names each one straight after that (the SetThreadName
// exception, raised through sub_838CFC28). In the runtime the new thread stores its own first name
// without the lock that the creator's naming takes, so both could replace the same string at once
// and free it twice; the game then ended with an abort while it started. The creator's naming
// therefore waits until the new thread has reached its guest start routine (sub_838E0CA0), which is
// after the runtime is done with the name. Thread numbers are never used twice.
namespace {
std::mutex g_threads_lock;
std::condition_variable g_thread_started;
std::unordered_set<u32> g_started_threads;

void ForgetStartedThreads() {
  std::lock_guard guard(g_threads_lock);
  g_started_threads.clear();
}
}  // namespace

REX_EXTERN(__imp__sub_838E0CA0);
REX_HOOK_RAW(sub_838E0CA0) {
  const u32 thread = REX_LOAD_U32(REX_LOAD_U32(ctx.r13.u32 + 256) + 332);
  {
    std::lock_guard guard(g_threads_lock);
    g_started_threads.insert(thread);
  }
  g_thread_started.notify_all();
  __imp__sub_838E0CA0(ctx, base);
}

// RaiseException(code, flags, argument count, arguments).
REX_EXTERN(__imp__sub_838CFC28);
REX_HOOK_RAW(sub_838CFC28) {
  constexpr u32 kSetThreadName = 0x406D1388;
  if (ctx.r3.u32 == kSetThreadName && ctx.r6.u32 != 0) {
    const u32 thread = REX_LOAD_U32(ctx.r6.u32 + 8);
    if (thread != ~0u) {
      // A thread created suspended does not start before it has its name, and is in no danger.
      std::unique_lock guard(g_threads_lock);
      g_thread_started.wait_for(guard, std::chrono::milliseconds(50),
                                [&] { return g_started_threads.contains(thread); });
    }
  }
  __imp__sub_838CFC28(ctx, base);
}
