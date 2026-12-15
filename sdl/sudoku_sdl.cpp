/*
 * Sudoku for the SDL3 front end (MS-DOS / FreeDOS / vmdos, Linux, Windows).
 * The game of the GTK version (../gtk3/sudoku_game.cpp): puzzles from
 * the shared generator (../shared) at Easy, Medium, Hard, Expert and
 * Extreme, the same mouse and keys, Hint, Check, Save / Load and Export to
 * Excel XML.
 */
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cstring>

#include "appbase.h"
#include "font_data.h"
#include "generatepuzzle.h"
#include "sudoku.h"

// The engine's debug log (the solver reports every step); not wanted here
void Sudoku::print_debug(const char *, ...) {}

static const char *const LEVEL_IDS[5] = {"easy", "medium", "hard", "expert", "extreme"};
static const char *const LEVEL_NAMES[5] = {"Easy", "Medium", "Hard", "Expert", "Extreme"};

class SudokuGame : public AppBase {
public:
  SudokuGame() : AppBase("Sudoku", "sudoku") {}

private:
  enum Kind : uint8_t { EMPTY_USER = 0, CLUE = 1, HINT = 2 };
  // values 0 (empty) or 1-9
  uint8_t value_[9][9] = {};
  uint8_t kind_[9][9] = {};       // CLUE / HINT cells can't be changed
  uint8_t solution_[9][9] = {};
  bool error_[9][9] = {};         // shown after Check
  int level_ = 1;
  bool started_ = false, solved_ = false;
  uint32_t startTicks_ = 0, elapsed_ = 0;
  int selX_ = 4, selY_ = 4;
  std::string status_;
  struct Undo { int x, y, old; };
  std::vector<Undo> undo_;

  // layout
  Rect board_, pad_[10], hintBtn_, checkBtn_, newBtn_;
  int cs_ = 50;

  int seconds() const {
    if (!started_) return 0;
    if (solved_) return (int)elapsed_;
    return (int)((SDL_GetTicks() - startTicks_) / 1000);
  }

