// The launcher's own rules: the settings file, the payload's block and report, the pages' buttons,
// and the drawing. test_launcher <fonts> [the built payload]
#include <cstdio>
#include <fstream>
#include <iterator>

#include "art.hpp"
#include "bc7.hpp"
#include "loader.hpp"
#include "ui.hpp"
#include <atomic>
#include <chrono>
#include <thread>

static int bad, all;
#define CHECK(c) do { all++; if (!(c)) bad++, std::printf("  FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } while (0)
using namespace port;

static void settings() {
  Ini ini{"# mine\nfps=30\r\n#fps=60\nxfps=1\ngrassLod=2.25"};
  CHECK(ini.get("fps") == "30" && ini.get("lod").empty() && ini.get("grassLod") == "2.25");
  ini.set("fps", "60");
  CHECK(ini.text == "# mine\nfps=60\n#fps=60\nxfps=1\ngrassLod=2.25");
  ini.set("graphics", "ultra");
  CHECK(ini.text == "# mine\nfps=60\n#fps=60\nxfps=1\ngrassLod=2.25\ngraphics=ultra\n");
  Ini twice{"fps=30\nfps=60\ncheckerboard=0\n"};
  CHECK(twice.get("fps") == "60");  // the payload takes the last one too
  twice.set("fps", "30");
  CHECK(twice.text == "fps=30\ncheckerboard=0\n");
  Ini none;
  none.set("fps", "60"), none.set("fps", "30");
  CHECK(none.text == "fps=30\n");
  std::vector<Setting> every = display_settings();
  every.insert(every.end(), controller_settings().begin(), controller_settings().end());
  for (const Setting& s : every) {
    CHECK(chosen(Ini{}, s) == s.usual && chosen(Ini{std::string(s.key) + "=junk\n"}, s) == s.usual);
    for (size_t i = 0; i < s.choices.size(); i++) {
      Ini one;
      one.set(s.key, s.choices[i].value);
      CHECK(chosen(one, s) == int(i));
    }
  }
}

static void link(const char* payload) {
  handoff h = {};
  std::memcpy(h.mark, HANDOFF_MARK, sizeof(HANDOFF_MARK));
  std::vector<unsigned char> elf(9000, 7);
  const std::vector<unsigned char> blank = elf;
  CHECK(!fill(elf, 1, false, "", "") && elf == blank);  // not our payload
  std::memcpy(&elf[123], &h, sizeof(h));
  CHECK(fill(elf, 0x1234, true, "PPSA99132", "fps=60\n"));
  std::memcpy(&h, &elf[123], sizeof(h));
  CHECK(h.tell_port == 0x1234 && h.play == 1 && !std::strcmp(h.launcher, "PPSA99132") && !std::strcmp(h.settings, "fps=60\n"));
  CHECK(elf[122] == 7 && elf[123 + sizeof(h)] == 7);
  CHECK(fill(elf, 0, false, "", ""));  // sent again: nothing of the last time is left
  std::memcpy(&h, &elf[123], sizeof(h));
  CHECK(!h.tell_port && !h.play && !h.launcher[0] && !h.settings[5]);
  const std::vector<unsigned char> before = elf;
  CHECK(!fill(elf, 0, false, "", std::string(8000, 'x')) && !fill(elf, 0, false, "PPSA99132PPSA", "") && elf == before);
  CHECK(fill(elf, 0, false, "", std::string(3999, 'x')));

  Report r;
  const std::string got("CUSA08519\0" "01.32\0fps=30\n\0log\n\0", 29);
  CHECK(read_report(got, r) && r.title == "CUSA08519" && r.version == "01.32" && r.settings == "fps=30\n" && r.log == "log\n");
  for (size_t n = 0; n < got.size(); n++) CHECK(!read_report(got.substr(0, n), r));  // cut off on the way
  if (payload) {
    std::ifstream in(payload, std::ios::binary);
    std::vector<unsigned char> real{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    CHECK(real.size() > 10000 && fill(real, 1, true, "PPSA99132", "fps=60\n"));
  }
}

static uint32_t g_px[64 * 64];
static void drawing() {
  // two triangles that share an edge cover each pixel once, whichever way they turn
  for (int turn = 0; turn < 2; turn++) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    Raster r(64, 64);
    ImGui::NewFrame();
    dl = ImGui::GetBackgroundDrawList();
    dl->Flags = 0;
    dl->AddRectFilled({0, 0}, {64, 64}, IM_COL32(0, 0, 0, 255));
    const ImVec2 a(10, 7), b(50, 13), c(47, 52), d(5, 44);
    dl->AddTriangleFilled(a, turn ? c : b, turn ? b : c, IM_COL32(255, 255, 255, 128));
    dl->AddTriangleFilled(a, turn ? d : c, turn ? c : d, IM_COL32(255, 255, 255, 128));
    ImGui::Render();
    r.draw(ImGui::GetDrawData());
    int half = 0, other = 0;
    for (const uint32_t p : r.pixels()) half += (p & 255) == 128, other += (p & 255) != 128 && (p & 255) != 0;
    CHECK(half > 1400 && other == 0);
  }
  // a picture drawn at its own size arrives as it is; shifted by a half it is mixed
  for (int i = 0; i < 64 * 64; i++) g_px[i] = 0xff000000u | uint32_t(i * 2654435761u >> 8);
  const Texture t{64, 64, g_px, true};
  for (const float off : {0.0f, 0.5f}) {
    Raster r(64, 64);
    ImGui::NewFrame();
    ImGui::GetBackgroundDrawList()->AddImage(reinterpret_cast<ImTextureID>(&t), {off, 0}, {64 + off, 64});
    ImGui::Render();
    r.draw(ImGui::GetDrawData());
    int same = 0;
    for (int i = 0; i < 64 * 64; i++) same += r.pixels()[size_t(i)] == g_px[i];
    CHECK(off == 0 ? same == 64 * 64 : same < 200);
  }
}

