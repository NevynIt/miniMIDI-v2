#pragma once
#include "../r135/keys.hpp"
#include "../r66/files.hpp"
#include "song.hpp"
#include <array>
namespace live {
enum Page {
  MIDI,
  Audio,
  Mixer,
  Scenes,
  Steps,
  Play,
  Device,
  Files,
  FX,
  Macros,
  Edit,
  Detail,
  Home,
  Name,
  Library,
};
constexpr const char *pages[] = {
    "MIDI", "Audio",  "Mixer", "Scenes",   "Steps", "Play", "Voice",   "Files",
    "FX",   "Macros", "Edit",  "32 steps", "Pages", "Name", "Library",
};
constexpr const char *modes[] = {"Clip Stop", "Solo", "Mute", "Rec Arm",
                                 "Select"};
constexpr const char *knobs[] = {"Volume", "Pan", "Send X", "Device", "Send Y"};
constexpr int notes[] = {82, 83, 84, 85, 86};
inline int noteAt(int i) {
  return i < 40    ? (4 - i / 8) * 8 + i % 8
         : i < 48  ? 64 + i - 40
         : i < 53  ? 82 + i - 48
         : i == 53 ? 91
                   : 93;
}
inline int coord(int n) { return (4 - n / 8) * 8 + n % 8; }
// USB-MIDI cable 1 is the mk2 panel. A lamp command is a Note On (CIN 9).
inline std::array<byte, 4> panelPacket(int i, int value) {
  return {0x19, byte(value >> 8), byte(noteAt(i)), byte(value)};
}
struct Rig {
  Strip strip[N];
  Matrix midi, audio;
  byte kit;
};
// The original renderer owns these objects. Portable surfaces bind references
// to one performance and one file/macro bank instead.
template <int Slots> struct Storage {
  static_assert(Slots >= 1 && Slots <= 8);
  static constexpr int saveSlots = Slots;
  Snapshot files[Slots]{};
  Rig macros[8]{};
  byte occupied = 0;
  int saveVersion = 0, saveIndex = 0;
};
template <class Binding> struct Controls : Binding {
  using Binding::files;
  using Binding::m;
  using Binding::macros;
  using Binding::occupied;
  using Binding::saveIndex;
  using Binding::saveSlots;
  using Binding::saveVersion;
  enum Brightness : byte { Uniform, Octave, Velocity };
  int page = MIDI, previous = MIDI, editPage = Scenes, mode = 0, bank = 0,
      t = 2, row = 0, beat = 0, pattern = 0;
  int routeType = 0, drumMode = 0;
  Brightness brightness = Uniform;
  int stepPad = -1, shownPad = -1, layerPad = -1;
  // Keep the hold order so releasing a key restores the previous edit pitch.
  Step heldKeys[128]{};
  int heldCount = 0;
  byte pitches[N]{};
  uint32_t stepStart = 0, keyStart = 0;
  bool usedKey = false, placed = false;
  bool shift = false, used = false;
  bool pressed[128]{};
  // Keep the original part and route with each physical note until release.
  byte keyOwner[128]{};
  int audition[40]{};
  int action = -1, confirm = -1, copyKind = -1;
  Clip copied[N + maxHits - 1]{};
  int copiedTrack = 0;
  bool fullStep = false;
  char name[13]{}, msg[95]{};
  // Optional R9 line-out. The only other two controls in this row are
  // intentionally a whole hand apart. A page change cancels activation.
  bool lineAvailable = false, lineOn = false, armingLine = false;
  uint32_t lineStart = 0;
  bool linePending() const {
    return armingLine && m.frames - lineStart < 3 * 48000;
  }
  int slot = 0;
  void init() {
    m.init();
    memcpy(pitches, roots, N);
    say("Keys play Reed. Press Play for the band.");
  }
  void say(const char *s) { snprintf(msg, sizeof msg, "%s", s); }
  bool stepsPage() const { return page == Steps || page == Detail; }
  int keyTarget() const {
    if (page == Library)
      return 2;
    if (page == Play)
      return 0;
    return stepsPage() || page == Device || page == FX ? t : -1;
  }
  // Same family palette on the Play pads and on both pattern views.
  int drumColour(int n) const {
    constexpr byte family[] = {5, 41, 13, 49, 21, 56, 9, 33};
    return family[m.roles.role(m.song.kit, n)];
  }
  static constexpr int noteColour(int n) {
    // C through B in semitones. White stays free for the playhead.
    constexpr byte hue[] = {5, 9, 13, 17, 21, 33, 37, 41, 45, 49, 53, 57};
    return hue[n % 12];
  }
  // Display only. The first eight bytes describe simultaneous destinations.
  // 255 looks up the note in the following repeating pitch or kit table.
  void keyLights(byte *out, int cable = 0) const {
    const int row = cable == 2 ? 1 : cable == 3 ? 3 : 0;
    const int target = row == 0 ? keyTarget() : -1;
    const bool pitch = target > 0 && stepsPage();
    for (int i = 0; i < N; ++i) {
      const bool routed =
          target >= 0 ? target == i : m.song.midi.connected(row, i);
      out[i] = !routed ? 0 : (i == 0 || pitch) ? 255 : colours[i];
    }
    out[N] = pitch ? 12 : 64;
    for (int n = 0; n < 64; ++n)
      out[N + 1 + n] = pitch ? noteColour(n) : drumColour(n);
  }
  void setBrightness(int value) {
    if (value < Uniform || value > Velocity)
      return;
    brightness = Brightness(value);
    say(brightness == Octave     ? "Higher octaves are brighter"
        : brightness == Velocity ? "Stronger hits are brighter"
                                 : "Uniform step brightness");
  }
  int stepLevel(Step note, int tr) const {
    // The seven steady channels give 10, 25, 50, 65, 75, 90, 100 percent.
    // Leave wider gaps for octave comparisons within the keyboard range.
    if (brightness == Octave && tr) {
      constexpr byte levels[] = {0x90, 0x91, 0x92, 0x94, 0x96};
      return levels[limit(note.key / 12 - 3, 4)];
    }
    if (brightness == Velocity)
      return 0x90 + limit((note.vel - 1) / 18, 6);
    return 0x96;
  }
  // Exact matches take priority, even on steps shared with unrelated hits.
  // Never use a family match for editing. Each variation is a separate sound.
  int match(int n, bool drum) const {
    int rank = 0;
    for (int j = 0; j < heldCount; ++j) {
      int key = heldKeys[j].key;
      if (drum ? drumIndex(n) == drumIndex(key) : n == key)
        return 2;
      if (drum ? m.roles.role(m.song.kit, n) == m.roles.role(m.song.kit, key)
               : n % 12 == key % 12)
        rank = 1;
    }
    return rank;
  }
  static constexpr uint32_t colourPeriod = 48000 * 2 / 5;
  bool longPress(uint32_t start) const { return m.frames - start > 48000 / 2; }
  void clearStep() {
    stepPad = shownPad = -1;
    heldCount = 0;
    fullStep = false;
    if (stepsPage() && action < 0)
      say("");
  }
  void setPage(int next) {
    if (next < 0 || next > (this->hasLibrary() ? Library : Name))
      return;
    if constexpr (Binding::libraryControls) {
      if (page == Library && next != Library)
        m.library.gesture(r135::Key::Close);
      if (page != Library && next == Library)
        m.library.gesture(r135::Key::Open);
    }
    armingLine = false;
    clearStep();
    layerPad = confirm = action = -1;
    int last = page == Home ? previous : page;
    if (next == Home)
      previous = page;
    if (next == Edit)
      editPage = last == Detail || last == Steps ? last : Scenes;
    if (next == Device && last != Device)
      bank = 3;
    if (next == MIDI)
      routeType = 0;
    if (next == Audio || next == Mixer)
      routeType = 1;
    page = next;
    say("");
  }
  void clearGestures() {
    armingLine = false;
    memset(pressed, 0, sizeof pressed);
    memset(keyOwner, 0, sizeof keyOwner);
    memset(audition, 0, sizeof audition);
    shift = used = false;
    layerPad = confirm = action = -1;
    clearStep();
  }
  void lost() {
    clearGestures();
    m.quiet();
    m.recording = false;
  }
  void stop() {
    clearStep();
    m.seq.stop();
    m.recording = false;
    m.quiet();
    say("Stopped");
  }
  void focus(int track) {
    clearStep();
    t = track;
    pattern = m.song.slot[t];
  }
  // The pending request belongs to this part alone. A second press before
  // the bar cancels that request. Once stopped the same button relaunches.
  bool hasNotes(int tr, int slot) const {
    if (unsigned(slot) >= Rows)
      return false;
    for (int d = 0; d < (tr ? 1 : maxHits); d++)
      for (auto step : m.song.part(tr, slot, d).steps)
        if (step.vel)
          return true;
    return false;
  }
  int clipLamp(int tr) const {
    auto h = m.seq.head(tr);
    if (h.pending != m.noChange)
      return 2;
    return m.seq.transport().playing && h.enabled && hasNotes(tr, h.slot) ? 1
                                                                          : 0;
  }
  void toggleClip(int tr) {
    clearStep();
    auto h = m.seq.head(tr);
    if (h.pending != m.noChange && m.cancelLaunch(tr)) {
      if (t == tr)
        pattern = h.slot;
      snprintf(msg, sizeof msg, "%s · change cancelled", names[tr]);
      return;
    }
    const bool playing = m.seq.transport().playing;
    if (playing && h.enabled && hasNotes(tr, h.slot)) {
      m.launch(tr, -1);
      snprintf(msg, sizeof msg,
               "%s · press the same button again to restart once dark",
               names[tr]);
      return;
    }
    int slot = h.slot;
    if (!hasNotes(tr, slot)) {
      slot = 0;
      while (slot < Rows && !hasNotes(tr, slot))
        ++slot;
      if (slot == Rows) {
        say("Empty track · add a step first");
        return;
      }
    }
    if (m.panic)
      return;
    launch(tr, slot);
    if (!playing)
      m.seq.play();
    snprintf(msg, sizeof msg, "%s %c · %s", names[tr], 'A' + slot,
             playing ? "restart on downbeat" : "started");
  }
  void track(int i) {
    auto &s = m.song.strip[i];
    switch (mode) {
    case 0:
      toggleClip(i);
      return;
    case 1:
      s.solo ^= 1;
      break;
    case 2:
      s.mute ^= 1;
      break;
    case 3:
      m.armed ^= 1 << i;
      if (!m.armed)
        m.recording = false;
      break;
    case 4:
      focus(i);
      break;
    }
    snprintf(msg, sizeof msg, "%s · %s", modes[mode], names[i]);
  }
  void turn(int i, int delta) {
    if (i < 0 || i > 7 || !delta)
      return;
    if (shift)
      used = true;
    if constexpr (Binding::libraryControls) {
      if (page == Library && i < 7) {
        if (i < 3)
          m.library.gesture(i == 0   ? r135::Key::Move
                            : i == 1 ? r135::Key::Page
                                     : r135::Key::Bank,
                            delta);
        return;
      }
    }
    int speed = shift ? 1 : 3;
    auto &s = m.song.strip[bank == 3 ? t : i];
    byte *dest = &m.song.master;
    const char *title = "Main";
    if (i < 7) {
      title = knobs[bank];
      if (bank == 3) {
        byte *params[] = {&s.tone, &s.attack, &s.release, &s.volume,
                          &s.pan,  &s.x,      &s.y};
        const char *names2[] = {"Tone", "Attack", "Release", "Level",
                                "Pan",  "Send X", "Send Y"};
        dest = params[i];
        title = names2[i];
      } else
        dest = bank == 0   ? &s.volume
               : bank == 1 ? &s.pan
               : bank == 2 ? &s.x
                           : &s.y;
    }
    *dest = limit(*dest + delta * speed);
    snprintf(msg, sizeof msg, "%s · %s %d",
             i == 7 ? "Mix" : names[bank == 3 ? t : i], title, *dest);
  }
  bool launch(int tr, int p) {
    if (m.panic || !hasNotes(tr, p))
      return false;
    m.launch(tr, p);
    if (tr == t)
      pattern = p;
    return true;
  }
  void scene(int r) {
    bool any = false;
    for (int i = 0; i < 8; i++)
      any |= launch(i, r);
    row = r;
    // Keep an entire row on the same downbeat when transport was stopped.
    if (any && !m.seq.transport().playing)
      m.seq.play();
    say(any ? "Scene selected · blank parts keep playing" : "Empty scene");
  }
  bool isStep(int i) const {
    return (page == Steps && unsigned(i) < 32) ||
           (page == Detail && i >= 8 && i < 40);
  }
  struct Target {
    int track, slot, index;
  };
  Target heldTarget{}, shownTarget{};
  // Only the overview scrolls. A paused or stopped view retains its manual
  // bank. Read the applied head on both input and paint, even between redraws.
  int visibleBeat() const {
    if (page != Steps || !m.seq.transport().playing)
      return beat;
    auto h = m.seq.head(t);
    for (int i = 0; !h.enabled && i < N; ++i)
      h = m.seq.head(i);
    return h.enabled ? int(h.position / m.stepTicks % Length) / 4 : beat;
  }
  Target stepTarget(int i) const {
    int tr = page == Detail ? t : i % 8;
    return {tr, tr == t ? pattern : m.song.slot[tr],
            page == Detail ? i - 8 : visibleBeat() * 4 + i / 8};
  }
  Target editTarget(int i) const {
    return i == stepPad ? heldTarget : stepTarget(i);
  }
  bool visible(int i, Target captured) const {
    auto cell = stepTarget(i);
    return cell.track == captured.track && cell.slot == captured.slot &&
           cell.index == captured.index;
  }
  Hits hitsAt(int i) const {
    auto [tr, p, k] = editTarget(i);
    return m.song.hits(tr, p, k);
  }
  int shownHit(int i, const Hits &hits) const {
    if (hits.count < 2)
      return 0;
    if (stepPad == i && visible(i, heldTarget))
      for (int j = 0; j < hits.count; ++j)
        if (pressed[82 + j])
          return j;
    return (m.frames / colourPeriod) % hits.count;
  }
  // The optional caption and the lamp must refer to the same hit even when
  // a held key singles out one member of a multi-hit drum step.
  Step stepAt(int i, int &level) const {
    auto [tr, p, k] = stepTarget(i);
    auto hits = m.song.hits(tr, p, k);
    if (!hits.count)
      return {};
    bool filter = tr == t && heldCount;
    if (filter) {
      Hits visible;
      int best = 0;
      for (int j = 0; j < hits.count; ++j) {
        auto a = hits.notes[j];
        int rank = match(a.key, !tr);
        if (rank > best) {
          best = rank;
          visible.count = 0;
        }
        if (rank == best)
          visible.notes[visible.count++] = a;
      }
      hits = visible;
      level = best == 2 ? 0x96 : best == 1 ? 0x99 : 0x91;
    }
    int j = shownHit(i, hits);
    auto hit = hits.notes[j];
    if (!filter) {
      level = stepLevel(hit, tr);
      // A velocity reading must always belong to the displayed hit.
      if (!tr && brightness != Velocity && (j & 1) &&
          drumColour(hit.key) == drumColour(hits.notes[j - 1].key))
        level = 0x93;
    }
    return hit;
  }
  Step stepAt(int i) const {
    int level = 0x96;
    return stepAt(i, level);
  }
  void inspect(int i, bool sound) {
    shownPad = i;
    shownTarget = editTarget(i);
    auto [tr, p, k] = shownTarget;
    auto hits = hitsAt(i);
    if (sound)
      for (int j = 0; j < hits.count; j++)
        m.preview(tr, hits.notes[j]);
    if (hits.count > 1)
      snprintf(msg, sizeof msg, "Kit · step %d · %d hits", k + 1, hits.count);
    else if (!hits.count)
      snprintf(msg, sizeof msg, "%s · step %d · empty", names[tr], k + 1);
    else
      snprintf(msg, sizeof msg, "%s · step %d · note %d · velocity %d",
               names[tr], k + 1, hits.notes[0].key, hits.notes[0].vel);
  }
  void writeStep(int i, Step value, bool combine = false) {
    auto [tr, p, k] = editTarget(i);
    fullStep = false;
    if (tr)
      m.song.clip[tr][p].steps[k] = value;
    else {
      auto hits = combine ? hitsAt(i) : Hits{};
      if (value.vel && !hits.put(value, true)) {
        fullStep = true;
        say("Four hits already · repeat a note to remove just that hit");
        return;
      }
      m.song.setHits(p, k, hits);
    }
    m.sync(tr, p, k);
    inspect(i, false);
  }
  void assign(int i, int note, int velocity) {
    writeStep(i, {byte(note), byte(velocity)}, true);
  }
  void key(int src, int status, int n, int v) {
    if (src || (status != 144 && status != 128)) {
      m.input(src, status, n, v);
      return;
    }
    bool down = status == 144 && v;
    int owner = keyOwner[n];
    if (owner) {
      m.focusedKey((owner - 1) % N, n, 0, (owner - 1) / N);
      keyOwner[n] = 0;
      for (int j = 0; j < heldCount; ++j) {
        if (heldKeys[j].key != n)
          continue;
        // Only a short, single strike selects a pitch for future empty pads.
        if (!down && !placed && heldCount == 1 && !longPress(keyStart))
          pitches[t] = n;
        --heldCount;
        for (; j < heldCount; ++j)
          heldKeys[j] = heldKeys[j + 1];
        fullStep = false;
        break;
      }
      if (!down)
        return;
    }
    int tr = keyTarget();
    if (!down || tr < 0) {
      m.input(src, status, n, v);
      return;
    }
    int input = stepsPage() ? 2 : page == FX && !routeType ? row : 0;
    keyOwner[n] = byte(input * N + tr + 1);
    m.focusedKey(tr, n, v, input);
    if (stepsPage() && stepPad >= 0) {
      assign(stepPad, n, v);
      usedKey = true;
      return;
    }
    auto before = m.fullSteps;
    m.capture(tr, n, v);
    if (m.fullSteps != before) {
      say("Four hits already · recording kept them");
      return;
    }
    if (!stepsPage() || action >= 0)
      return;
    shownPad = -1;
    if (!m.recording) {
      heldKeys[heldCount++] = {byte(n), byte(v)};
      keyStart = m.frames;
      placed = heldCount > 1;
    }
    snprintf(msg, sizeof msg, "%s · note %d · velocity %d", names[t], n, v);
  }
  void edit(int tr, int p, int k, int kind) {
    if (action < 0)
      return;
    int token = kind * 4096 + tr * 256 + p * 32 + k;
    if (action == 0) {
      copiedTrack = tr;
      for (int i = 0; i < (kind == 2 ? N : 1); ++i) {
        int src = kind == 2 ? i : tr;
        for (int j = 0; j < (src ? 1 : maxHits); ++j) {
          auto &out = copied[j ? N + j - 1 : i];
          auto &in = m.song.part(src, p, j);
          if (!kind)
            out.steps[0] = in.steps[k];
          else
            out = in;
        }
      }
      copyKind = kind;
      say("Copied · choose Paste in Edit");
    } else {
      if (action == 1 && copyKind != kind) {
        say("Copy the same kind first");
        return;
      }
      if (confirm != token) {
        confirm = token;
        say("Tap the same target again to confirm");
        return;
      }
      for (int i = 0; i < (kind == 2 ? 8 : 1); i++) {
        int dest = kind == 2 ? i : tr;
        for (int q = 0; q < Length; q++) {
          if (!kind && q != k)
            continue;
          for (int d = 0; d < (dest ? 1 : maxHits); d++) {
            Step value{};
            if (action == 1 && (!d || kind == 2 || !copiedTrack))
              value = copied[d ? N + d - 1 : i].steps[kind ? q : 0];
            m.song.part(dest, p, d).steps[q] = value;
          }
          m.sync(dest, p, q);
        }
      }
      say(action == 1 ? "Pasted" : "Cleared");
    }
    action = confirm = -1;
  }
  void side(int r) {
    // Count and audition individual members of a chord without a display.
    if (stepsPage() && !t && stepPad >= 0 && r < maxHits) {
      auto hits = hitsAt(stepPad);
      if (r < hits.count)
        m.preview(0, hits.notes[r]);
      usedKey = true;
      return;
    }
    if (page == Detail && r < 2 && stepPad < 0) {
      setBrightness(brightness == r + 1 ? Uniform : r + 1);
      return;
    }
    row = r;
    if (page == Scenes) {
      if (action < 0)
        scene(r);
      else
        edit(0, r, 0, 2);
    } else if (page == Play && r < 4)
      drumMode = r;
    else if (stepsPage() && r == 4)
      setPage(page == Steps ? Detail : Steps);
    else if (page == Steps) {
      clearStep();
      beat = r + beat / 4 * 4;
    } else if (page == Mixer && r < 3)
      m.monitor = r;
    else if (page == FX && r < 2)
      routeType = r;
  }
  void save() {
    auto &f = files[slot];
    f.song = m.song;
    memcpy(f.name, name, 13);
    f.hash = f.digest();
    saveIndex = slot;
    ++saveVersion;
    setPage(Files);
    snprintf(msg, sizeof msg, "Saved %d · %s", slot + 1, name);
  }
  void file(int i) {
    int r = i / 8, c = i % 8;
    if (page == Files && r <= 2 && c >= saveSlots)
      return;
    if (page == Name) {
      int len = strlen(name);
      char key = apc::files::layout[coord(i)];
      if (key == 27) {
        setPage(Files);
        return;
      }
      if (key == 13) {
        if (!len || strspn(name, " ") == size_t(len)) {
          say("Enter a name first");
          return;
        }
        if (files[slot].name[0] && confirm != i) {
          confirm = i;
          say("OK again to replace that slot");
          return;
        }
        save();
        return;
      }
      confirm = -1;
      say("");
      if (key == 8) {
        if (len)
          name[len - 1] = 0;
      } else if (len < 12)
        name[len] = key;
    } else if (r == 0) {
      slot = c;
      memset(name, 0, sizeof name);
      setPage(Name);
    } else if (r == 1 || r == 2) {
      if (!files[c].valid()) {
        say("Empty or unreadable slot");
        return;
      }
      if (confirm != i) {
        confirm = i;
        snprintf(msg, sizeof msg, "Tap again · %s · %s",
                 r == 1 ? "load set" : "music only", files[c].name);
        return;
      }
      lost();
      m.seq.stop();
      const auto &s = files[c].song;
      if (r == 1)
        m.song = s;
      else {
        memcpy(m.song.clip, s.clip, sizeof s.clip);
        m.song.drums = s.drums;
        memcpy(m.song.slot, s.slot, 8);
        memcpy(m.song.stopped, s.stopped, 8);
        m.song.tempo = s.tempo;
      }
      m.rebuild();
      m.monitor = 0;
      focus(t);
      snprintf(msg, sizeof msg, "Loaded %s", files[c].name);
    } else if (i == 39) {
      setPage(Scenes);
    }
  }
  struct DrumPad {
    int index, velocity, level;
  };
  DrumPad hit(int i) const {
    // On the real pads the old 50/65/75/100% looked nearly identical.
    // Use 10/25/50/100% and retain the same hue for all four strikes.
    constexpr byte levels[] = {0x90, 0x91, 0x92, 0x96};
    int c = i % 8, r = i / 8 - 1, high = layerPad >= 0;
    if (drumMode == 1) // 32 sounds, one fixed velocity
      return {i - 8, 100, 0x94};
    if (drumMode == 2) {
      int n = c % 2 + high * 2;
      return {r * 4 + c / 2, limit((n + 1) * 32), levels[n]};
    }
    // Both layers of 8 × 8 use the full range. The kit lamp marks the layer.
    int n = (1 - r % 2) * 2 + c % 2;
    int v = drumMode == 3 ? (n + 1 + high * 4) * 16 : (n + 1) * 32;
    return {r / 2 * 4 + c / 2, limit(v), levels[n]};
  }
  void fx(int i) {
    auto &a = routeType ? m.song.audio : m.song.midi;
    if (i < 8) {
      focus(i);
      return;
    }
    if (i < 13) {
      row = i - 8;
      return;
    }
    if (i == 13 || i == 14) {
      routeType = i - 13;
      return;
    }
    if (i >= 16 && i < 21)
      a.source[routeType ? t : row] = i - 16;
    else if (i >= 24 && i < 29)
      a.sink[routeType ? row : t] = i - 24;
    else if (i == 32 || i == 33) {
      if (!a.connected(row, t)) {
        say("Connect this cable first");
        return;
      }
      if (a.original(row, t) != (i == 32))
        a.tap(row, t);
    } else if (i == 39) {
      setPage(routeType ? Audio : MIDI);
      return;
    } else
      return;
    if (!routeType)
      m.wire();
    say("Source affects FX taps · destination affects every incoming cable");
  }
  void macro(int i) {
    int k = i % 8;
    if (confirm != i)
      confirm = -1;
    auto &x = macros[k];
    auto &s = m.song;
    if (i < 8) {
      if (!(occupied & (1 << k))) {
        say("Capture a mix below first");
        return;
      }
      memcpy(s.strip, x.strip, sizeof x.strip);
      s.midi = x.midi;
      s.audio = x.audio;
      s.kit = x.kit;
      m.wire();
      say("Recalled routes, mix and timbres");
    } else if (i < 16) {
      if ((occupied & (1 << k)) && confirm != i) {
        confirm = i;
        say("Again to replace snapshot");
        return;
      }
      memcpy(x.strip, s.strip, sizeof s.strip);
      x.midi = s.midi;
      x.audio = s.audio;
      x.kit = s.kit;
      occupied |= 1 << k;
      confirm = -1;
      say("Captured current setup in RAM");
    } else if (i < 24) {
      if (t)
        s.strip[t].program = k;
      else
        s.kit = k;
    } else if (i >= 32) {
      s.tempo = byte(80 + k * 8);
      m.seq.tempo(s.tempo * 1000);
    }
  }
  void pad(int i) {
    int c = i % 8, r = i / 8;
    if (shift && isStep(i)) {
      if (stepPad < 0) {
        inspect(i, true);
        if (heldCount)
          placed = true;
      }
      return;
    }
    if (shift) {
      if (lineAvailable && page == Macros && (i == 31 || i == 24)) {
        if (lineOn && i == 31) {
          lineOn = false;
          armingLine = false;
        } else if (!m.seq.transport().playing && i == 31) {
          armingLine = true;
          lineStart = m.frames;
        } else if (!m.seq.transport().playing && i == 24 && linePending()) {
          lineOn = true;
          armingLine = false;
        }
        return;
      }
      if (page == MIDI || page == Audio || page == Mixer || page == Scenes) {
        focus(c);
        row = r;
        if (page == Scenes)
          pattern = r;
        say(page == Scenes ? "Selected silently · open Steps or 32 steps"
                           : "Cable selected · open FX");
      } else if (page == Detail && i < 8)
        focus(c);
      return;
    }
    switch (page) {
    case Library:
      if constexpr (Binding::libraryControls) {
        using K = r135::Key;
        constexpr K bottom[] = {K::Back, K::Page,    K::Page,   K::Bank,
                                K::Bank, K::Builtin, K::Cancel, K::Enter};
        if (i < 32)
          m.library.gesture(K::Pick, i);
        else
          m.library.gesture(bottom[c], c == 1 || c == 3 ? -1 : 1);
      }
      break;
    case Home:
      if (i == 12 && this->hasLibrary())
        setPage(Library);
      if (i <= Detail)
        setPage(i);
      break;
    case MIDI:
    case Audio:
    case Mixer: {
      row = r;
      focus(c);
      auto &a = page == MIDI ? m.song.midi : m.song.audio;
      if (page != Mixer) {
        a.toggle(r, c);
        if (page == MIDI)
          m.wire();
      }
      snprintf(msg, sizeof msg, "%s · %s · %s", names[c],
               page == MIDI ? inputs[r] : buses[r],
               !a.connected(r, c) ? "off"
               : a.original(r, c) ? "dry"
                                  : "FX");
      break;
    }
    case FX:
      fx(i);
      break;
    case Macros:
      macro(i);
      break;
    case Files:
    case Name:
      file(i);
      break;
    case Edit:
      if (i < 3) {
        setPage(editPage);
        action = i;
        say(i ? "Choose a target twice" : "Choose a target to copy");
      }
      if (i == 39)
        setPage(editPage);
      break;
    case Scenes:
      if (action >= 0) {
        edit(c, r, 0, 1);
        break;
      }
      focus(c);
      pattern = r;
      if (launch(c, r)) {
        if (!m.seq.transport().playing)
          m.seq.play();
        snprintf(msg, sizeof msg, "%s · pattern %c", names[c], 'A' + r);
      } else
        say("Empty slot · open Steps to write a pattern");
      break;
    case Detail:
    case Steps: {
      if (page == Detail && i < 8) {
        focus(c);
        break;
      }
      if (page == Steps && r == 4) {
        clearStep();
        beat = c;
        break;
      }
      if (stepPad >= 0)
        break;
      auto [tr, p, k] = stepTarget(i);
      if (tr != t)
        focus(tr);
      if (action >= 0) {
        edit(tr, p, k, 0);
        break;
      }
      if (heldCount) {
        auto key = heldKeys[heldCount - 1];
        assign(i, key.key, key.vel);
        placed = true;
        break;
      }
      heldTarget = {tr, p, k};
      stepPad = i;
      fullStep = false;
      stepStart = m.frames;
      usedKey = false;
      inspect(i, false);
      break;
    }
    case Play: {
      if (!r) {
        if (m.song.kit == c)
          layerPad = i;
        m.song.kit = c;
        break;
      }
      auto a = hit(i);
      m.input(4, 144, 36 + a.index, a.velocity);
      audition[i] = 36 + a.index;
      snprintf(msg, sizeof msg, "Kit %d · hit %d · velocity %d", m.song.kit + 1,
               a.index + 1, a.velocity);
      break;
    }
    case Device:
      if (!r)
        focus(c);
      else if (r == 1) {
        if (t)
          m.song.strip[t].program = c;
        else
          m.song.kit = c;
      } else {
        auto &s = m.song.strip[t];
        byte v = byte((c + 1) * 16 - 1);
        if (r == 2)
          s.tone = v;
        else if (r == 3)
          s.attack = v;
        else
          s.release = v;
      }
      break;
    }
  }
  void releasePad(int i) {
    if (audition[i]) {
      m.input(4, 128, audition[i], 0);
      audition[i] = 0;
    }
    if (layerPad == i)
      layerPad = -1;
    if (stepPad == i) {
      if (!usedKey && !longPress(stepStart)) {
        writeStep(i, hitsAt(i).count ? Step{} : Step{pitches[t], 96});
      }
      stepPad = -1;
      fullStep = false;
    }
  }
  void event(int cable, int status, int n, int v) {
    if (unsigned(cable) > 3 || unsigned(v) > 127 || unsigned(n) > 127)
      return;
    status &= 240;
    if (status != 144 && status != 128 && status != 176 &&
        (cable == 1 || status != 192))
      return;
    if (cable != 1) {
      if constexpr (Binding::libraryControls) {
        if (!cable && page == Library) {
          auto &b = m.library;
          if (status == 192) {
            b.gesture(r135::Key::Program, int(b.bank * 128 + n));
            return;
          }
          if (status == 176 && (n == 0 || n == 32)) {
            b.bank = n ? ((b.bank & ~127u) | v) : ((b.bank & 127u) | (v << 7));
            return;
          }
        }
      }
      if (status == 176 && n == 123) {
        lost();
        return;
      }
      key(cable == 0 ? 0 : cable == 2 ? 1 : 3, status, n, v);
      return;
    }
    if (status == 176) {
      if (n >= 48 && n < 56)
        turn(n - 48, v < 64 ? v : v - 128);
      return;
    }
    bool on = status == 144 && v;
    if (pressed[n] == on)
      return;
    pressed[n] = on;
    if (n == 98) {
      if (on) {
        shift = true;
        used = false;
      } else {
        shift = false;
        if (!used)
          setPage(page == Home ? previous : Home);
      }
      return;
    }
    if (!on) {
      if (n < 40)
        releasePad(coord(n));
      return;
    }
    if (shift)
      used = true;
    if (!(shift && page == Macros && (n == coord(31) || n == coord(24))))
      armingLine = false;
    if (n < 40) {
      pad(coord(n));
      return;
    }
    if (n >= 82 && n <= 86) {
      if (shift) {
        mode = n - 82;
        say(modes[mode]);
      } else
        side(n - 82);
    } else if (n >= 64 && n < 72) {
      int c = n - 64;
      if constexpr (Binding::libraryControls) {
        if (page == Library && c < 4) {
          using K = r135::Key;
          m.library.gesture(c < 2    ? K::Move
                            : c == 2 ? K::Back
                                     : K::Enter,
                            c == 0 ? -1 : 1);
          return;
        }
      }
      if (!shift)
        track(c);
      else if (c < 4) {
        if (page == Steps || page == Detail) {
          clearStep();
          if (c < 2)
            beat = (beat + (c ? 1 : 7)) % 8;
          else
            pattern = (pattern + (c == 2 ? 4 : 1)) % 5;
        } else if (c < 2)
          row = (row + (c ? 1 : 4)) % 5;
        else
          focus((t + (c == 2 ? 7 : 1)) % 8);
      } else {
        bank = c == 6 && bank == 2 ? 4 : c - 4;
        say(knobs[bank]);
      }
    } else if (n == 81) {
      stop();
      if (shift) {
        m.panic = true;
        say("Panic · Play to resume");
      }
    } else if (n == 91) {
      clearStep();
      m.panic = false;
      if (m.seq.transport().playing) {
        m.seq.pause();
        m.recording = false;
        m.quiet();
      } else
        m.seq.play();
    } else if (n == 93) {
      clearStep();
      if (shift) {
        say("Capture MIDI reserved");
        return;
      }
      m.recording = !m.recording;
      if (m.recording) {
        m.panic = false;
        if (!m.armed)
          m.armed = 1 << (page == Play ? 0 : t);
        m.seq.play();
      }
      say(m.recording ? "Recording · armed instruments · quantized"
                      : "Take closed");
    }
  }
  int lamp(int i) const {
    auto &s = m.song;
    if constexpr (Binding::libraryControls) {
      if (page == Home && i == 12 && this->hasLibrary())
        return 0x962d;
      if (page == Library && i < 44) {
        auto lights = this->libraryLights();
        if (i >= 40)
          return 0x9001;
        if (i >= 32) {
          constexpr int colors[] = {3, 37, 37, 49, 49, 21, 5, 33};
          if (i == 32 && !(lights & (1u << 28)))
            return 0x9000;
          if ((i == 33 || i == 34) && !(lights & (1u << (i - 7))))
            return 0x9000;
          if ((i == 35 || i == 36) && !(lights & (1u << 25)))
            return 0x9000;
          if (i == 39 && (lights & (1u << 24)))
            return 0x9e09;
          return 0x9600 | colors[i - 32];
        }
        if (unsigned(i) >= (lights & 63))
          return 0x9000;
        bool focused = unsigned(i) == ((lights >> 6) & 63);
        bool playing = unsigned(i) == ((lights >> 12) & 63);
        return (focused ? 0x9600 : 0x9100) | (playing ? 21 : focused ? 3 : 41);
      }
    }
    if (i >= 40) {
      int v = 0;
      if (i < 48) {
        int c = i - 40;
        auto &part = s.strip[c];
        v = shift       ? (c < 4 || c == 4 + (bank == 4 ? 2 : bank))
            : mode == 0 ? clipLamp(c)
            : mode == 1 ? part.solo
            : mode == 2 ? part.mute
            : mode == 3 ? !!(m.armed & (1 << c))
                        : c == t;
      } else if (i < 53) {
        v = (i - 48) == (shift           ? mode
                         : page == Play  ? drumMode
                         : page == Mixer ? m.monitor
                                         : row);
        if (!shift && page == Steps && m.seq.transport().playing)
          v = (i - 48) == visibleBeat() % 4;
        if (!shift && page == Detail)
          v = brightness == i - 48 + 1;
        if (!shift && stepsPage() && !t &&
            (page == Steps || stepPad >= 0 || fullStep)) {
          v = 0;
          if (i < 52 && fullStep)
            v = 2;
          else if (stepPad >= 0)
            v = i - 48 < hitsAt(stepPad).count;
        }
        if (!shift && page == Scenes) {
          for (int tr = 0; tr < N; ++tr)
            if (m.seq.head(tr).pending == i - 48)
              v = 2;
        }
      } else
        v = i == 53 ? m.seq.transport().playing : m.recording;
      return 0x9000 | v;
    }
    // Only colour by column where a column really owns a part.
    int r = i / 8, c = i % 8, col = 0, level = 0x96;
    constexpr int neutral = 3, amber = 8, saveColour = 37, loadColour = 21,
                  programColour = 49;
    const int program = t ? s.strip[t].program : s.kit;
    if (page == Home) {
      constexpr int destinations[] = {33,
                                      33,
                                      33,
                                      24,
                                      24,
                                      amber,
                                      programColour,
                                      neutral,
                                      33,
                                      programColour,
                                      neutral,
                                      24};
      if (i <= Detail)
        col = destinations[i];
      if (i == previous)
        level = 0x99;
    } else if (page <= Mixer) {
      auto &a = page == MIDI ? s.midi : s.audio;
      if (a.connected(r, c))
        col = colours[c];
      if (a.original(r, c))
        level = 0x92;
      if (shift && r == row && t == c) {
        col = 3;
        level = 0x9e;
      }
    } else if (page == Scenes) {
      auto h = m.seq.head(c);
      if (hasNotes(c, r)) {
        col = colours[c];
        bool current = h.enabled && h.slot == r;
        bool pending =
            h.pending == r || (current && h.pending == m.pendingStop);
        level = pending   ? 0x9e
                : current ? (m.seq.transport().playing ? 0x99 : 0x96)
                          : 0x91;
      }
      if (c == t && pattern == r && shift)
        col = 3;
    } else if (page == Steps || page == Detail) {
      if (page == Steps && r == 4) {
        col = c == visibleBeat() ? 3 : 2;
      } else if (page == Detail && !r) {
        col = colours[c];
        level = c == t ? 0x96 : 0x91;
        if (!t && !c && heldCount)
          col = drumColour(heldKeys[heldCount - 1].key);
      } else {
        auto [tr, p, k] = stepTarget(i);
        auto h = m.seq.head(tr);
        bool held =
            (i == stepPad && visible(i, heldTarget)) ||
            (i == shownPad && pressed[coord(i)] && visible(i, shownTarget));
        bool filter = tr == t && heldCount;
        auto hit = stepAt(i, level);
        if (hit.vel) {
          // The overview shows each instrument until a note is inspected.
          col = !tr                                ? drumColour(hit.key)
                : page == Detail || filter || held ? noteColour(hit.key)
                                                   : colours[tr];
        } else if (held)
          col = neutral;
        if (!held && !filter && h.enabled && h.slot == p &&
            m.seq.transport().playing && h.position / m.stepTicks == k) {
          col = neutral;
          level = 0x96;
        }
      }
    } else if (page == Play) {
      if (!r) {
        col = amber;
        bool upper = drumMode >= 2 && layerPad >= 0;
        level = c != s.kit ? 0x90 : upper ? 0x99 : 0x96;
      } else if (audition[i]) {
        col = neutral;
      } else {
        auto a = hit(i);
        col = drumColour(36 + a.index);
        level = a.level;
      }
    } else if (page == Device) {
      auto &x = s.strip[t];
      if (!r) {
        col = colours[c];
        level = c == t ? 0x96 : 0x91;
      } else if (r == 1) {
        col = t ? programColour : amber;
        level = c == program ? 0x96 : 0x91;
      } else {
        col = r == 2 ? 33 : r == 3 ? amber : programColour;
        level = c <= (r == 2   ? x.tone
                      : r == 3 ? x.attack
                               : x.release) /
                            16
                    ? 0x96
                    : 0x90;
      }
    } else if (page == FX) {
      auto &a = routeType ? s.audio : s.midi;
      col = r == 0             ? colours[c]
            : r == 1           ? (c < 5   ? 37
                                  : c < 7 ? 13
                                          : 0)
            : r == 2 || r == 3 ? (c < 5 ? 21 : 0)
            : c < 2            ? 9
            : c == 7           ? 3
                               : 0;
      bool on = r == 0   ? c == t
                : r == 1 ? (c == row || c == 5 + routeType)
                : r == 2 ? c == a.source[routeType ? t : row]
                : r == 3 ? c == a.sink[routeType ? row : t]
                         : c == 7 || (a.connected(row, t) &&
                                      c == !a.original(row, t));
      if (!on)
        level = 0x91;
    } else if (page == Macros) {
      if (!r)
        col = (occupied & (1 << c)) ? loadColour : 0;
      if (r == 1)
        col = saveColour;
      if (r == 2) {
        col = t ? programColour : amber;
        level = c == program ? 0x96 : 0x91;
      }
      if (r == 4) {
        col = neutral;
        level = s.tempo == 80 + 8 * c ? 0x96 : 0x91;
      }
      if (r == 3) {
        col = 0;
        if (lineAvailable && i == 31)
          col = lineOn ? 21 : 9;
        if (lineAvailable && i == 24 && linePending()) {
          col = 13;
          level = 0x9e;
        }
      }
    } else if (page == Edit)
      col = i == 0 ? 37 : i == 1 ? 21 : i == 2 ? 5 : i == 39 ? 3 : 0;
    else if (page == Files)
      col = c >= saveSlots && r <= 2     ? 0
            : !r                         ? 37
            : r <= 2 && files[c].name[0] ? (r == 1 ? 21 : 49)
            : i == 39                    ? 3
                                         : 0;
    else if (page == Name)
      col = i == 39             ? 21
            : i == 29           ? 5
            : i == 31           ? 9
            : c >= 5 && i != 37 ? 37
                                : 3;
    if (confirm == i && (page == Files || page == Name || page == Macros))
      level = 0x9e;
    if (action >= 0 && col)
      level = 0x9e;
    return (level << 8) | col;
  }
};
} // namespace live
