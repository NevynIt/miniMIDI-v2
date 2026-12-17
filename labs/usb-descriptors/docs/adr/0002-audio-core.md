# Reserve core 1 for audio

USB service bursts can compete with a render deadline even when average CPU use is low. Keep USB, MIDI, serial diagnostics and mass storage on core 0 and reserve core 1 for audio. Measure the cost of handing off data between cores so the experiment tells us how much room remains for future DSP.
