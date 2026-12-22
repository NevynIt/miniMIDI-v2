# R123 · Reflections preset

[Portable preset and monitor](reflections.hpp) · [Silent stimulus and checker](probe.hpp) · [Expected samples](results/probe.csv)

**One extra stereo pair on Charlie.** Keep the existing R119 player, delay, Main and gate. Use this optional diagnostic only when Charlie's Aux 8/9 is free. Reserve the pair during admission. If it is busy, decline the preset. The reverse bridge test also uses Aux.

Run `make probe` from `labs/patchbay/r130` with C++17 and the local Git objects. The three include paths are R117 `8824ebaa0cff`, R119 `a1457522b30f` and R120 `a651c54991da`. Take only the two headers above. [rig.hpp](rig.hpp) simulates all three lanes, service times, approvals and boots for host tests. Do not copy its resource estimates or boot IDs into a controller.

## Signal path

| Owner | At 48 kHz, 48 stereo frames per block |
| --- | --- |
| A | Stage `r130::preset()` through R117 with a future boundary and A/B/C votes. Eight plan bytes are `06 09 01 00 7f 00 00 00`. Select the diagnostic and bypass flag with the same approved start on A and C. Use a new run for each probe and clear old histories. |
| A source n | Give `alpha.publish` the same signed mono Reed on L and R, absolute peak ≤10,240. Main 2/3 and Send 4/5 carry this stem. Notes 10 is a valid empty batch on every quiet block. Keep accompaniment local and aligned. |
| B | Keep R119 Bravo on 2/3. For the octave version, schedule the selected note edges 6,000 frames after their dry counterparts. Maintain offsets, ownership and releases. |
| C | After successful `charlie.publish(plan,n,ia,tx)`, call `r130::attach(ia,tx,bypass)` before sealing once. C Main 2/3 remains wet only. C Aux 8/9 holds dry and dry plus wet. An invalid pair is absent. Never overwrite another client. |
| A receive k = n + 3 | Check `Gate::allow` for the whole snapshot. Use `alpha.receive` with all returns enabled. Then call `r130::read(rack,plan,k,ib,ic,out,mode,print)` with those same validated inputs. Use only `print.solo` on a separate private monitor. Leave Main untouched. |

`Mode::Bypass` requires C bypass. `Echo` uses only C. `Harmony` adds half the validated B return to the right channel before subtraction. The raw C wet return and A's independent dry copy check alignment. The result is the signed right minus left in 32 bits, before the optional level. One disagreement clears all 48 samples, including the already computed prefix. All missing, invalid and unapproved pairs fail silent. Refuse stale generations with `rack.observe` and require fresh votes, then refill the three-block hop. Panic takes precedence over every mode. Keep R119's global reset and fresh Play policy.

## First check

Use an idle, privately rendered run. Start a fresh short room with zero pre-roll and get actual admission first. For source blocks `n = start + i`, publish `r130::probe::source(i)` for `0 ≤ i < 502` with empty Notes. At receive block `n + 3` require `r130::probe::check(i,bypass,status,print,out.main)` on **every** block. Run once in Bypass and again in Echo. No amplifier, capture or USB output is required.

| Relative frame | Dry | Right in Echo | Isolated |
| ---: | ---: | ---: | ---: |
| 47 | 8,191 | 8,191 | 0 |
| 6,047 | −3,001 | 1,094 | 4,095 |
| 6,048 | 0 | −4,095 | −4,095 |
| 12,047 | 4,003 | 4,550 | 547 |
| 24,047 | 0 | 1,000 | 1,000 |

For the [host test](probe.cpp) the first source block is 103. At receive block 231 replace frame 17 with frame 16 and reseal. Expect a counter error, zero solo over the block, and dry −3,001 at offset 47. Also try a one-bit payload error at offset 47 with valid counters. Expect `Slipped` and the same intact Main. A changed C boot, a lost vote, Panic and a fresh run have separate checks. No transport timings, installations or hardware results are claimed.
