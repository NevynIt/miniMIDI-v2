#include "dsp/recording.hpp"
namespace dsp {
size_t Recording::Block::bytes() const {
  size_t n = sizeof(Block) + state.capacity() + events.capacity() * sizeof(Event) +
             values.capacity() * sizeof(double) + audio.capacity() * sizeof(float);
  for (auto &channel : input)
    n += channel.capacity() * sizeof(float);
  return n;
}
bool Recording::capture(unsigned n, const float *const *inputs, std::span<const Event> events) {
  auto &r = debug.rack;
  if (!n || n > Frames || n > window || events.size() > Rack::MaxEvents || branches.size() > 1)
    return false;
  audition(true);
  Block b;
  r.snapshot(b.state);
  b.frames = n;
  b.events.assign(events.begin(), events.end());
  if (inputs)
    for (int ch = 0; ch < Channels; ch++)
      if (inputs[ch])
        b.input[ch].assign(inputs[ch], inputs[ch] + n);
  b.values.resize(watches.size());
  b.audio.resize(n);
  if (b.bytes() > limit || !debug.begin(n, inputs, events))
    return false;
  r.run();
  for (size_t j = 0; j < watches.size(); j++)
    b.values[j] = watches[j].read(r);
  for (unsigned j = 0; j < n; j++)
    b.audio[j] = r.output(0, j);
  while (memory + b.bytes() > limit || frames + n > window) {
    frames -= blocks.front().frames;
    memory -= blocks.front().bytes();
    blocks.pop_front();
  }
  memory += b.bytes();
  frames += n;
  blocks.push_back(std::move(b));
  index = blocks.size() - 1;
  return true;
}
bool Recording::seek(size_t target, int step, size_t branch) {
  if (target >= blocks.size() || branch >= branches.size())
    return false;
  audition(false);
  const auto &edits = branches[branch];
  auto start = edits.empty() ? target : std::min(target, edits.front().block);
  auto &r = debug.rack;
  if (!r.restore(blocks[start].state))
    return false;
  for (size_t i = start; i <= target; i++) {
    auto &b = blocks[i];
    const float *inputs[Channels]{};
    for (int k = 0; k < Channels; k++)
      if (!b.input[k].empty())
        inputs[k] = b.input[k].data();
    if (!debug.begin(b.frames, inputs, b.events))
      return false;
    int end = i == target ? step : -1;
    for (auto &e : edits)
      if (e.block == i && (end < 0 || int(e.step) <= end)) {
        debug.drive(e.step, -1, false);
        if (r.steps != e.step || !r.edit(e.cell.part, e.cell.buffer, e.cell.at, e.value, e.raw))
          return false;
      }
    debug.drive(end, -1, false, false, i < target);
  }
  selectedBranch = branch;
  index = target;
  return true;
}
bool Recording::fork(Cell cell, double value, bool raw) {
  auto &r = debug.rack;
  if (branches.size() >= 4 || !r.active() || blocks.empty())
    return false;
  auto list = branches[selectedBranch];
  std::erase_if(list,
                [&](auto &e) { return e.block > index || (e.block == index && e.step > r.steps); });
  list.push_back({index, r.steps, cell, value, raw});
  if (memory + list.capacity() * sizeof(Edit) > limit ||
      !r.edit(cell.part, cell.buffer, cell.at, value, raw))
    return false;
  memory += list.capacity() * sizeof(Edit);
  selectedBranch = branches.size();
  branches.push_back(std::move(list));
  return true;
}
} // namespace dsp
