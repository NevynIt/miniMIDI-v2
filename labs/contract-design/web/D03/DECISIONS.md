# Processing jobs and voice ownership

* Draft 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3 includes research in D03/v1/analysis.md. D01 and D02 final pins are in README.md.
* Planner f413d307a4d2d982c5a22230a61a710efb0f2529 requested explicit recovery and lifecycle rules. Runtime 96924cda8184aad0ba777126f98143361e7ff0ae approved with optional cost refinements.
* Refinement 920eb177d50a33d562777ef9ecd171c3bf7ea913 specifies exclusive discard or suppression through retirement and replaces a step count with hasRR. Success writes directly. Failure costs one 64-byte clear or a MIDI count reset per destination when using discard. Keep note cleanup separate.
* Planner e364969c21a0785716a9fa9206b350b39c9e7c35 and runtime 4296b48f4cbb61597d8123f9cace4024244fbabd both approved that revision. Final header and console example are identical to the reviewed bytes. Playback is a separate consumer.

## Admission

Bind schema, 48 kHz rate, work dimensions, arithmetic and image during planning. This avoids dynamic negotiation and per-voice dispatch. Keep FIFO accounting in the manager so stolen notes still consume their releases. Separate jobs allow independent routing at the cost of more state and calls. Three Arm solos consume 840 bytes before mixing versus 300 for the trio. Three stems and two sums write 320 PCM bytes versus 64. Charge layers, partials and routing separately.

For N voices and E events the manager scans at most (E+32)N slots plus (2N+E)N rank visits. Initial occupants and attacks bound thefts and completions. Initial pedal holds and releases bound tail transitions. This gives 420 visits for three voices and 51 events, excluding calls and arithmetic. Pedal lift can still be quadratic. Measure before adding a newest-rank shortcut. Budget up to 51 checked appends for the limiter and 32L clip reads plus 51L choke checks for L lanes.

## Timing clarification

The inner frame comparison in timeline fails once per processed event, up to 51 times, and succeeds at most 31 times altogether. The final fill completes the 32 frames. This corrects the draft comparison count in D03/v2/TIMING.md. Keep D02 offsets. Removing them saves no 64-byte allocation cell at 48 or 51 events and would move both Circuit hits at 3000 and 7000 forward by 24 frames.