// The file src/pictures.h makes: 64 x 64 of artwork, a name of 20 x 10
static std::vector<unsigned char> artwork() {
  const int32_t size[4] = {64, 64, 20, 10};
  std::vector<unsigned char> file(20 + 64 * 64 * 3 + 20 * 10 * 4);
  std::memcpy(file.data(), "PIC1", 4), std::memcpy(file.data() + 4, size, 16);
  for (size_t i = 20; i < file.size(); i++) file[i] = uint8_t(i < 20 + 64 * 64 * 3 ? 200 : i * 7);
  return file;
}
static void official() {
  Pictures p(64, 64);
  const std::vector<unsigned char> good = artwork();
  p.paint();
  const uint32_t was = p.art()->px[2000];
  for (size_t cut : {size_t(0), size_t(3), size_t(19), size_t(20), good.size() - 1})
    CHECK(!p.read({good.begin(), good.begin() + long(cut)}));
  for (const auto& [at, v] : {std::pair{0, 'Q'}, {4, 65}, {8, 0}, {12, 0}, {12, 65}, {12, 21}, {15, 0x80}, {16, 0}, {16, 65}, {19, 0x80}}) {
    std::vector<unsigned char> wrong = good;
    wrong[size_t(at)] = uint8_t(v);
    CHECK(!p.read(wrong));
  }
  CHECK(!p.name() && p.art()->px[2000] == was);
  CHECK(p.read(good) && p.name() && p.name()->w == 20 && p.name()->h == 10 && !p.name()->solid);
  CHECK(!std::memcmp(p.name()->px, &good[20 + 64 * 64 * 3], 800));
  CHECK((p.art()->px[33 * 64 + 60] & 0xffffff) == 0xc8c8c8 && (p.art()->px[63 * 64 + 60] & 255) < 90);  // dark below the middle
  CHECK((p.calm()->px[33 * 64 + 60] & 255) < 80);
}

