// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 theghostonline
//
// The launcher's pages. How it is laid out and moves, and the drawing helpers in ui.cpp, come from
// the hub of elripalda/gta4-ps5 (GPL-3.0). Plain ImGui and the standard library: preview.cpp draws
// the same pages on the Mac.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"
#include "link.hpp"
#include "pictures.hpp"
#include "raster.hpp"
#include "settings.hpp"

namespace port {

enum Button : uint32_t {
  kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kCross = 16, kCircle = 32, kTriangle = 64, kL1 = 128, kR1 = 256, kOptions = 512
};

struct Fonts {
  ImFont *title, *bold, *regular;
};

class Launcher {
 public:
  explicit Launcher(Fonts fonts, const Pictures& pictures) : f_(fonts), now_(&pictures) {}

  // Other pictures from now on: these come up over the ones that are there.
  void dress(const Pictures& pictures) { before_ = now_, now_ = &pictures, dressed_ = 0, still_ = false; }

  // What the payload said. Until then the pages wait; `failed`: it never answered, though the loader may have `taken` it.
  void show(const Report& r);
  void failed(bool taken);
  // Draws a frame over the whole display.
  void draw(uint32_t pressed, float dt);
  // PLAY, faded out: time to send the payload and close.
  bool leaving() const { return leaving_ && leave_ > 0.99f; }
  void stay(const std::string& why);  // it couldn't be sent
  const std::string& settings() const { return ini_.text; }
  // Nothing on the screen is moving: the next frame would be the same.
  bool still() const { return still_; }
  // True once after Cross on "try again": ask the payload anew.
  bool again() { return std::exchange(again_, false); }

 private:
  enum Page { kHome, kDisplay, kController, kLog, kAbout, kPages };
  const std::vector<Setting>* rows() const;  // the settings on this page
  void go(int page);
  void press(uint32_t pressed);
  void change(int dir);
  void ask(std::string title, std::string text, std::string yes, std::function<void()> action);
  std::string trouble() const;  // why PLAY can't work, or empty

  void home();
  void rows_page();
  void log();
  void about();
  void frame();
  void hints();
  void question();

  ImVec2 at(float x, float y) const { return {ox_ + x * s_, oy_ + y * s_}; }
  float ease(float& v, float target, float speed);
  void fade(int first_vertex, float alpha);
  void rect(float x, float y, float w, float h, ImU32 c, float round = 0);
  float width(ImFont* f, float size, const std::string& t, float space = 0) const;
  void text(ImFont* f, float size, float x, float middle, ImU32 c, const std::string& t, float align = 0, float space = 0);
  float wrapped(ImFont* f, float size, float x, float y, float w, ImU32 c, const std::string& t, float line = 1.35f,
                float align = 0);
  float glyph(uint32_t button, float cx, float cy, ImU32 c, float size);
  float hint(float right, uint32_t button, const char* label);

  Fonts f_;
  const Pictures *now_, *before_ = nullptr;
  ImDrawList* dl_ = nullptr;
  float s_ = 1, ox_ = 0, oy_ = 0, dt_ = 0;

  Report report_;
  Ini ini_;
  std::vector<std::string> lines_;  // the log's
  bool told_ = false, failed_ = false, taken_ = false, changed_ = false, again_ = false;
  int page_ = kHome, row_ = 0, scroll_ = 0;

  // eased toward what they should be
  float lit_[kPages] = {}, shade_ = 0, page_in_ = 0, slide_ = 1, focus_ = 0, value_in_ = 1, value_dir_ = 0, scroll_at_ = 0;
  float dressed_ = 1, opened_ = 0, asked_ = 0, leave_ = 0, note_time_ = 0, spin_ = 0;
  bool leaving_ = false, still_ = false;
  std::string note_, ask_title_, ask_text_, ask_yes_;
  std::function<void()> action_;
};

}  // namespace port