  // ------------------------------------------------ game
  void newGame(int level) {
    level_ = std::max(0, std::min(4, level));
    settings().setInt("level", level_);
    busyMessage("Making a new " + std::string(LEVEL_NAMES[level_]) + " puzzle...");
    Sudoku s;
    PuzzleGenerator gen(s);
    gen.generatePuzzle(LEVEL_IDS[level_]);
    s.Clean();
    Sudoku full;
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x) {
        int v = s.GetValue(x, y);   // -1 or 0-8
        value_[y][x] = v >= 0 ? (uint8_t)(v + 1) : 0;
        kind_[y][x] = v >= 0 ? CLUE : EMPTY_USER;
        error_[y][x] = false;
        if (v >= 0) full.SetValue(x, y, v);
      }
    full.Solve();
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x) {
        int v = full.GetValue(x, y);
        solution_[y][x] = v >= 0 ? (uint8_t)(v + 1) : 0;
      }
    started_ = true;
    solved_ = false;
    startTicks_ = SDL_GetTicks();
    elapsed_ = 0;
    undo_.clear();
    status_.clear();
    redraw();
  }

  bool haveSolution() const {
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x)
        if (!solution_[y][x]) return false;
    return true;
  }

  void set(int x, int y, int v, bool record = true) {
    if (!started_ || solved_) return;
    if (kind_[y][x] != EMPTY_USER) {
      status_ = "This cell is part of the puzzle and cannot be changed";
      redraw();
      return;
    }
    if (value_[y][x] == v) return;
    if (record) undo_.push_back({x, y, value_[y][x]});
    value_[y][x] = (uint8_t)v;
    error_[y][x] = false;
    status_ = v ? "" : "Cell cleared";
    checkDone();
    redraw();
  }

  // Click / wheel: up through 1-9 and empty, or down
  void step(int x, int y, int dir) {
    if (kind_[y][x] != EMPTY_USER) { set(x, y, value_[y][x]); return; }
    int v = value_[y][x];
    v = dir > 0 ? (v == 9 ? 0 : v + 1) : (v == 0 ? 9 : v - 1);
    set(x, y, v);
  }

  void checkDone() {
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x)
        if (!value_[y][x] || (haveSolution() && value_[y][x] != solution_[y][x])) return;
    if (!haveSolution()) return;
    solved_ = true;
    elapsed_ = (SDL_GetTicks() - startTicks_) / 1000;
    status_ = "Puzzle solved successfully!";
    char msg[140];
    int t = (int)elapsed_;
    snprintf(msg, sizeof msg, "Congratulations! You solved the %s puzzle in %02d:%02d:%02d.",
             LEVEL_NAMES[level_], t / 3600, t / 60 % 60, t % 60);
    message("Solved!", msg);
  }

  void hint() {
    if (!started_) { status_ = "Start a new game first!"; return; }
    if (solved_ || !haveSolution()) return;
    std::vector<std::pair<int, int>> cand;
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x)
        if (kind_[y][x] == EMPTY_USER && value_[y][x] != solution_[y][x]) cand.push_back({x, y});
    if (cand.empty()) { status_ = "Your solution is already correct!"; return; }
    auto c = cand[rand() % cand.size()];
    bool wasEmpty = value_[c.second][c.first] == 0;
    undo_.push_back({c.first, c.second, value_[c.second][c.first] | 0x100});
    value_[c.second][c.first] = solution_[c.second][c.first];
    kind_[c.second][c.first] = HINT;
    error_[c.second][c.first] = false;
    selX_ = c.first;
    selY_ = c.second;
    status_ = wasEmpty ? "Hint provided for a random empty cell" : "Corrected an incorrect entry";
    checkDone();
  }

  void check() {
    if (!started_) { status_ = "Start a new game first!"; return; }
    if (!haveSolution()) { status_ = "Could not validate puzzle solution"; return; }
    int errors = 0;
    bool full = true;
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x) {
        error_[y][x] = false;
        if (!value_[y][x]) { full = false; continue; }
        if (kind_[y][x] == EMPTY_USER && value_[y][x] != solution_[y][x]) {
          error_[y][x] = true;
          ++errors;
        }
      }
    if (errors) {
      char b[100];
      snprintf(b, sizeof b, "Found %d incorrect %s. Check the highlighted cells in red.", errors,
               errors == 1 ? "entry" : "entries");
      status_ = b;
    } else if (!full) {
      status_ = "So far so good, but the puzzle is not complete yet";
    } else {
      checkDone();
    }
  }

  void undo() {
    if (undo_.empty() || solved_) return;
    Undo u = undo_.back();
    undo_.pop_back();
    if (u.old & 0x100) kind_[u.y][u.x] = EMPTY_USER;   // a hint
    value_[u.y][u.x] = (uint8_t)(u.old & 0xFF);
    error_[u.y][u.x] = false;
    selX_ = u.x;
    selY_ = u.y;
    status_.clear();
  }

  // ------------------------------------------------ files
  std::string saveFile() const {
#ifdef __DJGPP__
    return configDir() + "SUDOKU.SAV";
#else
    return configDir() + "sudoku.sav";
#endif
  }

  void saveGame() {
    if (!started_) return;
    FILE *f = fopen(saveFile().c_str(), "w");
    if (!f) { message("Save Game", "Couldn't write " + saveFile()); return; }
    fprintf(f, "SUDOKU1 %d %d %d\n", level_, seconds(), solved_ ? 1 : 0);
    for (int y = 0; y < 9; ++y) {
      for (int x = 0; x < 9; ++x) fprintf(f, "%d%d%d ", value_[y][x], kind_[y][x], solution_[y][x]);
      fprintf(f, "\n");
    }
    fclose(f);
    status_ = "Game saved";
  }

  void loadGame() {
    FILE *f = fopen(saveFile().c_str(), "r");
    if (!f) { message("Load Game", "There is no saved game yet (Game > Save Game)."); return; }
    int lv, secs, solved;
    bool ok = fscanf(f, "SUDOKU1 %d %d %d", &lv, &secs, &solved) == 3;
    uint8_t v[9][9], k[9][9], s[9][9];
    for (int y = 0; ok && y < 9; ++y)
      for (int x = 0; ok && x < 9; ++x) {
        char cell[8];
        ok = fscanf(f, "%7s", cell) == 1 && strlen(cell) == 3;
        if (ok) { v[y][x] = (uint8_t)(cell[0] - '0'); k[y][x] = (uint8_t)(cell[1] - '0'); s[y][x] = (uint8_t)(cell[2] - '0'); }
      }
    fclose(f);
    if (!ok) { message("Load Game", "The saved game couldn't be read."); return; }
    memcpy(value_, v, sizeof v);
    memcpy(kind_, k, sizeof k);
    memcpy(solution_, s, sizeof s);
    memset(error_, 0, sizeof error_);
    level_ = std::max(0, std::min(4, lv));
    started_ = true;
    solved_ = solved != 0;
    elapsed_ = (uint32_t)secs;
    startTicks_ = SDL_GetTicks() - (uint32_t)secs * 1000;
    undo_.clear();
    status_ = "Game loaded";
  }

  void exportXml() {
    if (!started_) return;
    Sudoku s;
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x)
        if (kind_[y][x] == CLUE) s.SetValue(x, y, value_[y][x] - 1);
