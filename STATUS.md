# Softhe fork status — 2026-12-29

## Integration

- Softhe/WinCompositorGuard main a7b63dc merged PR #1. The original repository was untouched.
- PR #2 is a draft based on main. Keep the scheduling policy experimental. Its startup path overlaps this branch.
- PR #3 (248b865) switches release endpoints and adds installer transport tests. Five loopback cases passed under Windows PowerShell 5.1 and PowerShell 7. A real Softhe release is needed for end-to-end installation and updating.
- PR #4 (80e3c3e) merges 1928af2 and 7dfbc80 with main. The monitor retains immediate drawing and swaps reusable snapshots. Review sampling before adoption. It conflicts with the startup-only engine signature.
- This branch isolates startup name rules (9ec36cf). New processes appearing after startup still need two snapshots. No faster polling or compiler relief.

Each candidate (#3, #4 and startup only) passed four CTest suites with both MSVC and GCC. Each MSVC executable also completed --once in monitor-only mode. These runs used the build PC. No new VM, installed candidate, gaming PC, signing or release testing.

## Startup measurement

Eight alternating runs per variant on a 24-logical-CPU build PC. The harness uses the real scanner and engine with a disposable child named rustc.exe and private lifecycle names. It includes process load and setup and excludes child creation. Success requires Idle priority and a restricted affinity mask. Median time was 1015.4 ms on a7b63dc and 13.15 ms on the startup-only branch. This does not measure game frames or full installed startup.

## Recovery investigation

The simulator stubs process termination and runs 500 virtual timelines per scenario. The following percentages represent timelines with at least one restart in a self-resolving scenario. These are synthetic inputs, not field failure rates.

| Scenario | Merged | Extra confirmation probe |
| --- | ---: | ---: |
| 60/240 Hz switching, high CPU | 39.8% | 32.2% |
| Heavy temporary bursts | 10.0% | 2.8% |
| Intermittent stalls | 82.2% | 69.4% |
| 30 FPS on a 60 Hz remote display with CPU bursts | 79.2% | 71.4% |

One extra unhealthy reading increased median simulated recovery from 25.92 to 28.93 seconds for a persistent 67.8/240 Hz stall. It cannot reliably distinguish a lower display cadence from a stall. The mixed-refresh path retains the fast target after observing a fast clock. The remote scenario supplies a 60 Hz target while presenting at 30 FPS. Short recoveries between samples can be missed. The simulator ends on a restart and does not establish that restarting would help.

At 0.4 FPS, a typical 2.5-second flush fails the monitor's 2-second sample filter. In an isolated variant, raising only that bound to 3.5 seconds changed 500/500 missed recoveries to 0/500 and a 32.70-second median. Neither experimental change is in production. A longer accepted wait can also include transient display transitions. Validate display changes, remote sessions and real stalls before enabling new restart behavior.

## Boundary

Stop before any gaming PC access or testing. Do not publish a release yet. Local logs, source snapshots, simulator variants, and startup harnesses are in the build user's Documents/WinCompositorGuard-Evidence/20261229 directory. Simulation output uses a generic variant label. Use the source and filename to distinguish variants.
