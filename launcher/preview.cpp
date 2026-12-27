// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 theghostonline
//
// The launcher on the Mac: presses buttons, then writes what the screen shows as a picture.
//   preview <fonts> <report> <out.ppm> [up down left right cross circle triangle l1 r1 options wait]...
// <report>: what the payload would send, its parts ending in "%0"; "-": it hasn't answered,
// "x": it never will. With GAME_PICTURES=<file> the game's artwork is behind it (src/pictures.h).
//   icon <fonts> <size> <out.ppm> | splash <fonts> <out.dds>: the tile's pictures until there is artwork
//   label <fonts> <out>: the word for the tile with it, a byte for each of 512 x 96 pixels
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>

#include "bc7.hpp"
#include "ui.hpp"

namespace {
bool write(const char* path, int w, int h, const std::vector<uint32_t>& px) {
  std::ofstream out(path, std::ios::binary);
  out << "P6\n" << w << " " << h << "\n255\n";
  std::string row;
  for (const uint32_t p : px) row += char(p & 255), row += char(p >> 8 & 255), row += char(p >> 16 & 255);
  return bool(out << row);
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const std::string mode = argv[1], fonts = mode == "icon" || mode == "splash" || mode == "label" ? argv[2] : argv[1];
  const int side = mode == "icon" ? std::atoi(argv[3]) : 0;
  const bool label = mode == "label";
  const int w = label ? 512 : side ? side : mode == "splash" ? 3840 : 1920, h = label ? 96 : side ? side : mode == "splash" ? 2160 : 1080;
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr, io.DisplaySize = ImVec2(float(w), float(h));
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  const auto font = [&](const char* f) { return io.Fonts->AddFontFromFileTTF((fonts + "/" + f).c_str()); };
  const port::Fonts f = {font("oswald-latin-700-normal.ttf"), font("texgyreheroscn-bold.otf"), font("texgyreheroscn-regular.otf")};
  port::Raster screen(w, h);

  if (label) {
    constexpr float kSize = 66, kSpace = 9;
    const std::string word = "LAUNCHER";
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float x = (float(w) + kSpace - f.title->CalcTextSizeA(kSize, 1e9f, 0, word.c_str()).x - kSpace * float(word.size())) / 2;
    const ImFontGlyph* cap = f.title->GetFontBaked(kSize)->FindGlyph('H');
    for (const char& c : word) {
      dl->AddText(f.title, kSize, {x, 36 - (cap->Y0 + cap->Y1) / 2}, IM_COL32_WHITE, &c, &c + 1);
      x += f.title->CalcTextSizeA(kSize, 1e9f, 0, &c, &c + 1).x + kSpace;
    }
    ImGui::Render();
    screen.draw(ImGui::GetDrawData());
    std::string solid;
    for (const uint32_t p : screen.pixels()) solid += char(p & 255);
    return !std::ofstream(argv[3], std::ios::binary).write(solid.data(), std::streamsize(solid.size()));
  }
  if (side || mode == "splash") {
    const std::vector<uint32_t> art = side ? port::Art::paint(w, h, 0.70f, 0.36f) : port::Art::paint(w, h);
    const port::Texture picture{w, h, art.data(), true};
    if (!side) {
      const std::string dds = port::bc7::dds(art, w, h);
      return !std::ofstream(argv[3], std::ios::binary).write(dds.data(), std::streamsize(dds.size()));
    }
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float u = float(side) / 512;
    dl->AddImage(reinterpret_cast<ImTextureID>(&picture), {0, 0}, io.DisplaySize);
    dl->AddRectFilledMultiColor({0, 0}, {float(w), 250 * u}, 0xb40c0a1a, 0xb40c0a1a, 0x000c0a1a, 0x000c0a1a);
    dl->AddText(f.title, 150 * u, {34 * u, -8 * u}, IM_COL32(244, 232, 210, 255), "RDR2");
    dl->AddText(f.title, 50 * u, {39 * u, 150 * u}, IM_COL32(255, 180, 84, 255), "LAUNCHER");
    ImGui::Render();
    screen.draw(ImGui::GetDrawData());
    return !write(argv[4], w, h, screen.pixels());
  }

  port::Pictures pictures(w, h);
  if (const char* path = std::getenv("GAME_PICTURES")) {
    std::ifstream in(path, std::ios::binary);
    if (!pictures.read({std::istreambuf_iterator<char>(in), {}})) return 4;
  } else {
    pictures.paint();
  }
  port::Launcher ui(f, pictures);
  if (!std::strcmp(argv[2], "x") || !std::strcmp(argv[2], "xx")) {  // no loader, or a loader and no answer
    ui.failed(argv[2][1] == 'x');
  } else if (std::strcmp(argv[2], "-")) {
    std::string got = argv[2];
    for (size_t at; (at = got.find("%0")) != std::string::npos;) got.replace(at, 2, 1, '\0');
    port::Report r;
    if (!port::read_report(got, r)) return 3;
    ui.show(r);
  }
  static const std::map<std::string, uint32_t> kButtons = {
      {"up", port::kUp}, {"down", port::kDown}, {"left", port::kLeft}, {"right", port::kRight}, {"cross", port::kCross},
      {"circle", port::kCircle}, {"triangle", port::kTriangle}, {"l1", port::kL1}, {"r1", port::kR1}, {"options", port::kOptions}};
  double slowest = 0, total = 0;
  int frames = 0;
  const auto frame = [&](uint32_t press) {
    const auto t0 = std::chrono::steady_clock::now();
    io.DeltaTime = 1.0f / 60;
    ImGui::NewFrame();
    ui.draw(press, io.DeltaTime);
    ImGui::Render();
    screen.draw(ImGui::GetDrawData());
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (frames) slowest = std::max(slowest, ms);
    total += ms, frames++;
  };
  for (int i = 4; i <= argc; i++) {
    const auto b = i < argc ? kButtons.find(argv[i]) : kButtons.end();
    if (i < argc && b == kButtons.end() && std::strcmp(argv[i], "wait")) return 2;
    if (b != kButtons.end()) frame(b->second);
    for (int k = 0; k < (i == argc ? 240 : 4) && !(i == argc && ui.still()); k++) frame(0);
  }
  std::printf("%d frames, %.1f ms each, %.1f at most; still %d, leaving %d\n%s", frames, total / frames, slowest, ui.still(),
              ui.leaving(), ui.settings().c_str());
  return !write(argv[3], w, h, screen.pixels());
}
