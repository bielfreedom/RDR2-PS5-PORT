// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 theghostonline
// Copyright (C) 2026 BlackBearReloaded (screen output, from ps5-native-app-boilerplate)
// Copyright (C) 2026 elripalda and the gta4-ps5 contributors (controller)
//
// The launcher on the PS5: the pages of ui.cpp drawn by raster.hpp into the screen's own memory.
#include <cstdio>
#include <ctime>

#include "../loader.hpp"
#include "../ui.hpp"
#include "heap.hpp"

extern "C" {
size_t sceKernelGetDirectMemorySize();
int sceKernelAllocateDirectMemory(int64_t from, int64_t to, size_t size, size_t align, int type, int64_t* at);
int sceKernelMapDirectMemory(void** address, size_t size, int prot, int flags, int64_t at, size_t align);
int sceKernelSendNotificationRequest(unsigned device, void* request, size_t size, int blocking);
int sceKernelUsleep(unsigned us);
int sceSystemServiceHideSplashScreen();
int sceSystemServiceLoadExec(const char* path, char* const argv[]);
int sceVideoOutOpen(int user, int bus, int index, const void* param);
int sceVideoOutSetFlipRate(int handle, int rate);
int sceVideoOutSubmitFlip(int handle, int buffer, unsigned mode, int64_t arg);
int sceVideoOutWaitVblank(int handle);
void sceVideoOutSetBufferAttribute2(void* attribute, uint64_t format, uint32_t tiling, uint32_t w, uint32_t h,
                                    uint64_t option, uint32_t dcc, uint64_t dcc_clear);
int sceVideoOutRegisterBuffers2(int handle, int set, int first, void* buffers, int count, void* attribute, int category,
                                void* option);
int sceUserServiceInitialize(void* params);
int sceUserServiceGetInitialUser(int* user);
int scePadInit();
int scePadOpen(int user, int type, int index, const void* param);
int scePadReadState(int handle, void* data);
}

#ifndef APP_FOLDER  // the Mac's stand-in console has its own
#define APP_FOLDER "/app0"
#endif

[[noreturn]] void port::stop(const char* why) {
  static struct {
    char head[45], text[3075];
  } note;
  std::snprintf(note.text, sizeof(note.text), "RDR2 Launcher: %s", why);
  sceKernelSendNotificationRequest(0, &note, sizeof(note), 0);
  sceSystemServiceLoadExec("exit", nullptr);
  for (;;) sceKernelUsleep(1000000);
}

namespace {
using port::stop;
constexpr int kWide = 1920, kHigh = 1080;
constexpr char kTitle[] = "PPSA91899", kGameTile[] = "PPSA91898", kArtwork[] = APP_FOLDER "/assets/game1.pic";

std::vector<unsigned char> read_file(const std::string& path) {
  std::vector<unsigned char> data;
  if (FILE* f = std::fopen(path.c_str(), "rb")) {
    unsigned char buf[32768];
    for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) data.insert(data.end(), buf, buf + n);
    std::fclose(f);
  }
  return data;
}

// Two pictures in the screen's memory, whose pixels lie in 128 x 128 tiles.
class Screen {
 public:
  Screen() {
    sceSystemServiceHideSplashScreen();
    video_ = sceVideoOutOpen(0xff, 0, 0, nullptr);
    if (video_ < 0) stop("the screen didn't open");
    constexpr size_t kEach = 0x1000000, kAlign = 0x200000;
    int64_t at = 0;
    void* mem = nullptr;
    if (sceKernelAllocateDirectMemory(0, int64_t(sceKernelGetDirectMemorySize()), kEach * 2, kAlign, 3, &at) < 0 ||
        sceKernelMapDirectMemory(&mem, kEach * 2, 0x33, 0, at, kAlign) < 0)
      stop("no memory for the screen");
    struct {
      void *data, *rest[3];
    } buffers[2] = {};
    for (int i = 0; i < 2; i++) buffers[i].data = to_[i] = static_cast<uint8_t*>(mem) + kEach * size_t(i);
    for (uint32_t x = 0; x < kWide; x += 4)
      across_[x / 4] = (x >> 7) << 16 | (((x << 5) & 0x380) ^ ((x << 4) & 0x400) ^ ((x << 6) & 0x800) ^ ((x << 9) & 0xa000));
    uint8_t attribute[80] = {};
    sceVideoOutSetFlipRate(video_, 0);
    sceVideoOutSetBufferAttribute2(attribute, 0x8000000022000000ull, 0, kWide, kHigh, 0, 0, 0);
    if (sceVideoOutRegisterBuffers2(video_, 0, 0, buffers, 2, attribute, 0, nullptr) < 0) stop("the screen refused its memory");
  }

