// Frozen windows only. This workspace belongs to the viewer, never the producer.
#pragma once
#include "capture.hpp"
#include <cmath>

namespace inspect {
constexpr unsigned MaxSamples = 8192;
constexpr double Tau = 6.2831853071795864769;
struct Level {
  double rms, peak, rails, peakBin;
};
struct Summary {
  Level dry, wet;
  double clips, firstClip, changed, differenceRms;
};
static_assert(sizeof(Summary) == 12 * sizeof(double));
struct Analysis {
  Summary summary;
  float amplitude[2][MaxSamples / 2 + 1];
  double real[MaxSamples], imag[MaxSamples];

  // Periodic Hann. Single-sided amplitude divided by the coherent gain.
  // Leave the DC and Nyquist bins single. Find the strongest non-DC bin.
  unsigned spectrum(const Point *x, unsigned n, unsigned channel) {
    for (unsigned i = 0; i < n; ++i) {
      auto s = channel ? x[i].wet : x[i].dry;
      real[i] = s * (0.5 - 0.5 * std::cos(Tau * i / n));
      imag[i] = 0;
    }
    unsigned j = 0;
    for (unsigned i = 1; i < n; ++i) {
      unsigned bit = n >> 1;
      while (j & bit) {
        j ^= bit;
        bit >>= 1;
      }
      j ^= bit;
      if (j > i) {
        double v = real[j];
        real[j] = real[i];
        real[i] = v;
      }
    }
    for (unsigned width = 2; width <= n; width *= 2) {
      unsigned half = width / 2;
      for (unsigned col = 0; col < half; ++col) {
        const double c = std::cos(Tau * col / width), s = -std::sin(Tau * col / width);
        for (unsigned left = col; left < n; left += width) {
          const auto right = left + half;
          const double a = real[right] * c - imag[right] * s;
          const double b = real[right] * s + imag[right] * c;
          real[right] = real[left] - a;
          imag[right] = imag[left] - b;
          real[left] += a;
          imag[left] += b;
        }
      }
    }
    unsigned peak = 0;
    // An alternating signal ties the final interior bin after one-sided scaling. Prefer Nyquist.
    float largest = 0;
    for (unsigned k = 0; k <= n / 2; ++k) {
      const auto mag = std::sqrt(real[k] * real[k] + imag[k] * imag[k]);
      const auto norm = (k == 0 || k == n / 2) ? 2 : 4;
      auto &bin = amplitude[channel][k];
      bin = float(norm * mag / (n * 32768.0));
      if (k && (bin > largest || (k == n / 2 && bin == largest && bin > 0))) {
        peak = k;
        largest = bin;
      }
    }
    return peak;
  }

  bool measure(const Take &take) {
    const unsigned n = take.written;
    if (take.phase != Phase::Ready || n < 64 || n > MaxSamples || (n & (n - 1)))
      return false;
    summary = {};
    summary.firstClip = -1;
    auto add = [](Level &l, int v) {
      const int magnitude = v < 0 ? -v : v;
      l.rms += double(v) * v;
      if (magnitude > l.peak)
        l.peak = magnitude;
      if (v == -32768 || v == 32767)
        ++l.rails;
    };
    for (unsigned i = 0; i < n; ++i) {
      const auto &p = take.points[i];
      add(summary.dry, p.dry);
      add(summary.wet, p.wet);
      if (p.raw > 32767 || p.raw < -32768) {
        if (summary.clips == 0)
          summary.firstClip = i;
        ++summary.clips;
      }
      const int d = p.wet - p.dry;
      summary.changed += d != 0;
      summary.differenceRms += double(d) * d;
    }
    summary.dry.rms = std::sqrt(summary.dry.rms / n);
    summary.wet.rms = std::sqrt(summary.wet.rms / n);
    summary.differenceRms = std::sqrt(summary.differenceRms / n);
    summary.dry.peakBin = spectrum(take.points, n, 0);
    summary.wet.peakBin = spectrum(take.points, n, 1);
    return true;
  }
};
} // namespace inspect