static void pages(Fonts f) {
  Pictures t(64, 64), other(64, 64);
  t.paint(), other.read(artwork());
  const auto run = [](Launcher& ui, std::initializer_list<uint32_t> presses, int frames = 60) {
    for (const uint32_t p : presses)
      for (int i = 0; i < 3; i++) ImGui::NewFrame(), ui.draw(i ? 0 : p, 1.0f / 60), ImGui::Render();
    for (int i = 0; i < frames; i++) ImGui::NewFrame(), ui.draw(0, 1.0f / 60), ImGui::Render();
  };
  Report r{"CUSA08519", "01.32", "# mine\nfps=30\n", "[ 0] INFO a\n"};
  {
    Launcher ui(f, t);
    run(ui, {kCross, kOptions, kR1, kDown, kRight, kR1, kDown, kRight, kTriangle, kR1, kR1, kR1, kR1}, 240);
    CHECK(!ui.leaving() && ui.settings().empty());  // nothing known yet: nothing happens
    CHECK(ui.still());
    ui.show(r);
    CHECK(!ui.still());
    run(ui, {kL1, kL1, kL1, kL1, kL1, kL1, kCross});
    CHECK(ui.leaving() && ui.settings() == r.settings);
    ui.stay("why");
    run(ui, {});
    CHECK(!ui.leaving());
    run(ui, {kCross});  // closes the message, doesn't play
    CHECK(!ui.leaving());
    run(ui, {kCross});
    CHECK(ui.leaving());
  }
  for (const uint32_t page : {0, int(kR1)}) {  // the artwork comes while the launcher is open
    Launcher ui(f, t);
    ui.show(r);
    run(ui, {page}, 240);
    CHECK(ui.still());
    Raster before(1920, 1080), after(1920, 1080);
    before.draw(ImGui::GetDrawData());
    ui.dress(other);
    CHECK(!ui.still());
    run(ui, {}, 240);
    CHECK(ui.still());
    after.draw(ImGui::GetDrawData());
    CHECK(before.pixels()[600 * 1920 + 1800] != after.pixels()[600 * 1920 + 1800]);
    ui.dress(other);  // and once more in the middle of it
    run(ui, {kCross}, 2);
  }
  {
    Launcher ui(f, t);
    ui.show(r);
    run(ui, {kR1, kRight});
    CHECK(ui.settings() == "# mine\nfps=0\n");
    run(ui, {kRight, kDown, kLeft, kUp, kUp, kLeft, kUp, kLeft, kUp, kUp, kRight});
    CHECK(ui.settings() == "# mine\nfps=60\ngraphics=ultra\ntiles=2\nmods=0\nrender_scale=5\n");
    run(ui, {kTriangle, kCircle});
    CHECK(ui.settings() == "# mine\nfps=60\ngraphics=ultra\ntiles=2\nmods=0\nrender_scale=5\n");
    run(ui, {kTriangle, kCross});
    CHECK(ui.settings() == "# mine\nfps=30\ngraphics=auto\ntiles=0\nmods=1\nrender_scale=0\nnative4k=1\ncheckerboard=1\nstats=0\n");
    run(ui, {kR1, kRight, kDown, kDown, kCross, kDown, kCross});  // the controller's page: its own settings only
    CHECK(ui.settings() == "# mine\nfps=30\ngraphics=auto\ntiles=0\nmods=1\nrender_scale=0\nnative4k=1\ncheckerboard=1\nstats=0\ntriggers=80\ndualsense_buttons=0\nmenu=0\n");
    run(ui, {kTriangle, kCross});
    CHECK(ui.settings() ==
          "# mine\nfps=30\ngraphics=auto\ntiles=0\nmods=1\nrender_scale=0\nnative4k=1\ncheckerboard=1\nstats=0\ntriggers=100\ndualsense_buttons=1\nmenu=1\nlight_bar=1\n");
    run(ui, {kR1, kUp, kDown, kLeft, kRight, kCircle}, 240);
    CHECK(ui.still() && !ui.leaving());
  }
  for (const char* wrong : {"title", "version", "loader", "answer"}) {
    const bool retry = *wrong == 'l' || *wrong == 'a';
    Launcher ui(f, t);
    Report w = r;
    if (*wrong == 't') w.title.clear();
    if (*wrong == 'v') w.version = "01.00";
    if (retry) ui.failed(*wrong == 'a');
    else ui.show(w);
    run(ui, {kCross});
    CHECK(!ui.leaving());
    CHECK(ui.again() == retry && !ui.again());
    run(ui, {kCross, kOptions});
    CHECK(!ui.leaving());
  }
}