  void show(const std::vector<uint32_t>& px) {
    uint8_t* const to = to_[next_];
    // 4 x 4 pixels make one line of memory: written whole, as this memory is slow in smaller bits
    for (uint32_t y = 0; y < kHigh; y += 4) {
      const uint32_t down = ((y << 4) & 0x70) ^ ((y << 5) & 0xf00) ^ ((y << 9) & 0x1000) ^ ((y << 8) & 0x4000);
      const size_t row = size_t(y >> 7) * ((kWide + 127) >> 7) << 16;
      const uint32_t* from = &px[size_t(y) * kWide];
      for (uint32_t x = 0; x < kWide / 4; x++, from += 4) {
        uint8_t* const line = to + row + (across_[x] ^ down);
        for (int i = 0; i < 4; i++) std::memcpy(line + 16 * i, from + size_t(i) * kWide, 16);
        flush(line);
      }
    }
    for (int i = 0; i < 4 && sceVideoOutSubmitFlip(video_, next_, 1, ++shown_) < 0; i++) wait();
    next_ ^= 1;
    wait();
  }
  void wait() { sceVideoOutWaitVblank(video_); }

 private:
  static void flush(const void* line) {
#ifdef __x86_64__
    __asm__ volatile("clflush (%0)" ::"r"(line) : "memory");
#else
    (void)line;
#endif
  }
  int video_, next_ = 0;
  int64_t shown_ = 0;
  uint8_t* to_[2];
  uint32_t across_[kWide / 4];
};

class Pad {
 public:
  uint32_t pressed(double now) {
    State d;
    if (!read(d)) return 0;
    static constexpr uint32_t kMap[][2] = {{0x10, port::kUp},      {0x40, port::kDown},     {0x80, port::kLeft},
                                           {0x20, port::kRight},   {0x4000, port::kCross},  {0x2000, port::kCircle},
                                           {0x1000, port::kTriangle}, {0x400, port::kL1},   {0x800, port::kR1},
                                           {0x8, port::kOptions}};
    uint32_t held = (d.ly < 64 ? port::kUp : d.ly > 192 ? port::kDown : 0) | (d.lx < 64 ? port::kLeft : d.lx > 192 ? port::kRight : 0);
    for (const auto& m : kMap)
      if (d.buttons & m[0]) held |= m[1];
    uint32_t press = first_ ? 0 : held & ~last_;  // not the button that opened the app
    const uint32_t way = held & (port::kUp | port::kDown | port::kLeft | port::kRight);
    if (press & way) again_ = now + 0.35;
    else if (way && now > again_) press |= way, again_ = now + 0.08;
    last_ = held, first_ = false;
    return press;
  }
  enum Look { kNothing, kTriangle, kKept };  // kept: the console has the controller
  Look look() {
    State d;
    if (!get(d)) return kNothing;
    return d.buttons >> 31 ? kKept : d.buttons & 0x1000 ? kTriangle : kNothing;
  }

 private:
  struct State {
    uint32_t buttons;
    uint8_t lx, ly, rest[250];
  };
  bool get(State& d) {
    if (pad_ < 0) {
      int user = -1;
      sceUserServiceInitialize(nullptr), scePadInit();
      if (sceUserServiceGetInitialUser(&user) == 0) pad_ = scePadOpen(user, 0, 0, nullptr);
      if (pad_ < 0) return false;
    }
    d = {};
    return scePadReadState(pad_, &d) == 0;
  }
  bool read(State& d) { return get(d) && !(d.buttons >> 31); }  // the top bit: the PS menu has it
  int pad_ = -1;
  uint32_t last_ = 0;
  bool first_ = true;
  double again_ = 0;
};

std::vector<unsigned char> read_payload() {
  std::vector<unsigned char> elf = read_file(APP_FOLDER "/assets/rdr2-ps5-port.elf");
  if (elf.empty()) stop("the payload is missing. Install it again");
  return elf;
}

