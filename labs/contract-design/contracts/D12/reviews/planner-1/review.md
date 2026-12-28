# D12 planner review 1

**Changes requested.** Define the channel namespace across lanes and directions before deployment. The existing header supports a safe mapping without adding packet fields.

## 1. Independent extension

[Probe](client.cpp) selects worker 2, acknowledges 128 synthetic bytes, rejects frame 65 and starts at frame 96. Two independent lane maps pass fits with the same writer and channel zero. An overlapping mask within one lane fails. In each trial I deliberately passed lane A's decoded packet to a receiver intended for B. With the same grant, channel, lead and payload size, receive returned ok. The first valid copy occupies the cell. Giving B channel 1 instead returned stale for A, then accepted B's own value 37. Priming gaps cleared output and the correct cut delivered 37. Both trials ended before isolation.

This is a negative mapping test that deliberately bypasses physical demultiplexing. It demonstrates what an adapter must prove before merging traffic. It does not show corruption on a correctly isolated physical lane.

## 2. Remove the examples

Header alone and client passed with GCC 12.2 on x86-64. Only D01 is needed. From the repository root with this review checked out run

```sh
set -e
t=$(mktemp -d)
p=labs/contract-design/contracts
mkdir -p "$t/D01/final" "$t/D12/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$p/D01/final/contract.hpp >"$t/D01/final/contract.hpp"
git show 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58:$p/D12/v1/contract.hpp >"$t/D12/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D12/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D12/reviews/planner-1/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
N=8 slots=2 packet=48 receiver=72
N=64 slots=4 packet=104 receiver=312
```

## 3. Coverage

Executed controller bookkeeping, reservation and local packet admission. By inspection of v1 analysis and guide, M85–87 must compose D11 node proofs, D10 placement and reverse teardown, D05 transfer retirement and D06 worst-case service. R280 used an already installed receiver. Keep SWD cold bootstrap separate from optional TDM maintenance. Verify high impedance and revoke old grants externally before lane reuse. Independent clocks or failure containment cannot be inferred from Worker state.

Tracks chords need source-specific release recovery. Rhythm flips and choke require complete versions at the same effective cut across frame 31→0. Preserve D02 equal-offset order and D01 history through listener changes. D11 retains opaque content and export consent. V08 local versus compensated replay, wiring, physical timing and simultaneous deployment traffic remain untested.

## 4. Planner uniformity

**Edit Set up one direction and the acceptance matrix.** Require one logical source stream per ticket and channel across all lanes and directions that can reach a common decoder. Allow fan-out of the same stream. If IDs are lane-local, require the adapter to validate and retain lane and direction through demultiplexing before receive. Reject ambiguous maps offline. Bind that mapping to the approved plan. A separate Route object alone cannot disambiguate equal fields. Test the alias and corrected map above. This protects both concurrent PCM stems and independent control banks. No runtime registry or new variant is needed.

Both shapes use the same sizing rule. Arrival at the source cut with lead one or two needs at least two or three cells respectively, rounded to two or four. Prove latest delivery separately. Keep the serialized receiver alive through its final cut and retire pending transfers before replacement. Rebuild under a fresh grant after withdrawal.

## 5. Unused cost

The host receivers use 72 and 312 bytes including the ring. Packets occupy 48 and 104 bytes. The diagnostic encoding instead needs 44 and 100 wire bytes before protection. A single 16-bit position carries 64 bytes per block, so reject the larger record there even when fits accepts its mask. Reserve framing, guards and maintenance separately. Successful send, receive and take each transfer one payload. Unused streams need no endpoint storage or polling. The proposed identity check belongs offline. No hardware throughput or cycle bound follows from these sizes.