#ifdef __DJGPP__
    std::string file = configDir() + "SUDOKU.XML";
#else
    const char *home = getenv("HOME");
    std::string file = std::string(home ? home : ".") + "/sudoku_puzzle.xml";
#endif
    s.ExportToExcelXML(file);
    message("Export to Excel XML", "The puzzle was written to\n" + file +
                                       "\n\n(an XML Spreadsheet 2003 file: Excel and LibreOffice open it)");
  }

  void copyBoard() {
    std::string t;
    for (int y = 0; y < 9; ++y) {
      for (int x = 0; x < 9; ++x) {
        t += value_[y][x] ? (char)('0' + value_[y][x]) : ' ';
        if (x < 8) t += '\t';
      }
      t += '\n';
    }
    SDL_SetClipboardText(t.c_str());
    status_ = "Board copied to the clipboard";
  }

  // ------------------------------------------------ AppBase
  void start(int argc, char **argv) override {
    (void)argc; (void)argv;
    newGame(level_);
  }

  void loadOptions(const Settings &s) override { level_ = std::max(0, std::min(4, s.getInt("level", 1))); }
  void saveOptions(Settings &s) override { s.setInt("level", level_); }
  uint32_t background() override { return rgb(232, 236, 244); }

  int shown_ = -1;
  void idle() override {
    if (seconds() != shown_) { shown_ = seconds(); redraw(); }
  }

  void buildMenus(std::vector<ui::Menu> &menus) override {
    auto item = [](const std::string &l, const std::string &sc, std::function<void()> a) {
      ui::MenuItem m;
      m.label = l; m.shortcut = sc; m.action = std::move(a);
      return m;
    };
    ui::Menu file;
    file.title = "Game";
    const char *keys[5] = {"F1", "F2", "F3", "F4", "Shift+F1"};
    for (int l = 0; l < 5; ++l) {
      ui::MenuItem it = item(std::string("New ") + LEVEL_NAMES[l] + " Game", keys[l], [this, l] { newGame(l); });
      it.radio = true;
      it.checked = [this, l] { return level_ == l; };
      file.items.push_back(it);
    }
    file.items.push_back(ui::MenuItem::sep());
    file.items.push_back(item("Save Game", "Ctrl+S", [this] { saveGame(); }));
    file.items.push_back(item("Load Game", "Ctrl+L", [this] { loadGame(); }));
    file.items.push_back(item("Export to Excel XML", "", [this] { exportXml(); }));
    file.items.push_back(ui::MenuItem::sep());
    file.items.push_back(item("Quit", "Ctrl+Q", [this] { quit(); }));
    menus.push_back(file);

    ui::Menu edit;
    edit.title = "Edit";
    ui::MenuItem u = item("Undo", "Ctrl+Z", [this] { undo(); });
    u.enabled = [this] { return !undo_.empty() && !solved_; };
    edit.items.push_back(u);
    edit.items.push_back(item("Copy Board", "Ctrl+C", [this] { copyBoard(); }));
    edit.items.push_back(ui::MenuItem::sep());
    edit.items.push_back(item("Get Hint", "Ctrl+H", [this] { hint(); }));
    edit.items.push_back(item("Check Solution", "Ctrl+K", [this] { check(); }));
    menus.push_back(edit);
  }

  void layout(int w, int top, int bottom) override {
    int m = std::max(8, w / 80);
    int h = bottom - top;
    // the board on the left, the number pad and buttons beside it (or below)
    int side = std::max(150, w / 5);
    cs_ = std::min((h - 2 * m) / 9, (w - 3 * m - side) / 9);
    bool below = cs_ < 34;
    if (below) cs_ = std::min((h - 3 * m - 110) / 9, (w - 2 * m) / 9);
    cs_ = std::max(20, cs_);
    int bs = cs_ * 9 + 4;
    int x0 = below ? (w - bs) / 2 : (w - bs - m - side) / 2;
    board_ = Rect(x0, top + m, bs, bs);
    int px = below ? x0 : board_.x + bs + m, py = below ? board_.y + bs + m : board_.y;
    int pw = below ? bs : side;
    int gap = 6;
    int bw = below ? (pw - 9 * gap) / 10 : (pw - 2 * gap) / 3;
    int bh = below ? std::min(bw, 40) : std::min(bw, 54);
    for (int i = 0; i < 9; ++i) {
      if (below) pad_[i] = Rect(px + i * (bw + gap), py, bw, bh);
      else pad_[i] = Rect(px + (i % 3) * (bw + gap), py + (i / 3) * (bh + gap), bw, bh);
    }
    if (below) pad_[9] = Rect(px + 9 * (bw + gap), py, bw, bh);
    else pad_[9] = Rect(px, py + 3 * (bh + gap), pw, bh * 2 / 3);
    int by = below ? py + bh + gap : pad_[9].y + pad_[9].h + 3 * gap;
    int btnH = gfx::lineHeight(gfx::fontBold()) + 14;
    if (below) {
      int third = (pw - 2 * gap) / 3;
      hintBtn_ = Rect(px, by, third, btnH);
      checkBtn_ = Rect(px + third + gap, by, third, btnH);
      newBtn_ = Rect(px + 2 * (third + gap), by, third, btnH);
    } else {
      hintBtn_ = Rect(px, by, pw, btnH);
      checkBtn_ = Rect(px, by + btnH + gap, pw, btnH);
      newBtn_ = Rect(px, by + 2 * (btnH + gap), pw, btnH);
    }
  }

  static void button(Surface &s, Rect r, const std::string &label, const FontData &f, bool on) {
    gfx::fillRound(s, r, 5, on ? rgb(48, 96, 190) : rgb(250, 250, 252));
    gfx::frameRound(s, r, 5, on ? rgb(30, 60, 140) : rgb(150, 160, 180), 1);
    gfx::textCentered(s, f, r, label, on ? rgb(255, 255, 255) : rgb(30, 40, 70));
  }

  void draw(Surface &s) override {
    const FontData &df = cs_ >= 46 ? gfx::fontHuge() : (cs_ >= 28 ? gfx::fontBig() : gfx::fontBold());
    int sel = started_ ? value_[selY_][selX_] : 0;
    gfx::fill(s, board_, rgb(30, 40, 70));
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x) {
        Rect r = cellRect(x, y);
        uint32_t bg = rgb(255, 255, 255);
        bool related = x == selX_ || y == selY_ || (x / 3 == selX_ / 3 && y / 3 == selY_ / 3);
        if (kind_[y][x] == CLUE) bg = rgb(236, 238, 242);
        if (related) bg = kind_[y][x] == CLUE ? rgb(220, 228, 242) : rgb(232, 240, 255);
        if (sel && value_[y][x] == sel) bg = rgb(200, 218, 250);
        if (error_[y][x]) bg = rgb(255, 190, 190);
        if (x == selX_ && y == selY_) bg = rgb(255, 236, 140);
        gfx::fill(s, r, bg);
        if (value_[y][x]) {
          uint32_t ink = kind_[y][x] == CLUE ? rgb(20, 20, 30)
                         : kind_[y][x] == HINT ? rgb(0, 130, 60)
                         : error_[y][x] ? rgb(200, 0, 0) : rgb(30, 80, 200);
          gfx::textCentered(s, df, Rect(r.x, r.y + 1, r.w, r.h), std::string(1, (char)('0' + value_[y][x])), ink);
        }
      }
    // pad and buttons
    const FontData &pf = pad_[0].h >= 40 ? gfx::fontBig() : gfx::fontBold();
    for (int i = 0; i < 9; ++i) {
      // how many of each number are placed: a full set greys the key
      int count = 0;
      for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 9; ++x) count += value_[y][x] == i + 1;
      button(s, pad_[i], std::string(1, (char)('1' + i)), pf, sel == i + 1);
      if (count >= 9) gfx::fillRound(s, pad_[i], 5, rgba(255, 255, 255, 150));
    }
    button(s, pad_[9], "Clear", gfx::fontBold(), false);
    button(s, hintBtn_, "Hint", gfx::fontBold(), false);
    button(s, checkBtn_, "Check", gfx::fontBold(), false);
    button(s, newBtn_, "New Game", gfx::fontBold(), false);
  }

  Rect cellRect(int x, int y) const {
    // thin lines between cells, thick between boxes
    int px = board_.x + 2 + x * cs_ + (x % 3 == 0 ? 1 : 0);
    int py = board_.y + 2 + y * cs_ + (y % 3 == 0 ? 1 : 0);
    int w = cs_ - 1 - (x % 3 == 0 ? 1 : 0) - (x % 3 == 2 ? 1 : 0);
    int h = cs_ - 1 - (y % 3 == 0 ? 1 : 0) - (y % 3 == 2 ? 1 : 0);
    return Rect(px, py, w, h);
  }

  bool cellAt(int px, int py, int &x, int &y) const {
    if (!board_.contains(px, py)) return false;
    x = std::min(8, (px - board_.x - 2) / cs_);
    y = std::min(8, (py - board_.y - 2) / cs_);
    return x >= 0 && y >= 0;
  }

  void mouseDown(int px, int py, int button, int clicks) override {
    (void)clicks;
    int x, y;
    if (cellAt(px, py, x, y)) {
      selX_ = x;
      selY_ = y;
      if (button == SDL_BUTTON_LEFT) step(x, y, 1);
      else if (button == SDL_BUTTON_RIGHT) step(x, y, -1);
      else if (button == SDL_BUTTON_MIDDLE) set(x, y, 0);
      redraw();
      return;
    }
    if (button != SDL_BUTTON_LEFT) return;
    for (int i = 0; i < 10; ++i)
      if (pad_[i].contains(px, py)) { set(selX_, selY_, i < 9 ? i + 1 : 0); return; }
    if (hintBtn_.contains(px, py)) hint();
    else if (checkBtn_.contains(px, py)) check();
    else if (newBtn_.contains(px, py)) newGame(level_);
    redraw();
  }

  void wheel(int px, int py, int dy) override {
    int x, y;
    if (cellAt(px, py, x, y)) {
      selX_ = x;
      selY_ = y;
      step(x, y, dy);
      redraw();
    }
  }

  bool key(SDL_Keycode k, SDL_Keymod mod) override {
    bool ctrl = (mod & SDL_KMOD_CTRL) != 0, shift = (mod & SDL_KMOD_SHIFT) != 0;
    if (ctrl) {
      switch (k) {
        case SDLK_H: hint(); return true;
        case SDLK_K: check(); return true;
        case SDLK_Z: undo(); return true;
        case SDLK_C: copyBoard(); return true;
        case SDLK_S: saveGame(); return true;
        case SDLK_L: loadGame(); return true;
        case SDLK_N: newGame(level_); return true;
        default: return false;
      }
    }
    if (k >= SDLK_1 && k <= SDLK_9) { set(selX_, selY_, (int)(k - SDLK_1) + 1); return true; }
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) { set(selX_, selY_, (int)(k - SDLK_KP_1) + 1); return true; }
    switch (k) {
      case SDLK_0: case SDLK_KP_0: case SDLK_SPACE: case SDLK_DELETE: case SDLK_BACKSPACE:
        set(selX_, selY_, 0);
        return true;
      case SDLK_LEFT: selX_ = (selX_ + 8) % 9; return true;
      case SDLK_RIGHT: selX_ = (selX_ + 1) % 9; return true;
      case SDLK_UP: selY_ = (selY_ + 8) % 9; return true;
      case SDLK_DOWN: selY_ = (selY_ + 1) % 9; return true;
      case SDLK_TAB: {
        int i = selY_ * 9 + selX_ + (shift ? 80 : 1);
        selX_ = i % 81 % 9;
        selY_ = i % 81 / 9;
      } return true;
      case SDLK_HOME: selX_ = 0; return true;
      case SDLK_END: selX_ = 8; return true;
      case SDLK_PAGEUP: selY_ = 0; return true;
      case SDLK_PAGEDOWN: selY_ = 8; return true;
      case SDLK_F1: newGame(shift ? 4 : 0); return true;
      case SDLK_F2: newGame(1); return true;
      case SDLK_F3: newGame(2); return true;
      case SDLK_F4: newGame(3); return true;
      case SDLK_F5: newGame(4); return true;
      default: return false;
    }
  }

  std::string statusLeft() override {
    int t = seconds();
    char b[64];
    snprintf(b, sizeof b, "Time: %02d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    std::string s = b;
    if (!status_.empty()) s += "     " + status_;
    return s;
  }
  std::string statusRight() override { return std::string("Difficulty: ") + LEVEL_NAMES[level_]; }

  void dumpState(FILE *f) override {
    fprintf(f, "level %d solved %d\n", level_, solved_ ? 1 : 0);
    for (int y = 0; y < 9; ++y) {
      for (int x = 0; x < 9; ++x)
        fputc(value_[y][x] ? (kind_[y][x] == CLUE ? '0' + value_[y][x] : 'a' + value_[y][x] - 1) : '.', f);
      fputc(' ', f);
      for (int x = 0; x < 9; ++x) fputc('0' + solution_[y][x], f);
      fputc('\n', f);
    }
  }

  std::string howToPlay() override {
    return "Fill the 9x9 grid so that every row, every column and every 3x3 box (outlined by the "
           "thicker lines) holds each of the numbers 1 to 9 once.\n\n"
           "The dark numbers are the clues and can't be changed.\n\n"
           "Mouse: left-click a cell to count it up (1-9, then empty), right-click to count it down, "
           "middle-click to clear it; the wheel counts up and down too. Or click a cell and then a "
           "number on the pad.\n\n"
           "Hint (Ctrl+H) puts the right number in a random empty or wrong cell (in green). Check "
           "(Ctrl+K) shows wrong numbers in red. The puzzle is done when the last right number "
           "goes in.\n\n"
           "Easy has 50 clues, Medium 36, Hard 32, Expert 28 and Extreme 24, needing harder "
           "solving techniques.";
  }

  std::string keysHelp() override {
    return "Arrow keys: move.   Tab / Shift+Tab: next / previous cell.   Home / End: start / end "
           "of the row.   Page Up / Page Down: top / bottom of the column.\n"
           "1-9: put that number in.   0, Space, Delete, Backspace: clear.\n\n"
           "F1 / F2 / F3 / F4: new Easy / Medium / Hard / Expert puzzle.   Shift+F1 or F5: Extreme.\n"
           "Ctrl+H: hint.   Ctrl+K: check.   Ctrl+Z: undo.   Ctrl+C: copy the board.\n"
           "Ctrl+S / Ctrl+L: save / load the game.";
  }

  std::string aboutText() override {
    return "Sudoku\n\nBy Jason Brian Hall, https://github.com/jasonbrianhall/sudoku_solver";
  }
};

int main(int argc, char **argv) {
  SudokuGame game;
  return game.run(argc, argv);
}
