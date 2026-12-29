# WinCompositorGuard fork: status, 2026-12-29

All branches and PRs go to Softhe/WinCompositorGuard. Upstream PRs 10-14 were closed without merging.

## Branches

| Branch | Contents | State |
|---|---|---|
| `softhe/guard-stable` | Live Monitor, tray, update-check deadline, journal retry, confirmed auto-heal | Reviewed, fixed, tested. Merge first. |
| `softhe/scheduling-experiment` | On top of guard-stable: starved-build relief, rules on first sight, protection at start | Reviewed, fixed, tested. Experimental until used on real hardware. |
| `softhe/thread-index` | Fast lookup for processes with 64+ threads, on `t3/find-runtime-speedup` (1928af2) | Tested. Belongs with that branch; conflicts with the two above in `src/main.cpp`. |

## Fixed in the review

- Auto-heal was dropped when DWM was too stalled to finish a reading in 4 s. A confirming reading may now take up to 10 s.
- Throttling a compiler on its first scan could stall a whole build. New compilers are left alone while a build is starved.
- Relief budget is 50 percent of the workload lane, not 25: small builds under load took 16 s instead of 34 s.
- Added tests for heal confirmation, journal retry and first-scan throttling.

## Verified

- Test suites: 4 of 4 pass on MSVC and g++ for all three branches.
- Auto-heal: simulated clock only, 500 runs per case. Worst-case restart of an already recovered DWM: 97 to 17 percent. A heal takes about 2 s longer.
- VM (Windows 11 LTSC 2024, 4 CPUs): install, tray icon and menu, pause, Live Monitor, Explorer restarts, manual DWM restart, Explorer hang, crash recovery, start without Explorer, update check, uninstall. `install.ps1` in PowerShell 5.1.

## Not verified

- Real hardware with a real stall, games, hybrid CPUs, HDR or multiple monitors.
- An automatic heal of a real stall, end to end.
- `install.ps1` against a stalled download in the final build. PowerShell 7.0-7.3 has no limit on a stalled download body.

## Known and unchanged

- A DWM at about 0.4 FPS is never healed, in any version.
- The update check and `install.ps1` still point at the upstream repository.
