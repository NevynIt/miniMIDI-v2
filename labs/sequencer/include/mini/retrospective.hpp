#pragma once
#include "sequencer.hpp"
#include <algorithm>
#include <type_traits>

// Retrospective capture is opt-in. The owner chooses a single ordered stream,
// supplies its starting configuration, and snapshots it before each downbeat.
namespace mini {

// Absolute frame on input, relative frame in a take. Tick stays in the source
// score's coordinates so a seek cannot reorder the actual performance.
struct Gesture {
  Frame frame;
  Tick tick;
  Id origin; // original pattern row / cue ID, zero for an unnumbered gesture
  int value;
  int target;
  uint8_t track;
  Port port;
  Midi message; // source also tags a direct call
  CueKind kind;
  bool direct;

  static Gesture midi(const Output &o) {
    return {o.frame, o.position, o.id, 0, 0, o.track, o.port, o.midi, {}, false};
  }
  static Gesture cue(const CueOutput &o, uint8_t source) {
    return {o.frame, o.at, o.id, o.value, o.target, 0, {}, {0, 0, 0, source}, o.kind, true};
  }
  bool valid() const {
    if (tick < 0) return false;
    if (!direct)
      return track < tracks && port <= Port::Cue && message.status >= 128 && message.a < 128 &&
             message.b < 128;
    if (unsigned(target) > 65535) return false;
    if (kind == CueKind::Tempo) return !target && value >= 20000 && value <= 300000;
    if (kind == CueKind::Parameter) return value >= -10000 && value <= 10000;
    return kind <= CueKind::Routes && unsigned(value) <= 65535;
  }
};

// Key state belongs to a particular tap. Keep repeated strikes and releases
// literal. Pedal/controller state is part of the receiver's project.
template <size_t Capacity> struct HeldKeys {
  static_assert(Capacity > 0);
  struct Key {
    Frame frame;
    Midi midi;
    uint8_t track;
    Port port;
  };
  Key keys[Capacity]{};
  size_t count = 0;
  bool complete = true;
  void observe(const Gesture &g) {
    if (g.direct || g.port == Port::Cue) return;
    const auto &m = g.message;
    if (m.on()) {
      if (count < Capacity)
        keys[count++] = {g.frame, m, g.track, g.port};
      else
        complete = false;
    } else if (m.off()) {
      for (size_t i = 0; i < count; ++i) {
        const auto &k = keys[i];
        if (k.track != g.track || k.port != g.port || m.source != k.midi.source ||
            (m.status & 15) != (k.midi.status & 15) || m.a != k.midi.a)
          continue;
        for (++i; i < count; ++i)
          keys[i - 1] = keys[i];
        --count;
        break;
      }
    }
  }
};

struct TakeRow {
  Id id;
  Gesture event;
};

// A literal delivery log. Frame and ID break ties, including MIDI before a
// direct action on the same frame. No generation of echoes, glides or gates.
template <size_t Capacity> class Take {
  static_assert(Capacity > 0 && Capacity <= UINT32_MAX);
  TakeRow data_[Capacity];
  size_t used_ = 0;
  Id serial_ = 0;
  Frame length_ = 0;

  template <class, size_t> friend class Retrospective;
  static bool before(const TakeRow &a, const TakeRow &b) {
    return a.event.frame < b.event.frame ||
           (a.event.frame == b.event.frame && a.id < b.id);
  }
  // An edit only moves the neighbours crossed by this event.
  void place(size_t i, const TakeRow &row) {
    while (i && before(row, data_[i - 1])) {
      data_[i] = data_[i - 1];
      --i;
    }
    while (i + 1 < used_ && before(data_[i + 1], row)) {
      data_[i] = data_[i + 1];
      ++i;
    }
    data_[i] = row;
  }

public:
  void reset(Frame length) {
    length_ = length;
    serial_ = used_ = 0;
  }
  size_t size() const { return used_; }
  Frame length() const { return length_; }
  const TakeRow *row(size_t i) const { return i < used_ ? &data_[i] : nullptr; }
  Result add(const Gesture &g, Id restored = 0) {
    if (g.frame >= length_ || !g.valid()) return {Status::Invalid};
    if (used_ == Capacity || (!restored && serial_ == UINT32_MAX)) return {Status::Full};
    if (restored && restored <= serial_) {
      for (size_t i = 0; i < used_; ++i)
        if (data_[i].id == restored) return {Status::Invalid};
    }
    const Id id = restored ? restored : serial_ + 1;
    serial_ = std::max(serial_, id);
    place(used_++, {id, g});
    return {Status::Applied, id};
  }
  Result erase(Id id) {
    for (size_t i = 0; i < used_; ++i)
      if (data_[i].id == id) {
        for (++i; i < used_; ++i)
          data_[i - 1] = data_[i];
        --used_;
        return {Status::Applied, id};
      }
    return {Status::Invalid};
  }
  Result update(Id id, Gesture g) {
    if (!g.valid() || g.frame >= length_) return {Status::Invalid};
    for (size_t i = 0; i < used_; ++i)
      if (data_[i].id == id) {
        place(i, {id, g});
        return {Status::Applied, id};
      }
    return {Status::Invalid};
  }
  template <class Visit> void visit(Frame begin, Frame end, Visit emit) const {
    auto p = std::lower_bound(data_, data_ + used_, begin,
                              [](const TakeRow &r, Frame f) { return r.event.frame < f; });
    for (; p != data_ + used_ && p->event.frame < end; ++p)
      emit(*p);
  }
};

enum class Recovery { Ready, TooShort, Missing, Overwritten, Full };
struct Window {
  Recovery status;
  PlayedBar begin{}, end{};
  uint64_t rows = 0, lost = 0;
  Frame offsets[9]{}; // actual bar lines, relative to the recovered start
};

// Project is the caller's small value snapshot (or handle into a pinned store).
// Keep eight completed bars and the opening mark of the one in progress.
template <class Project, size_t Capacity = 512> class Retrospective {
  static_assert(Capacity > 0 && std::is_trivially_copyable_v<Project>);
  struct Mark {
    PlayedBar at;
    uint64_t next;
    Project project;
    bool complete;
  };
  static constexpr size_t marks = 9;
  Gesture ring_[Capacity];
  Mark edges_[marks];
  uint64_t written_ = 0;
  size_t cursor_ = 0, count_ = 0;
  Frame latest_ = 0;
  bool discontinuity_ = false;

public:
  void begin(PlayedBar at, const Project &project, bool complete = true) {
    written_ = cursor_ = 0;
    count_ = 1;
    latest_ = at.frame;
    discontinuity_ = false;
    edges_[0] = {at, 0, project, complete};
  }
  // An upstream loss invalidates any window that would use the missing data.
  void gap() {
    count_ = 0;
    discontinuity_ = true;
  }
  void boundary(PlayedBar at, const Project &project, bool complete = true) {
    if (count_ && (at.index != edges_[cursor_].at.index + 1 || at.frame <= latest_)) gap();
    cursor_ = (cursor_ + 1) % marks;
    edges_[cursor_] = {at, written_, project, complete};
    if (count_ < marks) ++count_;
    latest_ = at.frame;
  }
  bool push(const Gesture &g) {
    if (!count_ || g.frame < latest_ || !g.valid()) {
      gap();
      return false;
    }
    latest_ = g.frame;
    ring_[written_++ % Capacity] = g;
    return true;
  }
  uint64_t overwritten() const { return written_ > Capacity ? written_ - Capacity : 0; }
  size_t completed() const { return count_ ? count_ - 1 : 0; }
  Window inspect() const {
    if (count_ < marks) return {discontinuity_ ? Recovery::Missing : Recovery::TooShort};
    const auto &first = edges_[(cursor_ + 1) % marks];
    const auto &last = edges_[cursor_];
    Window w{Recovery::Ready, first.at, last.at, last.next - first.next};
    for (size_t i = 0; i < marks; ++i)
      w.offsets[i] = edges_[(cursor_ + 1 + i) % marks].at.frame - first.at.frame;
    if (first.next < overwritten()) {
      w.lost = std::min(w.rows, overwritten() - first.next);
      if (w.lost) w.status = Recovery::Overwritten;
    }
    if (!first.complete) w.status = Recovery::Missing;
    return w;
  }
  // Single writer. Call between windows. Failure preserves the previous take.
  template <size_t N> Window recover(Take<N> &out, Project &project) const {
    Window w = inspect();
    if (w.status != Recovery::Ready) return w;
    if (w.rows > N) {
      w.status = Recovery::Full;
      return w;
    }
    const auto &first = edges_[(cursor_ + 1) % marks];
    project = first.project;
    out.reset(w.end.frame - w.begin.frame);
    // push already validated the gestures and their order. The boundary
    // checks above guarantee a complete half-open window that fits the spare.
    size_t cursor = first.next % Capacity;
    for (size_t i = 0; i < w.rows; ++i) {
      auto &row = out.data_[i];
      row.id = i + 1;
      row.event = ring_[cursor];
      row.event.frame -= w.begin.frame;
      if (++cursor == Capacity) cursor = 0;
    }
    out.serial_ = out.used_ = w.rows;
    return w;
  }
};
} // namespace mini
