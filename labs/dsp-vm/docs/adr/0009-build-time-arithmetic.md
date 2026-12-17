# Select arithmetic and precision at build time

The [RP2040 SDK](https://www.raspberrypi.com/documentation/pico-sdk/runtime.html) provides software floating-point routines, whereas the [RP2350 Arm cores](https://www.raspberrypi.com/products/rp2350/) have single-precision hardware and DSP instructions. Build the engine for a chosen fixed-point or floating-point format and precision so the audio path can use target-specific arithmetic without testing the format for every operation.

## Target interpolation options

Select the interpolation weight precision and final rounding independently at compile time. Keep the oscillator phase width independent of both choices. Apply the same choice to wavetable morphing. Keep the table layout independent of rounding. Measure both options on each target before selecting defaults for real-time use. See the [precision and timing experiments](../lookup-precision.md).

## Evidence from the original implementation

At [0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src), CMake sets `FPM_WIDTH` to 16 and passes it to both the compiler and table generator. The original `dsp/types.h` distinguishes sample, coefficient, state and phase scaling, but ties their widths together. Floating-point helpers support setup and conversions. The interpreter retains 16-bit assumptions in sign extension, scaling and lookup shifts.

In an isolated host check, regenerating tables and compiling the original types at 16 and 32 bits produced matching table widths. Converting 440 Hz at 48 kHz to a phase increment and back gave 439.453125 Hz and 439.99996948 Hz respectively. A separate descriptor check showed `q15_descr::frac_bits` reporting zero because `calc_frac_bits` receives its last two arguments in reverse order. These are separate issues. Test both pitch accuracy and numeric descriptors when porting.

Use Fixed16, Fixed32, Float32 and Float64 builds with independent 16- or 32-bit phase. The assembler targets a specific build and the loader rejects incompatible formats. Compare the same source across builds in the browser.
