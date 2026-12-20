#pragma once
#include "live.hpp"

// Keep the musical readback identical on a USB board and in the browser.
// Each host adds its own timing, transport and engine diagnostics.
namespace studio {
inline void describe(auto& fields, auto& field, bool ready, bool active) {
    uint32_t seq[15] = {}, routes[11] = {}, show[5] = {}, peaks[9];
    const auto& d = studio::cfg.desk;
    fields("audio", d.audio, true);
    fields("strips", d.strips, true);
    fields("buses", d.buses, true);
    auto* cc = studio::cfg.fxKnobs;
    field("fxKnobs", {cc[0] & 127, cc[1] & 127, cc[2] & 127});
    field("master", {d.master});
    if (ready)
        studio::showStatus(show);
    fields("show", show, true);
    auto bank = studio::cfg.bank;
    field("rack", {bank, bank ? 6u : 2u, bank ? 0u : 3u});
    field("images", {uint32_t(studio::read("images", 0)), uint32_t(studio::read("images", 1)),
                     uint32_t(studio::read("images", 2)), uint32_t(studio::read("images", 3))});
    for (unsigned i = 0; i < 9; i++)
        peaks[i] = active ? studio::get(studio::peaks[i]) : 0;
    fields("peaks", peaks, true);
    field("boot", {studio::bootState()});
    field("script", {studio::scripted()});
    field("echoFeedback", {echoFeedback()});
    field("automation",
          {unsigned(arranged), actionCount, lastLane, lastValue, lastFrame, setupCount, setupPeak});
    if (ready)
        band::status(seq, routes);
    fields("seq", seq, true);
    fields("routes", routes, true);
}

inline void instruments(auto& field, uint32_t freeBytes) {
    field("knobs", {engine::knobsFor(0), engine::knobsFor(1)});
    auto panel = duet::panel();
    auto fx = duet::fxState();
    field("fx", {fx & 255, (fx >> 8) & 127, fx >> 16});
    field("duet", {panel & 15, (panel >> 4) & 15, (panel >> 8) & 15, (panel >> 12) & 15, duet::luaBytes(),
                   freeBytes});
}
} // namespace studio
