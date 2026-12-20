#pragma once
#include "sequencer.hpp"
#include <algorithm>

// Optional, caller-owned musical data. Installation, routing, parameter binding
// and the decision to accept each message stay at the destination.
namespace mini {
struct Cue {
  Tick at;
  CueKind kind;
  int target;
  int value;
  // A parameter line has intervals + 1 separately due samples, including both ends.
  Tick duration = 0;
  int endValue = 0, intervals = 0;
};
struct CueRow {
  Id id;
  Cue cue;
};

class CueTrack {
public:
  static constexpr int maxCues = 128, maxPoints = 512;
  int rows() const { return used_; }
  int points() const { return count_; }
  void clear() {
    used_ = count_ = 0;
    serial_ = 0;
  }
  Tick length() const { return length_; }
  bool loops() const { return loop_; }
  bool row(int i, CueRow &out) const {
    if (i < 0 || i >= used_) return false;
    out = rows_[i];
    return true;
  }
  constexpr Result span(Tick length, bool loop) {
    if (length < beat / 64 || length > maxLength || (count_ && points_[count_ - 1].at >= length))
      return {Status::Invalid};
    length_ = length;
    loop_ = loop;
    return {};
  }
  // Supplying increasing IDs lets a reader restore an edited score with gaps.
  constexpr Result add(Cue c, Id restore = 0) {
    if (!valid(c) || (restore && restore <= serial_)) return {Status::Invalid};
    if (used_ == maxCues || count_ + c.intervals + 1 > maxPoints || serial_ == UINT32_MAX)
      return {Status::Full};
    serial_ = restore ? restore : serial_ + 1;
    rows_[used_] = {serial_, c};
    index(used_++);
    return {Status::Applied, serial_};
  }
  Result update(Id id, Cue c) {
    int i = find(id);
    if (i < 0 || !valid(c)) return {Status::Invalid};
    if (count_ - rows_[i].cue.intervals + c.intervals > maxPoints) return {Status::Full};
    removePoints(i, false);
    rows_[i].cue = c;
    index(i);
    return {Status::Applied, id};
  }
  Result erase(Id id) {
    int i = find(id);
    if (i < 0) return {Status::Invalid};
    removePoints(i, true);
    for (++i; i < used_; ++i)
      rows_[i - 1] = rows_[i];
    --used_;
    return {Status::Applied, id};
  }

private:
  friend class Sequencer;
  struct Point {
    uint32_t at;
    uint16_t row, sample;
  };
  CueRow rows_[maxCues]{};
  Point points_[maxPoints]{};
  int used_ = 0, count_ = 0;
  Id serial_ = 0;
  Tick length_ = maxLength;
  bool loop_ = false;

  constexpr bool valid(const Cue &c) const {
    if (c.at < 0 || c.at >= length_ || c.kind > CueKind::Parameter || unsigned(c.target) > 65535)
      return false;
    if (c.kind == CueKind::Parameter) {
      if (c.value < -10000 || c.value > 10000 || c.endValue < -10000 || c.endValue > 10000)
        return false;
      if (c.intervals)
        return c.intervals > 0 && c.intervals < maxPoints && c.duration >= c.intervals &&
               c.duration < length_ - c.at;
    } else if (c.kind == CueKind::Tempo) {
      if (c.target != 0 || c.value < 20000 || c.value > 300000) return false;
    } else if (unsigned(c.value) > 65535)
      return false;
    return !c.duration && !c.intervals && !c.endValue;
  }
  int find(Id id) const {
    for (int i = 0; i < used_; ++i)
      if (rows_[i].id == id) return i;
    return -1;
  }
  void removePoints(int row, bool compact) {
    int n = 0;
    for (int i = 0; i < count_; ++i) {
      auto p = points_[i];
      if (p.row == row) continue;
      if (compact && p.row > row) --p.row;
      points_[n++] = p;
    }
    count_ = n;
  }
  // Sort on edit. Equal-kind ties keep insertion order even after moves.
  constexpr void index(int row) {
    const auto &c = rows_[row].cue;
    int i = 0;
    for (int k = 0; k <= c.intervals; ++k) {
      const auto at = c.at + (k ? c.duration * k / c.intervals : 0);
      while (i < count_) {
        const auto &p = points_[i];
        const auto kind = rows_[p.row].cue.kind;
        if (p.at > at || (p.at == at && (kind > c.kind || (kind == c.kind && p.row > row)))) break;
        ++i;
      }
      std::move_backward(points_ + i, points_ + count_, points_ + count_ + 1);
      points_[i++] = {uint32_t(at), uint16_t(row), uint16_t(k)};
      ++count_;
    }
  }
  // The host gives only this frame's crossed ticks. Binary search also handles
  // live edits and jumps without replaying prior samples or retaining a ramp.
  template <class Send> Tick visit(Tick from, Tick through, Frame frame, Send send) const {
    if (!count_) return -1;
    Tick base = loop_ ? from / length_ * length_ : 0;
    const auto *end = points_ + count_;
    auto *p = std::lower_bound(points_, end, from - base, [](Point x, Tick t) { return x.at < t; });
    for (;;) {
      if (p == end) {
        if (!loop_) return -1;
        p = points_;
        base += length_;
      }
      const auto due = base + p->at;
      if (due > through) return due;
      const auto &r = rows_[p->row];
      const auto &c = r.cue;
      int value = c.value;
      if (p->sample) value += int(int64_t(c.endValue - c.value) * p->sample / c.intervals);
      send(CueOutput{frame, due, r.id, c.kind, c.target, value});
      ++p;
    }
  }
};
} // namespace mini