// A stand-in for the console's ELF loader: takes a payload, and answers as it would (or doesn't).
static Asking::State loader(const std::string& answer, bool hang, Report& r, handoff& seen) {
  const int in = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in at = local(0);
  socklen_t size = sizeof(at);
  bind(in, reinterpret_cast<sockaddr*>(&at), size), listen(in, 1), getsockname(in, reinterpret_cast<sockaddr*>(&at), &size);
  std::thread console([&] {
    const int fd = accept(in, nullptr, nullptr);
    std::vector<unsigned char> elf(300000);
    size_t n = 0;
    for (ssize_t k; (k = recv(fd, &elf[n], elf.size() - n, 0)) > 0;) n += size_t(k);
    close(fd);
    std::memcpy(&seen, &elf[100000], sizeof(seen));
    if (hang) return;
    const int back = socket(AF_INET, SOCK_STREAM, 0);
    const sockaddr_in to = local(seen.tell_port);
    if (connect(back, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) == 0)
      for (size_t i = 0; i < answer.size(); i += 7000) send(back, &answer[i], std::min<size_t>(7000, answer.size() - i), 0);
    close(back);
  });
  std::vector<unsigned char> elf(200000, 1);
  handoff h = {};
  std::memcpy(h.mark, HANDOFF_MARK, sizeof(HANDOFF_MARK)), std::memcpy(&elf[100000], &h, sizeof(h));
  Asking asking;
  Asking::State state = asking.ask(elf, ntohs(at.sin_port));
  const auto t0 = std::chrono::steady_clock::now();
  while (state == Asking::kWaiting) {
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    state = asking.step(hang && now > 0.3 ? now + 20 : now, r);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  console.join(), close(in);
  return state;
}

static void asking() {
  Report r;
  handoff seen;
  std::string answer("CUSA08519\0" "01.32\0fps=60\n\0", 24);
  answer += std::string(200000, 'l') + '\0';
  CHECK(loader(answer, false, r, seen) == Asking::kDone && r.settings == "fps=60\n" && r.log.size() == 200000);
  CHECK(seen.tell_port && !seen.play && !seen.settings[0]);
  CHECK(loader(answer.substr(0, 5000), false, r, seen) == Asking::kNoAnswer);  // cut off
  CHECK(loader("", true, r, seen) == Asking::kNoAnswer);                       // took it, never answers
  Asking nobody;
  std::vector<unsigned char> elf(8000);
  handoff h = {};
  std::memcpy(h.mark, HANDOFF_MARK, sizeof(HANDOFF_MARK)), std::memcpy(&elf[0], &h, sizeof(h));
  CHECK(nobody.ask(elf, 1) == Asking::kNoLoader && nobody.step(0, r) == Asking::kNoLoader);  // no loader
}

// BC7 mode 6 read back as the PS5's GPU does
static uint32_t texel(const uint8_t b[16], int i) {
  int at = 0;
  const auto get = [&](int bits) {
    int v = 0;
    for (int k = 0; k < bits; k++, at++) v |= (b[at / 8] >> at % 8 & 1) << k;
    return v;
  };
  if (get(7) != 64) return 0;
  int end[4][2], index = 0;
  for (auto& e : end) e[0] = get(7), e[1] = get(7);
  const int p0 = get(1), p1 = get(1);
  for (int k = 0; k <= i; k++) index = get(k ? 4 : 3);
  uint32_t out = 0;
  for (int k = 0; k < 4; k++) {
    const int w = bc7::kWeight[index];
    out |= uint32_t(((64 - w) * (end[k][0] * 2 + p0) + w * (end[k][1] * 2 + p1) + 32) >> 6) << 8 * k;
  }
  return out;
}

static void pictures() {
  const std::vector<uint32_t> px = Art::paint(320, 180);
  const std::string dds = bc7::dds(px, 320, 180);
  CHECK(dds.size() == 148 + 320 * 180 && !std::memcmp(&dds[84], "DX10", 4) && dds[128] == 98);
  double off = 0;
  int clear = 0;
  for (int y = 0; y < 180; y++)
    for (int x = 0; x < 320; x++) {
      const uint32_t got = texel(reinterpret_cast<const uint8_t*>(&dds[148 + size_t(y / 4 * 80 + x / 4) * 16]), y % 4 * 4 + x % 4);
      const uint32_t want = px[size_t(y * 320 + x)];
      clear += got >> 24 != 255;
      for (int k = 0; k < 24; k += 8) off += std::pow(double(got >> k & 255) - double(want >> k & 255), 2);
    }
  const double psnr = 10 * std::log10(255.0 * 255.0 / (off / (320 * 180 * 3)));
  CHECK(!clear && psnr > 38);
  if (psnr <= 38) std::printf("  %.1f dB\n", psnr);
}

int main(int argc, char** argv) {
  signal(SIGPIPE, SIG_IGN);
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr, io.DisplaySize = ImVec2(64, 64), io.DeltaTime = 1.0f / 60;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  const std::string dir = argc > 1 ? argv[1] : "fonts";
  ImFont* font = io.Fonts->AddFontFromFileTTF((dir + "/texgyreheroscn-bold.otf").c_str());
  settings();
  link(argc > 2 ? argv[2] : nullptr);
  asking();
  pictures();
  official();
  ImGui::NewFrame(), ImGui::Render();
  drawing();
  io.DisplaySize = ImVec2(1920, 1080);
  pages({font, font, font});
  std::printf("%d/%d checks passed\n", all - bad, all);
  return bad != 0;
}