// The game's own tile (src/tile.h): the game with the settings you have, while its picture stays up.
[[noreturn]] void start() {
  std::vector<unsigned char> elf = read_payload();
  if (!port::fill(elf, 0, true, kGameTile, "") || !port::send_payload(elf))
    stop("the ELF loader didn't answer. Start it with your payload manager, then open the game again");
  sceSystemServiceLoadExec("exit", nullptr);
  for (;;) sceKernelUsleep(1000000);
}

double seconds() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
}

// The game's own tile opens the launcher's pages when Triangle is held. The console keeps a button that was
// down before the app started to itself until it is let go, without a word about which one it is: still so
// after a second, someone is holding it. Pressed later it can be read, for 0.4 s from when nothing is down.
bool wants_pages(Pad& pad) {
  double up = 0;
  for (const double from = seconds();; sceKernelUsleep(10000)) {
    const double now = seconds();
    const Pad::Look look = pad.look();
    if (look == Pad::kTriangle || (look == Pad::kKept && now - from > 1)) return true;
    if (look == Pad::kKept) up = 0;
    else if (!up) up = now;
    else if (now - up > 0.4) return false;
  }
}
}  // namespace

int main() {
  signal(SIGPIPE, SIG_IGN);
  static Pad pad;
  const bool game_tile = !read_file(APP_FOLDER "/assets/start").empty();
  if (game_tile && !wants_pages(pad)) start();
  static Screen screen;
  ImGui::SetAllocatorFunctions([](size_t n, void*) { return port::take(n); }, [](void* p, void*) { port::give(p); });
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr, io.LogFilename = nullptr;
  io.DisplaySize = ImVec2(kWide, kHigh);
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  static std::vector<unsigned char> files[3];
  ImFont* fonts[3];
  const char* const names[3] = {"oswald-latin-700-normal.ttf", "texgyreheroscn-bold.otf", "texgyreheroscn-regular.otf"};
  for (int i = 0; i < 3; i++) {
    files[i] = read_file(std::string(APP_FOLDER "/assets/") + names[i]);
    if (files[i].empty()) stop("a font is missing. Install it again");
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    fonts[i] = io.Fonts->AddFontFromMemoryTTF(files[i].data(), int(files[i].size()), 0, &cfg);
  }
  const std::vector<unsigned char> payload = read_payload();

  // the game's own artwork; the first time it opens, the payload has yet to make it
  static port::Pictures painted(kWide, kHigh), official(kWide, kHigh);
  bool dressed = official.read(read_file(kArtwork));
  if (!dressed) painted.paint();
  static port::Raster raster(kWide, kHigh);
  static port::Launcher ui({fonts[0], fonts[1], fonts[2]}, dressed ? official : painted);

  static port::Asking asking;
  bool told = false;
  if (asking.ask(payload) == port::Asking::kNoLoader) ui.failed(false), told = true;
  for (double last = seconds();;) {
    const double now = seconds();
    port::Report report;
    if (!told) {
      const auto state = asking.step(now, report);
      if (state == port::Asking::kDone) {
        ui.show(report);
        if (!dressed && (dressed = official.read(read_file(kArtwork)))) ui.dress(official);
      }
      if (state == port::Asking::kNoAnswer) ui.failed(true);
      told = state != port::Asking::kWaiting;
    }
    if (ui.again()) {
      told = asking.ask(payload) == port::Asking::kNoLoader;
      if (told) ui.failed(false);
    }
    const uint32_t press = pad.pressed(now);
    if (!press && ui.still()) {  // the picture that is up is still right
      last = now;
      screen.wait();
      continue;
    }
    io.DeltaTime = std::clamp(float(now - last), 0.001f, 0.05f), last = now;
    ImGui::NewFrame();
    ui.draw(press, io.DeltaTime);
    ImGui::Render();
    raster.draw(ImGui::GetDrawData());
    screen.show(raster.pixels());
    if (ui.leaving()) {
      std::vector<unsigned char> elf = payload;
      if (port::fill(elf, 0, true, game_tile ? kGameTile : kTitle, ui.settings()) && port::send_payload(elf)) {
        sceSystemServiceLoadExec("exit", nullptr);
        for (;;) sceKernelUsleep(1000000);
      }
      ui.stay("The ELF loader didn't take it. Start the loader with your payload manager and press Play again.");
    }
  }
}
