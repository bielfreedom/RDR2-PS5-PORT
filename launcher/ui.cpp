// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 theghostonline
// Copyright (C) 2026 elripalda and the gta4-ps5 contributors (layout and drawing helpers of its hub)
#include "ui.hpp"

#include <cmath>

namespace port {
namespace {
constexpr float kW = 1920, kH = 1080, kLeftEdge = 128, kRightEdge = 1792;
constexpr float kTabsY = 128, kRuleTop = 182, kRuleBottom = 940, kHintsY = 988, kTop = 236;
constexpr float kRowH = 76, kValueX = 600, kPanelX = 1140;

constexpr ImU32 kPaper = IM_COL32(244, 232, 210, 255), kDim = IM_COL32(176, 156, 136, 255);
constexpr ImU32 kFaint = IM_COL32(158, 132, 116, 255), kGold = IM_COL32(255, 180, 84, 255);
constexpr ImU32 kInk = IM_COL32(26, 10, 12, 255), kBad = IM_COL32(255, 116, 84, 255);
constexpr ImU32 kRule = IM_COL32(244, 232, 210, 60);

ImU32 clear(ImU32 c, float a) {
  a = a > 0 ? a < 1 ? a : 1 : 0;
  return (c & 0xffffff) | ImU32(float(c >> 24) * a + 0.5f) << 24;
}
ImU32 mix(ImU32 a, ImU32 b, float t) {
  ImU32 out = 0;
  for (int k = 0; k < 32; k += 8)
    out |= ImU32(float(a >> k & 255) + (float(b >> k & 255) - float(a >> k & 255)) * t + 0.5f) << k;
  return out;
}
float smooth(float t) {
  t = t > 0 ? t < 1 ? t : 1 : 0;
  return t * t * (3 - 2 * t);
}
}  // namespace

float Launcher::ease(float& v, float target, float speed) {
  v += (target - v) * (1 - std::exp(-dt_ * speed));
  if (std::fabs(target - v) < 0.002f) v = target;
  else still_ = false;
  return v;
}

void Launcher::fade(int first, float alpha) {
  for (int i = first; alpha < 0.999f && i < dl_->VtxBuffer.Size; i++)
    dl_->VtxBuffer[i].col = clear(dl_->VtxBuffer[i].col, alpha);
}

void Launcher::rect(float x, float y, float w, float h, ImU32 c, float round) {
  dl_->AddRectFilled(at(x, y), at(x + w, y + h), c, round * s_);
}

float Launcher::width(ImFont* f, float size, const std::string& t, float space) const {
  const float w = f->CalcTextSizeA(size * s_, FLT_MAX, 0, t.c_str()).x / s_;
  return w + space * float(t.size());
}

// `middle` is where the capitals are centred. Spaced text is plain ASCII.
void Launcher::text(ImFont* f, float size, float x, float middle, ImU32 c, const std::string& t, float align, float space) {
  const float px = size * s_;
  ImFontBaked* baked = f->GetFontBaked(px);
  const ImFontGlyph* cap = baked->FindGlyph('H');
  const float y = middle - (cap->Y0 + cap->Y1) * 0.5f * (px / baked->Size) / s_;
  x -= width(f, size, t, space) * align;
  if (space <= 0) {
    dl_->AddText(f, px, at(x, y), c, t.c_str());
    return;
  }
  for (const char& ch : t) {
    dl_->AddText(f, px, at(x, y), c, &ch, &ch + 1);
    x += f->CalcTextSizeA(px, FLT_MAX, 0, &ch, &ch + 1).x / s_ + space;
  }
}

float Launcher::wrapped(ImFont* f, float size, float x, float y, float w, ImU32 c, const std::string& t, float line, float align) {
  std::string row;
  const float from = y;
  const auto put = [&] { text(f, size, x, y + size * 0.5f, c, row, align), y += size * line; };
  for (size_t i = 0; i < t.size();) {
    const size_t end = std::min(t.find(' ', i), t.size());
    const std::string word = t.substr(i, end - i), longer = row.empty() ? word : row + " " + word;
    if (!row.empty() && width(f, size, longer) > w) put(), row = word;
    else row = longer;
    i = end + 1;
  }
  if (!row.empty()) put();
  return y - from;
}

// A controller button; gives how wide it is.
float Launcher::glyph(uint32_t button, float cx, float cy, ImU32 c, float size) {
  const ImVec2 p = at(cx, cy);
  const float u = size / 30 * s_, r = 15 * u, k = 6.2f * u, t = 2.4f * u;
  switch (button) {
    case kCross:
      dl_->AddCircle(p, r, c, 40, 1.8f * u);
      dl_->AddLine({p.x - k, p.y - k}, {p.x + k, p.y + k}, c, t);
      dl_->AddLine({p.x - k, p.y + k}, {p.x + k, p.y - k}, c, t);
      return size;
    case kCircle:
      dl_->AddCircle(p, r, c, 40, 1.8f * u);
      dl_->AddCircle(p, k * 1.1f, c, 28, t);
      return size;
    case kTriangle:
      dl_->AddCircle(p, r, c, 40, 1.8f * u);
      dl_->AddTriangle({p.x, p.y - k * 1.15f}, {p.x + k * 1.1f, p.y + k * 0.8f}, {p.x - k * 1.1f, p.y + k * 0.8f}, c, t);
      return size;
    case kLeft | kRight:
      for (const float d : {-1.0f, 1.0f})
        dl_->AddTriangleFilled({p.x + d * 4 * u, p.y - 8 * u}, {p.x + d * 4 * u, p.y + 8 * u}, {p.x + d * 13 * u, p.y}, c);
      return size;
    case kUp | kDown:
      for (const float d : {-1.0f, 1.0f})
        dl_->AddTriangleFilled({p.x - 8 * u, p.y + d * 4 * u}, {p.x + 8 * u, p.y + d * 4 * u}, {p.x, p.y + d * 13 * u}, c);
      return size * 0.62f;
    case kOptions:
      dl_->AddRect({p.x - 14 * u, p.y - 11 * u}, {p.x + 14 * u, p.y + 11 * u}, c, 7 * u, 0, 1.8f * u);
      for (int i = -1; i <= 1; i++)
        dl_->AddLine({p.x - 6 * u, p.y + float(i) * 4.5f * u}, {p.x + 6 * u, p.y + float(i) * 4.5f * u}, c, 1.8f * u);
      return size;
    default:  // L1, R1
      dl_->AddRect({p.x - 20 * u, p.y - 13 * u}, {p.x + 20 * u, p.y + 13 * u}, c, 7 * u, 0, 1.8f * u);
      text(f_.bold, size * 0.58f, cx, cy, c, button == kL1 ? "L1" : "R1", 0.5f);
      return size * 1.36f;
  }
}

// One hint of the footer, ending at `right`; gives where the next one ends.
float Launcher::hint(float right, uint32_t button, const char* label) {
  const float x = right - width(f_.regular, 28, label), w = button == (kUp | kDown) ? 21.0f : 34.0f;
  text(f_.regular, 28, x, kHintsY, kDim, label);
  glyph(button, x - 14 - w / 2, kHintsY, kPaper, 34);
  return x - 14 - w - 44;
}

void Launcher::show(const Report& r) {
  report_ = r, told_ = true, failed_ = false;
  ini_.text = r.settings;
  lines_.clear();
  for (size_t i = 0; i < r.log.size();) {
    const size_t end = std::min(r.log.find('\n', i), r.log.size());
    lines_.push_back(r.log.substr(i, end - i));
    i = end + 1;
  }
  still_ = false;
}

void Launcher::failed(bool taken) { failed_ = true, taken_ = taken, still_ = false; }

std::string Launcher::trouble() const {
  if (failed_ && taken_)
    return "The ELF loader is there, but RDR2 PS5 PORT didn't start. This version is for firmware up to 14.42. Restart the "
           "ELF loader and try again, or look for a newer version.";
  if (failed_) return "No ELF loader answers on port 9021. Start it with your payload manager, then try again.";
  if (!told_) return "";
  if (report_.title.empty()) return "Red Dead Redemption 2 isn't installed. This needs your own PS4 copy, updated to 1.32.";
  if (report_.version != "01.32") return "Your game is version " + report_.version + ". Update it to 1.32 first.";
  return "";
}

void Launcher::ask(std::string title, std::string text, std::string yes, std::function<void()> action) {
  ask_title_ = std::move(title), ask_text_ = std::move(text), ask_yes_ = std::move(yes), action_ = std::move(action);
}

void Launcher::stay(const std::string& why) {
  leaving_ = false;
  ask("Couldn't start", why, "OK", [] {});
}

void Launcher::go(int page) {
  if (page < 0 || page >= kPages || page == page_) return;
  slide_ = page > page_ ? 1.0f : -1.0f;
  page_ = page, page_in_ = 0, row_ = 0, focus_ = 0;
  if (page == kLog) scroll_ = 1 << 20, scroll_at_ = -1;  // its end
}

const std::vector<Setting>* Launcher::rows() const {
  return page_ == kDisplay ? &display_settings() : page_ == kController ? &controller_settings() : nullptr;
}

void Launcher::change(int dir) {
  const Setting& s = (*rows())[size_t(row_)];
  const int n = int(s.choices.size()), now = chosen(ini_, s);
  ini_.set(s.key, s.choices[size_t((now + dir + n) % n)].value);
  value_in_ = 0, value_dir_ = float(dir), changed_ = true;
}

void Launcher::press(uint32_t p) {
  if (leaving_) return;
  if (action_) {
    if (p & kCross) {
      const auto action = std::move(action_);
      action_ = nullptr;
      action();
    } else if (p & kCircle) {
      action_ = nullptr;
    }
    return;
  }
  if (p & kL1) go(page_ - 1);
  if (p & kR1) go(page_ + 1);
  const bool play = p & kOptions || (page_ == kHome && p & kCross);
  if (play && failed_) failed_ = false, again_ = true;
  else if (play && !trouble().empty()) ask("Not ready yet", trouble(), "OK", [] {});
  else if (play && told_) leaving_ = true;
  if (page_ != kHome && p & kCircle) go(kHome);
  if (const auto* all = rows(); all && told_) {
    const int n = int(all->size());
    if (p & kUp) row_ = (row_ + n - 1) % n, value_in_ = 1;
    if (p & kDown) row_ = (row_ + 1) % n, value_in_ = 1;
    if (p & kLeft) change(-1);
    if (p & (kRight | kCross)) change(1);
    if (p & kTriangle)
      ask(page_ == kDisplay ? "Reset the display settings?" : "Reset the controller settings?",
          "Everything on this page goes back to how it came. Lines you added to settings.ini yourself stay.", "Reset",
          [this, all] {
            for (const Setting& s : *all) ini_.set(s.key, s.choices[size_t(s.usual)].value);
            changed_ = true, note_ = "Settings reset", note_time_ = 3;
          });
  }
  if (page_ == kLog) scroll_ += (p & kDown ? 1 : 0) - (p & kUp ? 1 : 0) + (p & kRight ? 15 : 0) - (p & kLeft ? 15 : 0);
}

void Launcher::home() {
  const float in = smooth(opened_), x = kLeftEdge + (1 - in) * -30;
  const Texture* const name = now_->name();
  if (name) {
    constexpr float kNameY = 222;
    const float w = float(name->w), h = float(name->h);
    dl_->AddImage(reinterpret_cast<ImTextureID>(name), at(x - 10, kNameY), at(x - 10 + w, kNameY + h), {0, 0}, {1, 1},
                  clear(IM_COL32_WHITE, before_ ? smooth(dressed_) : 1));
  }
  if (!name || (before_ && !before_->name() && dressed_ < 1))
    text(f_.title, 168, x - 6, 382, clear(kPaper, name ? 1 - smooth(dressed_) : 1), "RDR2");
  const float up = !name ? 0 : before_ ? smooth(dressed_) : 1;  // clear of the riders on the artwork
  text(f_.title, 60, x, 526 + up * 2, kGold, "LAUNCHER", 0, 13);
  const std::string bad = trouble();
  float y = 612 - up * 34;
  if (!bad.empty()) {
    y += wrapped(f_.regular, 34, x, y, name ? 640 : 820, kPaper, bad) + 40;
  } else if (told_) {
    std::string now;
    for (const Setting& s : display_settings()) {
      const char* label = s.choices[size_t(chosen(ini_, s))].label;
      if (std::string(s.key) == "graphics") now += std::string("   ·   ") + label + " graphics";
      else if (std::string(s.key) == "fps") now += label;
    }
    text(f_.regular, 36, x, y + 14, kPaper, now);
    y += 82 - up * 18;
  } else {  // the payload is on its way
    spin_ += dt_, still_ = false;
    text(f_.regular, 34, x, y + 14, kDim, std::string("Looking for your game") + std::string(size_t(spin_ * 3) % 4, '.'));
    y += 82 - up * 18;
  }
  const bool ready = told_ && bad.empty();
  rect(x, y, 340, 92, ready ? kPaper : clear(kPaper, 0.16f), 10);
  text(f_.bold, 44, x + 170, y + 46, ready ? kInk : kDim, "PLAY", 0.5f, 4);
  if (ready) text(f_.regular, 28, x + 372, y + 46, kDim, report_.title + ", version 1.32");
}

void Launcher::rows_page() {
  if (!told_) {
    wrapped(f_.regular, 34, kLeftEdge, kTop + 20, 900, kPaper, failed_ ? trouble() : "Waiting for your settings.");
    return;
  }
  const auto& all = *rows();
  ease(focus_, float(row_), 26);
  rect(kLeftEdge - 28, kTop + focus_ * kRowH, 960, kRowH, kPaper, 8);
  for (size_t i = 0; i < all.size(); i++) {
    const Setting& s = all[i];
    const float cy = kTop + (float(i) + 0.5f) * kRowH, over = smooth(1 - std::fabs(focus_ - float(i)));
    text(f_.bold, 38, kLeftEdge, cy, mix(kPaper, kInk, over), s.label);
    const bool here = int(i) == row_;
    const int v0 = dl_->VtxBuffer.Size;
    const float in = here ? smooth(ease(value_in_, 1, 14)) : 1;
    text(f_.bold, 38, kValueX + (1 - in) * 18 * value_dir_, cy, mix(kGold, kInk, over), s.choices[size_t(chosen(ini_, s))].label);
    fade(v0, 0.2f + 0.8f * in);
    if (over > 0.01f) glyph(kLeft | kRight, kLeftEdge + 890, cy, clear(kInk, over), 32);
  }
  const Setting& s = all[size_t(row_)];
  float y = kTop + 6;
  y += wrapped(f_.regular, 32, kPanelX, y, kRightEdge - kPanelX, kPaper, s.help) + 34;
  for (int k = 0; k < int(s.choices.size()); k++, y += 50) {
    const bool on = k == chosen(ini_, s);
    if (on) rect(kPanelX, y + 4, 5, 34, kGold);
    text(f_.bold, 32, kPanelX + 24, y + 21, on ? kGold : kFaint, s.choices[size_t(k)].label);
  }
}

void Launcher::log() {
  constexpr int kShown = 18;
  constexpr float kLine = 37;
  if (lines_.empty()) {
    text(f_.regular, 34, kLeftEdge, kTop + 34, kPaper, told_ ? "Nothing yet. It fills up when you play." : "Waiting for the log.");
    return;
  }
  const int last = std::max(0, int(lines_.size()) - kShown);
  scroll_ = std::clamp(scroll_, 0, last);
  if (scroll_at_ < 0) scroll_at_ = float(scroll_);
  ease(scroll_at_, float(scroll_), 24);
  const ImVec2 a = at(0, kTop - 10), b = at(kW, kTop - 10 + kShown * kLine + 14);
  dl_->PushClipRect(a, b, true);
  for (int i = std::max(0, int(scroll_at_) - 1); i < std::min(int(lines_.size()), int(scroll_at_) + kShown + 2); i++) {
    const std::string& line = lines_[size_t(i)];
    const float cy = kTop + (float(i) - scroll_at_) * kLine + 14;
    const bool warned = line.find("] WARN") != std::string::npos, said = line.find("] NOTE") != std::string::npos;
    std::string cut = line;
    while (width(f_.regular, 26, cut) > 1600) cut.resize(cut.size() - 1);
    text(f_.regular, 26, kLeftEdge, cy, warned ? kBad : said ? kGold : kDim, cut);
  }
  dl_->PopClipRect();
  if (last) {
    const float all = kShown * kLine, bar = std::max(60.0f, all * kShown / float(lines_.size()));
    rect(kRightEdge - 3, kTop, 3, all, clear(kPaper, 0.18f));
    rect(kRightEdge - 3, kTop + (all - bar) * scroll_at_ / float(last), 3, bar, kPaper);
  }
}

void Launcher::about() {
  float y = kTop;
  y += wrapped(f_.regular, 32, kLeftEdge, y, 780, kPaper,
               "A free, unofficial fan mod for Red Dead Redemption 2 on PS4. It changes the game in memory while it runs "
               "and never touches its files. For story mode only.") + 30;
  y += wrapped(f_.regular, 32, kLeftEdge, y, 780, kDim,
               "You need your own copy of the game, and no game files are included. Not made or endorsed by Rockstar "
               "Games, Take-Two or Sony. Free software under the GPL, version 3.");
  static const char* const kCredits[][2] = {
      {"60 fps and resolution", "armanate, KurohaXR, Jao"}, {"Graphics settings", "fresnohernandez99"},
      {"In-game menu", "Evasion3356, Halen84, femga"},
      {"Trigger and vibration feel", "OldKrab"},            {"Script functions", "ricardoofnl"},
      {"Launcher design", "elripalda"},                     {"PS5 app tools", "BlackBear"},
      {"Payload SDK", "John Törnblom"},                     {"ImGui", "Omar Cornut"}};
  y = kTop;
  for (const auto& c : kCredits) {
    text(f_.regular, 28, kPanelX - 60, y + 16, kFaint, c[0]);
    text(f_.bold, 30, kPanelX + 300, y + 16, kPaper, c[1]);
    y += 58;
  }
}

void Launcher::frame() {
  static const char* const kNames[kPages] = {"Home", "Display", "Controller", "Log", "About"};
  const float in = smooth(opened_);
  float x = kLeftEdge;
  const int v0 = dl_->VtxBuffer.Size;
  for (int i = 0; i < kPages; i++) {
    ease(lit_[i], i == page_ ? 1.0f : 0.0f, 16);
    const float w = width(f_.title, 46, kNames[i]);
    text(f_.title, 46, x, kTabsY, mix(kFaint, kPaper, lit_[i]), kNames[i]);
    if (lit_[i] > 0.01f) rect(x, kRuleTop - 4, w * smooth(lit_[i]), 4, kGold);
    x += w + 62;
  }
  const ImU32 rule = now_->name() ? clear(kRule, shade_) : kRule;  // not across the artwork
  rect(kLeftEdge, kRuleTop, kRightEdge - kLeftEdge, 1.5f, rule);
  rect(kLeftEdge, kRuleBottom, kRightEdge - kLeftEdge, 1.5f, rule);
  hints();
  fade(v0, in);
}

void Launcher::hints() {
  float r = kRightEdge;
  if (page_ == kHome) {
    r = hint(r, kCross, failed_ ? "Try again" : "Play");
  } else {
    r = hint(r, kOptions, failed_ ? "Try again" : "Play");
    r = hint(r, kCircle, "Back");
    if (rows()) r = hint(r, kTriangle, "Reset"), r = hint(r, kLeft | kRight, "Change"), r = hint(r, kUp | kDown, "Move");
    if (page_ == kLog && !lines_.empty()) r = hint(r, kLeft | kRight, "Page"), r = hint(r, kUp | kDown, "Scroll");
  }
  // L1 and R1 around the tabs, at their right
  glyph(kL1, kRightEdge - 104, kTabsY, kDim, 34);
  glyph(kR1, kRightEdge - 26, kTabsY, kDim, 34);
  if (note_time_ > 0) note_time_ -= dt_, still_ = false;
  std::string left = note_time_ > 0 ? note_ : changed_ ? "Your changes are used the next time you press Play" : "";
  if (!left.empty()) text(f_.regular, 28, kLeftEdge, kHintsY, kGold, left);
}

void Launcher::question() {
  ease(asked_, action_ ? 1.0f : 0.0f, 16);
  if (asked_ < 0.01f) return;
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  const float a = smooth(asked_);
  dl_->AddRectFilled({0, 0}, size, clear(IM_COL32(12, 4, 6, 248), a));
  const int v0 = dl_->VtxBuffer.Size;
  float y = 400 + (1 - a) * 20;
  text(f_.title, 60, kW / 2, y, kGold, ask_title_, 0.5f);
  y += 74;
  y += wrapped(f_.regular, 34, kW / 2, y, 1040, kPaper, ask_text_, 1.4f, 0.5f) + 60;
  const bool only = ask_yes_ == "OK";
  const float yes = width(f_.bold, 32, ask_yes_), no = width(f_.bold, 32, "Cancel");
  float x = kW / 2 - (52 + yes + (only ? 0 : 64 + 52 + no)) / 2;
  glyph(kCross, x + 18, y, kPaper, 36);
  text(f_.bold, 32, x + 52, y, kPaper, ask_yes_);
  if (!only) {
    x += 52 + yes + 64;
    glyph(kCircle, x + 18, y, kPaper, 36);
    text(f_.bold, 32, x + 52, y, kPaper, "Cancel");
  }
  fade(v0, a);
}

void Launcher::draw(uint32_t pressed, float dt) {
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  dt_ = dt, still_ = !pressed;
  s_ = std::min(size.x / kW, size.y / kH), ox_ = (size.x - kW * s_) / 2, oy_ = (size.y - kH * s_) / 2;
  dl_ = ImGui::GetBackgroundDrawList();
  if (pressed) press(pressed);

  ease(shade_, page_ == kHome ? 0.0f : 1.0f, 10);
  ease(dressed_, 1, 5);
  if (dressed_ >= 1) before_ = nullptr;
  for (const Pictures* p : {before_, now_}) {
    if (!p) continue;
    const float a = p == now_ && before_ ? smooth(dressed_) : 1;
    if (shade_ < 1) dl_->AddImage(reinterpret_cast<ImTextureID>(p->art()), {0, 0}, size, {0, 0}, {1, 1}, clear(IM_COL32_WHITE, a));
    if (shade_ > 0)
      dl_->AddImage(reinterpret_cast<ImTextureID>(p->calm()), {0, 0}, size, {0, 0}, {1, 1}, clear(IM_COL32_WHITE, a * shade_));
  }

  ease(opened_, 1, 4);
  ease(page_in_, 1, 13);
  const int v0 = dl_->VtxBuffer.Size;
  const float home_ox = ox_;
  ox_ += (1 - smooth(page_in_)) * 44 * slide_ * s_;
  if (page_ == kHome) home();
  else if (rows()) rows_page();
  else if (page_ == kLog) log();
  else about();
  ox_ = home_ox;
  fade(v0, smooth(page_in_) * smooth(opened_));
  frame();
  question();
  ease(leave_, leaving_ ? 1.0f : 0.0f, 7);
  if (leave_ > 0) dl_->AddRectFilled({0, 0}, size, clear(IM_COL32(0, 0, 0, 255), smooth(leave_)));
}

}  // namespace port
