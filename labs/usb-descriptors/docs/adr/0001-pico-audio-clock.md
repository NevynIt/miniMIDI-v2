# The Pico owns the audio clock

miniMIDI needs a continuous audio timeline even when the computer stops streaming. The Pico clocks playback and capture locally and sends rate feedback to the host. This adds synchronization work but lets future audio processing run independently of USB traffic.
