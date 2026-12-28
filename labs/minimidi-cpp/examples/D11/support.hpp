#pragma once
#include <minimidi/planning.hpp>
namespace countin {
using namespace minimidi::planning;
namespace pkg = minimidi::native;

enum class Board { compact, expanded };
struct Project {
  Board board;
  Word cuePin;
  Word attacks;
  Word leadFrames;
  bool externalTable;
  bool secondCue = false;
};

// Only the offline catalogue supplies capacities, schemas and costs.
inline Report inspect(Project project, Build selected,
                      Evidence proof) noexcept {
  if (project.board != Board::compact && project.board != Board::expanded)
    return {Issue::malformed};
  const Word extra = project.secondCue ? 1 : 0;
  const bool small = project.board == Board::compact;
#ifdef __EMSCRIPTEN__
  constexpr pkg::Target target{12,3,1};
#else
  constexpr pkg::Target target{11,2,1};
#endif
  constexpr pkg::Symbol exports[] = {{1, 10}, {2, 11}, {3, 12}};
  const pkg::Module modules[] = {{target, pkg::Binding::context, exports, {}}};
  const Resource resources[] = {
      {Kind::sram, 8192}, {Kind::exclusive, 8}, {Kind::external, 8192}};
  // Code, two voice states, two PCM buffers, sum, cue state, shared stack,
  // MIDI ingress, reserved pin, cue pin and immutable waveform.
  const Claim claims[] = {{1, 0, 0, 2048, 2048},
                          {2, 0, 2048, 64, 64},
                          {3, 0, 2112, 64, 64},
                          {2, 0, 2176, 64, 64},
                          {3, 0, 2240, 64, 64},
                          {4, 0, 2304, 64, 64},
                          {5, 0, 2368, 64, 64},
                          {1, 0, 2432, 1024, 64},
                          {6, 0, 3456, 256, 64},
                          {7, 1, small ? 2u : 4u, 1},
                          {5, 1, project.cuePin, 1},
                          {1, project.externalTable ? 2u : 0u, 3712, 64, 64},
                          {8, 0, 3776, 64, 64},
                          {8, 1, 6, 1}};
  // Reserve an equal number of releases and three carried events.
  if (project.attacks > (UINT32_MAX - 3) / 2)
    return {Issue::malformed};
  const Demand demands[] = {
      {6, 1, 2 * project.attacks + 3, minimidi::MidiWindow::capacity},
      {2, 2, 32, 32},
      {3, 2, 32, 32},
      {4, 3, 2, 2},
      {5, 4, 1, 1},
      {8, 4, 1, 1}};
  constexpr Connection cables[] = {{{1, 32}, {11, 32}}, {{2, 32}, {12, 32}}};
  const Budget core[] = {{small ? 120000000u : 150000000u,
                          small ? 30000u : 45000u, 5000, 18000, 7000}};
  constexpr Word left[] = {0, 1, 3, 7, 11}, right[] = {0, 2, 4, 7, 11},
                 mixer[] = {0, 3, 4, 5, 7}, pad[] = {0, 6, 7, 8},
                 second[] = {0, 12, 7, 8};
  const Job jobs[] = {{2, 0, Path::block, 12000, left},
                      {3, 0, Path::block, 12000, right},
                      {4, 0, Path::block, 8000, mixer},
                      {5, 0, Path::turn, 3000, pad},
                      {8, 0, Path::turn, 3000, second}};
  const Deadline deadlines[] = {{3, 1, 8, project.leadFrames},
                                {4, 1, 8, project.leadFrames}};
  const Node node{target,
                  48000,
                  modules,
                  resources,
                  {claims, 12 + 2 * extra},
                  {demands, 5 + extra},
                  core,
                  {jobs, 4 + extra},
                  {deadlines, 1 + extra},
                  cables};
  return assess(node, selected, proof);
}
} // namespace countin
